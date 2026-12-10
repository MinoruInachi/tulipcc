// M5Stack CoreP4X board layer: the I2C bus, the two PY32 companion chips
// (M5IOE1 I/O expander, M5PM1 power manager) and the creation of the panel,
// touch and codec devices the Tab5 sources then drive. See corep4x_board.h.
//
// The M5IOE1 and M5PM1 drivers here are register-level C ports of the parts of
// M5's own libraries this board needs (github.com/m5stack/M5IOE1 and
// github.com/m5stack/M5PM1, both MIT): those are C++ with Arduino shims, and
// this firmware needs a dozen registers out of them.

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_ldo_regulator.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "esp_codec_dev_defaults.h"

#include "corep4x_board.h"
#include "esp_lcd_st7102.h"
#include "esp_lcd_touch_cst3xx.h"

static const char *TAG = "COREP4X";

// ---------------------------------------------------------------------------
// I2C bus

static i2c_master_bus_handle_t s_bus = NULL;

static esp_err_t corep4x_i2c_init(void)
{
    if (s_bus != NULL) {
        return ESP_OK;
    }
    const i2c_master_bus_config_t cfg = {
        .i2c_port = COREP4X_I2C_PORT,
        .sda_io_num = COREP4X_I2C_SDA,
        .scl_io_num = COREP4X_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, &s_bus);
}

i2c_master_bus_handle_t corep4x_i2c_bus(void)
{
    corep4x_i2c_init();
    return s_bus;
}

static esp_err_t add_device(uint8_t addr, uint32_t hz, i2c_master_dev_handle_t *out)
{
    const i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = hz,
    };
    return i2c_master_bus_add_device(s_bus, &dev, out);
}

// ---------------------------------------------------------------------------
// M5IOE1: a PY32 running M5's I/O-expander firmware. 14 GPIOs, each a bit in a
// pair of registers (L = P1..P8, H = P9..P14), read and written as one
// little-endian 16-bit value with the register pointer auto-incrementing.

#define IOE_REG_UID_L 0x00
#define IOE_REG_REV 0x02
#define IOE_REG_GPIO_MODE_L 0x03   // 1 = output
#define IOE_REG_GPIO_OUT_L 0x05
#define IOE_REG_GPIO_IN_L 0x07
#define IOE_REG_GPIO_PU_L 0x09
#define IOE_REG_GPIO_PD_L 0x0B
#define IOE_REG_GPIO_DRV_L 0x13    // 1 = open drain
#define IOE_REG_PWM1_DUTY_L 0x1B   // [11:0] duty, H[7] enable, H[6] polarity
#define IOE_REG_I2C_CFG 0x23       // [3:0] sleep timeout, 0 = never
#define IOE_REG_PWM_FREQ_L 0x25
#define IOE_PWM_ENABLE 0x80

static i2c_master_dev_handle_t s_ioe = NULL;
static uint8_t s_ioe_addr = 0;
static SemaphoreHandle_t s_ioe_lock = NULL;

static esp_err_t ioe_write16(uint8_t reg, uint16_t v)
{
    const uint8_t buf[3] = {reg, (uint8_t)(v & 0xff), (uint8_t)(v >> 8)};
    return i2c_master_transmit(s_ioe, buf, sizeof(buf), 50);
}

static esp_err_t ioe_read16(uint8_t reg, uint16_t *v)
{
    uint8_t out[2] = {0};
    esp_err_t err = i2c_master_transmit_receive(s_ioe, &reg, 1, out, 2, 50);
    if (err == ESP_OK) {
        *v = (uint16_t)out[0] | ((uint16_t)out[1] << 8);
    }
    return err;
}

static esp_err_t ioe_write8(uint8_t reg, uint8_t v)
{
    const uint8_t buf[2] = {reg, v};
    return i2c_master_transmit(s_ioe, buf, sizeof(buf), 50);
}

// Read-modify-write one bit of a 16-bit register pair.
static esp_err_t ioe_set_bit(uint8_t reg, uint8_t pin, bool on)
{
    uint16_t v = 0;
    ESP_RETURN_ON_ERROR(ioe_read16(reg, &v), TAG, "ioe read %02x", reg);
    const uint16_t nv = on ? (uint16_t)(v | (1u << pin)) : (uint16_t)(v & ~(1u << pin));
    if (nv == v) {
        return ESP_OK;
    }
    return ioe_write16(reg, nv);
}

// The M5IOE1 and the M5PM1 are small MCUs that keep running while the P4
// resets, and M5's own firmware leaves both with a 3 s I2C sleep timeout. A
// sleeping one does not ACK: the first START only wakes it. M5's drivers send a
// probe as the wake signal, wait 10 ms and then talk at 100 kHz (the parts'
// default), retrying once after 800 ms -- same here.
static bool wake_and_probe(uint8_t addr)
{
    (void)i2c_master_probe(s_bus, addr, 10);
    vTaskDelay(pdMS_TO_TICKS(10));
    return i2c_master_probe(s_bus, addr, 50) == ESP_OK;
}

static void log_bus_scan(void)
{
    char line[160];
    int n = 0;
    line[0] = 0;
    for (uint8_t a = 0x08; a < 0x78; a++) {
        if (i2c_master_probe(s_bus, a, 20) == ESP_OK && n < (int)sizeof(line) - 6) {
            n += snprintf(line + n, sizeof(line) - n, " %02x", a);
        }
    }
    ESP_LOGI(TAG, "internal I2C:%s", n ? line : " (nothing answers)");
}

static esp_err_t ioe_probe(void)
{
    // M5's autodetect order: the CoreP4X's part answers at one of these.
    static const uint8_t candidates[] = {0x4F, 0x6F, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x50};
    for (int attempt = 0; attempt < 2; attempt++) {
        if (attempt > 0) {
            vTaskDelay(pdMS_TO_TICKS(800));
        }
        for (size_t i = 0; i < sizeof(candidates); i++) {
            if (!wake_and_probe(candidates[i])) {
                continue;
            }
            i2c_master_dev_handle_t dev = NULL;
            if (add_device(candidates[i], 100000, &dev) != ESP_OK) {
                continue;
            }
            s_ioe = dev;
            uint16_t uid = 0;
            if (ioe_read16(IOE_REG_UID_L, &uid) == ESP_OK) {
                s_ioe_addr = candidates[i];
                ESP_LOGI(TAG, "M5IOE1 at 0x%02x (uid %04x)", s_ioe_addr, uid);
                return ESP_OK;
            }
            i2c_master_bus_rm_device(dev);
            s_ioe = NULL;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

bool corep4x_ioe_ready(void)
{
    return s_ioe != NULL;
}

uint8_t corep4x_ioe_addr(void)
{
    return s_ioe_addr;
}

esp_err_t corep4x_ioe_output(uint8_t pin, bool level, bool open_drain)
{
    if (s_ioe == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_ioe_lock, portMAX_DELAY);
    // Level first, so a pin that becomes an output does not glitch through the
    // old latch value.
    esp_err_t err = ioe_set_bit(IOE_REG_GPIO_OUT_L, pin, level);
    if (err == ESP_OK) err = ioe_set_bit(IOE_REG_GPIO_DRV_L, pin, open_drain);
    if (err == ESP_OK) err = ioe_set_bit(IOE_REG_GPIO_PU_L, pin, false);
    if (err == ESP_OK) err = ioe_set_bit(IOE_REG_GPIO_PD_L, pin, false);
    if (err == ESP_OK) err = ioe_set_bit(IOE_REG_GPIO_MODE_L, pin, true);
    xSemaphoreGive(s_ioe_lock);
    return err;
}

esp_err_t corep4x_ioe_input(uint8_t pin, int *level)
{
    if (s_ioe == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_ioe_lock, portMAX_DELAY);
    esp_err_t err = ioe_set_bit(IOE_REG_GPIO_MODE_L, pin, false);
    uint16_t v = 0;
    if (err == ESP_OK) err = ioe_read16(IOE_REG_GPIO_IN_L, &v);
    xSemaphoreGive(s_ioe_lock);
    if (err == ESP_OK && level != NULL) {
        *level = (v >> pin) & 1;
    }
    return err;
}

esp_err_t corep4x_set_backlight(uint8_t percent)
{
    if (s_ioe == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (percent > 100) {
        percent = 100;
    }
    // The backlight pin is the IOE1's PWM channel 0, at M5's 50 kHz.
    const uint16_t duty12 = (uint16_t)((percent * 0x0FFFu) / 100u);
    const uint16_t reg = duty12 | (percent > 0 ? (IOE_PWM_ENABLE << 8) : 0);
    xSemaphoreTake(s_ioe_lock, portMAX_DELAY);
    esp_err_t err = ioe_write16(IOE_REG_PWM_FREQ_L, 50000);
    if (err == ESP_OK) err = ioe_set_bit(IOE_REG_GPIO_DRV_L, COREP4X_IOE_LCD_BL_PWM, false);
    if (err == ESP_OK) err = ioe_write16(IOE_REG_PWM1_DUTY_L, reg);
    xSemaphoreGive(s_ioe_lock);
    return err;
}

esp_err_t corep4x_set_lcd_power(bool on)
{
    return corep4x_ioe_output(COREP4X_IOE_LCD_PWR_EN, on, false);
}

esp_err_t corep4x_set_audio_power(bool on)
{
    return corep4x_ioe_output(COREP4X_IOE_AU_PWR_EN, on, false);
}

esp_err_t corep4x_set_speaker_amp(bool on)
{
    return corep4x_ioe_output(COREP4X_IOE_SPK_PWR_EN, on, false);
}

static bool s_usb_a_on = false;

esp_err_t corep4x_set_usb_a_power(bool on)
{
    esp_err_t err = corep4x_ioe_output(COREP4X_IOE_USBA_OUT_EN, on, false);
    if (err == ESP_OK) {
        s_usb_a_on = on;
    }
    return err;
}

bool corep4x_get_usb_a_power(void)
{
    return s_usb_a_on;
}

esp_err_t corep4x_set_grove_power(bool on)
{
    return corep4x_ioe_output(COREP4X_IOE_GROVE_PWR_EN, on, false);
}

bool corep4x_charging(bool *charging)
{
    int level = 1;
    if (corep4x_ioe_input(COREP4X_IOE_CHG_STAT, &level) != ESP_OK) {
        return false;
    }
    *charging = (level == 0);
    return true;
}

// ---------------------------------------------------------------------------
// M5PM1: the PY32 power manager. Its watchdog resets the board if anything
// arms it, and its CHG_EN bit is cleared by every reset and download, so both
// are set here at boot.

#define PM1_REG_PWR_CFG 0x06   // [0] CHG_EN [1] DCDC_EN [2] LDO_EN [3] BOOST_EN [4] LED
// Voltages in mV, low byte then high. M5's header calls the high byte 4 bits,
// but the cell reads 0x1008 here -- 4.10 V -- so all 16 are used.
#define PM1_REG_VBAT_L 0x22
#define PM1_REG_VIN_L 0x24     // the USB-C input
#define PM1_REG_I2C_CFG 0x09   // [3:0] sleep timeout, 0 = never
#define PM1_REG_WDT_CNT 0x0A   // 0 = watchdog off
#define PM1_PWR_CFG_CHG_EN 0x01
#define PM1_PWR_CFG_LED 0x10

static i2c_master_dev_handle_t s_pm1 = NULL;

static esp_err_t pm1_read(uint8_t reg, uint8_t *v)
{
    return i2c_master_transmit_receive(s_pm1, &reg, 1, v, 1, 50);
}

static esp_err_t pm1_write(uint8_t reg, uint8_t v)
{
    const uint8_t buf[2] = {reg, v};
    return i2c_master_transmit(s_pm1, buf, sizeof(buf), 50);
}

static esp_err_t pm1_update(uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t cur = 0;
    ESP_RETURN_ON_ERROR(pm1_read(reg, &cur), TAG, "pm1 read");
    const uint8_t nv = (uint8_t)((cur & ~mask) | (value & mask));
    return (nv == cur) ? ESP_OK : pm1_write(reg, nv);
}

static esp_err_t pm1_init(void)
{
    if (s_pm1 != NULL) {
        return ESP_OK;
    }
    if (!wake_and_probe(COREP4X_ADDR_PM1)) {
        vTaskDelay(pdMS_TO_TICKS(800));
        if (!wake_and_probe(COREP4X_ADDR_PM1)) {
            return ESP_ERR_NOT_FOUND;
        }
    }
    ESP_RETURN_ON_ERROR(add_device(COREP4X_ADDR_PM1, 100000, &s_pm1), TAG, "pm1 add");
    // Keep it awake for good: an I2C sleep timeout would make it miss the
    // first transaction after any quiet spell.
    (void)pm1_update(PM1_REG_I2C_CFG, 0x0f, 0x00);
    (void)pm1_write(PM1_REG_WDT_CNT, 0);
    // M5's firmware keeps the PMIC's LED off.
    (void)pm1_update(PM1_REG_PWR_CFG, PM1_PWR_CFG_LED, 0);
    return ESP_OK;
}

esp_err_t corep4x_set_charge(bool on)
{
    if (s_pm1 == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    return pm1_update(PM1_REG_PWR_CFG, PM1_PWR_CFG_CHG_EN, on ? PM1_PWR_CFG_CHG_EN : 0);
}

// A 16-bit reading, one register at a time: a single multi-byte read came back
// with other values entirely, so the PM1 does not auto-increment. The high byte
// is read again to catch a low byte that rolled over in between.
static esp_err_t pm1_read_mv(uint8_t reg_l, uint16_t *mv)
{
    uint8_t lo = 0, hi = 0, hi2 = 0;
    for (int i = 0; i < 3; i++) {
        ESP_RETURN_ON_ERROR(pm1_read(reg_l + 1, &hi), TAG, "pm1 mv");
        ESP_RETURN_ON_ERROR(pm1_read(reg_l, &lo), TAG, "pm1 mv");
        ESP_RETURN_ON_ERROR(pm1_read(reg_l + 1, &hi2), TAG, "pm1 mv");
        if (hi == hi2) {
            break;
        }
    }
    *mv = (uint16_t)(lo | (hi2 << 8));
    return ESP_OK;
}

esp_err_t corep4x_read_power(float *vbat, float *vin)
{
    if (s_pm1 == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    uint16_t mv = 0;
    if (vbat) {
        ESP_RETURN_ON_ERROR(pm1_read_mv(PM1_REG_VBAT_L, &mv), TAG, "vbat");
        *vbat = mv / 1000.0f;
    }
    if (vin) {
        ESP_RETURN_ON_ERROR(pm1_read_mv(PM1_REG_VIN_L, &mv), TAG, "vin");
        *vin = mv / 1000.0f;
    }
    return ESP_OK;
}

bool corep4x_get_charge(bool *on)
{
    uint8_t v = 0;
    if (s_pm1 == NULL || pm1_read(PM1_REG_PWR_CFG, &v) != ESP_OK) {
        return false;
    }
    *on = (v & PM1_PWR_CFG_CHG_EN) != 0;
    return true;
}

// ---------------------------------------------------------------------------
// Board bring-up

static bool s_board_ready = false;
static esp_err_t s_board_err = ESP_OK; // sticky: a missing IOE1 stays missing

esp_err_t corep4x_board_init(void)
{
    if (s_board_ready) {
        return ESP_OK;
    }
    if (s_board_err != ESP_OK) {
        return s_board_err;
    }
    if (s_ioe_lock == NULL) {
        s_ioe_lock = xSemaphoreCreateMutex();
    }
    ESP_RETURN_ON_ERROR(corep4x_i2c_init(), TAG, "I2C bus");

    esp_err_t err = ioe_probe();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No M5IOE1 on the internal bus: no display, touch or audio power");
        log_bus_scan();
        s_board_err = err;
        return err;
    }
    // The IOE1 can be told to doze after an idle spell, after which it misses
    // the first transaction; never let it.
    (void)ioe_write8(IOE_REG_I2C_CFG, 0x00);

    // M5's order: release both reset lines (open drain, so they float up), then
    // the peripheral rail every board device hangs off, and let it settle.
    corep4x_ioe_output(COREP4X_IOE_TP_RST, true, true);
    corep4x_ioe_output(COREP4X_IOE_LCD_RST, true, true);
    corep4x_ioe_output(COREP4X_IOE_L3B_EN, true, false);
    vTaskDelay(pdMS_TO_TICKS(50));

    err = pm1_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "M5PM1 not found: %s", esp_err_to_name(err));
    }
    log_bus_scan();

    s_board_ready = true;
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Panel

#define COREP4X_DSI_PHY_LDO_CHAN 3
// The picture is turned 180 degrees in display_tab5.c (P4_PANEL_FLIP_180), so
// the touch drops the axis mirroring M5 uses with the panel as it scans out.
#define COREP4X_TOUCH_MIRROR 0 // M5: 1
#define COREP4X_DSI_PHY_LDO_MV 2500
#define COREP4X_DSI_LANES 2
#define COREP4X_DSI_LANE_MBPS 700
#define COREP4X_DPI_CLK_MHZ 24

static esp_ldo_channel_handle_t s_dsi_phy_ldo = NULL;

esp_err_t corep4x_display_new(esp_lcd_dsi_bus_handle_t *bus,
                              esp_lcd_panel_io_handle_t *io,
                              esp_lcd_panel_handle_t *panel)
{
    ESP_RETURN_ON_ERROR(corep4x_board_init(), TAG, "board");

    // Power, then a reset pulse: 100 ms low and the 120 ms the controller's
    // charge pump needs before it takes a command, both from M5's firmware.
    ESP_RETURN_ON_ERROR(corep4x_set_lcd_power(true), TAG, "LCD power");
    corep4x_ioe_output(COREP4X_IOE_LCD_RST, false, true);
    vTaskDelay(pdMS_TO_TICKS(100));
    corep4x_ioe_output(COREP4X_IOE_LCD_RST, true, true);
    vTaskDelay(pdMS_TO_TICKS(120));

    if (s_dsi_phy_ldo == NULL) {
        const esp_ldo_channel_config_t ldo_cfg = {
            .chan_id = COREP4X_DSI_PHY_LDO_CHAN,
            .voltage_mv = COREP4X_DSI_PHY_LDO_MV,
        };
        ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &s_dsi_phy_ldo), TAG, "DSI PHY LDO");
    }

    const esp_lcd_dsi_bus_config_t bus_cfg = {
        .bus_id = 0,
        .num_data_lanes = COREP4X_DSI_LANES,
        // 0 = let the IDF pick: MIPI_DSI_PHY_CLK_SRC_DEFAULT is the pre-v3
        // (LEGACY) source, which a rev v3 build's clock code aborts on.
        .phy_clk_src = 0,
        .lane_bit_rate_mbps = COREP4X_DSI_LANE_MBPS,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, bus), TAG, "DSI bus");

    const esp_lcd_dbi_io_config_t dbi_cfg = {
        .virtual_channel = 0,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(*bus, &dbi_cfg, io), TAG, "DBI io");

    const esp_lcd_dpi_panel_config_t dpi_cfg = {
        .virtual_channel = 0,
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = COREP4X_DPI_CLK_MHZ,
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .num_fbs = 2,
        .video_timing = {
            .h_size = COREP4X_LCD_H_RES,
            .v_size = COREP4X_LCD_V_RES,
            .hsync_pulse_width = 2,
            .hsync_back_porch = 40,
            .hsync_front_porch = 40,
            .vsync_pulse_width = 4,
            .vsync_back_porch = 8,
            .vsync_front_porch = 200,
        },
    };
    const st7102_vendor_config_t vendor_cfg = {
        .init_cmds = st7102_init_cmds,
        .init_cmds_size = sizeof(st7102_init_cmds) / sizeof(st7102_init_cmds[0]),
        .init_in_command_mode = false,
        .mipi_config = {
            .dsi_bus = *bus,
            .dpi_config = &dpi_cfg,
        },
    };
    const esp_lcd_panel_dev_config_t dev_cfg = {
        .reset_gpio_num = -1,   // the reset line is on the IOE1, pulsed above
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = (void *)&vendor_cfg,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7102(*io, &dev_cfg, panel), TAG, "ST7102");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(*panel), TAG, "panel reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(*panel), TAG, "panel init");
    ESP_LOGI(TAG, "ST7102 %dx%d up", COREP4X_LCD_H_RES, COREP4X_LCD_V_RES);
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Touch

esp_err_t corep4x_touch_new(esp_lcd_touch_config_t *cfg, esp_lcd_touch_handle_t *out)
{
    ESP_RETURN_ON_ERROR(corep4x_board_init(), TAG, "board");

    corep4x_ioe_output(COREP4X_IOE_TP_RST, false, true);
    vTaskDelay(pdMS_TO_TICKS(100));
    corep4x_ioe_output(COREP4X_IOE_TP_RST, true, true);
    vTaskDelay(pdMS_TO_TICKS(100));

    // See COREP4X_TOUCH_MIRROR.
    cfg->x_max = COREP4X_LCD_H_RES;
    cfg->y_max = COREP4X_LCD_V_RES;
    cfg->rst_gpio_num = GPIO_NUM_NC;
    cfg->flags.swap_xy = 0;
    cfg->flags.mirror_x = COREP4X_TOUCH_MIRROR;
    cfg->flags.mirror_y = COREP4X_TOUCH_MIRROR;

    esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_CST3XX_CONFIG();
    io_cfg.scl_speed_hz = COREP4X_I2C_HZ;
    esp_lcd_panel_io_handle_t io = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_bus, &io_cfg, &io), TAG, "touch io");
    esp_err_t err = esp_lcd_touch_new_i2c_cst3xx(io, cfg, out);
    if (err != ESP_OK || *out == NULL) {
        esp_lcd_panel_io_del(io);
        return (err == ESP_OK) ? ESP_FAIL : err;
    }
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Audio: one I2S port in duplex, the ES8311 on its TX side and the ES7210 on
// its RX side, as the Tab5 BSP sets up its ES8388/ES7210 pair.

#define COREP4X_I2S_PORT 1

static i2s_chan_handle_t s_i2s_tx = NULL;
static i2s_chan_handle_t s_i2s_rx = NULL;
static const audio_codec_data_if_t *s_i2s_data_if = NULL;

esp_err_t corep4x_audio_init(const i2s_std_config_t *i2s_config)
{
    if (s_i2s_data_if != NULL) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(corep4x_board_init(), TAG, "board");
    corep4x_set_audio_power(true);
    vTaskDelay(pdMS_TO_TICKS(10));

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(COREP4X_I2S_PORT, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &s_i2s_tx, &s_i2s_rx), TAG, "I2S channels");

    esp_err_t err = i2s_channel_init_std_mode(s_i2s_tx, i2s_config);
    if (err == ESP_OK) err = i2s_channel_enable(s_i2s_tx);
    if (err == ESP_OK) err = i2s_channel_init_std_mode(s_i2s_rx, i2s_config);
    if (err == ESP_OK) err = i2s_channel_enable(s_i2s_rx);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S setup failed: %s", esp_err_to_name(err));
        i2s_del_channel(s_i2s_tx);
        i2s_del_channel(s_i2s_rx);
        s_i2s_tx = s_i2s_rx = NULL;
        return err;
    }

    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = COREP4X_I2S_PORT,
        .rx_handle = s_i2s_rx,
        .tx_handle = s_i2s_tx,
    };
    s_i2s_data_if = audio_codec_new_i2s_data(&i2s_cfg);
    return (s_i2s_data_if != NULL) ? ESP_OK : ESP_FAIL;
}

esp_codec_dev_handle_t corep4x_audio_codec_speaker_init(void)
{
    if (s_i2s_data_if == NULL) {
        return NULL;
    }
    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = COREP4X_I2C_PORT,
        // esp_codec_dev takes 8-bit (write) addresses.
        .addr = COREP4X_ADDR_ES8311 << 1,
        .bus_handle = s_bus,
    };
    const audio_codec_ctrl_if_t *ctrl = audio_codec_new_i2c_ctrl(&i2c_cfg);
    if (ctrl == NULL) {
        return NULL;
    }
    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    es8311_codec_cfg_t es_cfg = {
        .ctrl_if = ctrl,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = -1,       // the AW8737A's enable is on the IOE1, see below
        .use_mclk = true,
        .master_mode = false,
        .hw_gain = {
            .pa_voltage = 5.0,
            .codec_dac_voltage = 3.3,
        },
    };
    const audio_codec_if_t *codec = es8311_codec_new(&es_cfg);
    if (codec == NULL) {
        return NULL;
    }
    esp_codec_dev_cfg_t dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
        .codec_if = codec,
        .data_if = s_i2s_data_if,
    };
    esp_codec_dev_handle_t dev = esp_codec_dev_new(&dev_cfg);
    if (dev != NULL) {
        corep4x_set_speaker_amp(true);
    }
    return dev;
}

esp_codec_dev_handle_t corep4x_audio_codec_microphone_init(void)
{
    if (s_i2s_data_if == NULL) {
        return NULL;
    }
    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = COREP4X_I2C_PORT,
        .addr = COREP4X_ADDR_ES7210 << 1,
        .bus_handle = s_bus,
    };
    const audio_codec_ctrl_if_t *ctrl = audio_codec_new_i2c_ctrl(&i2c_cfg);
    if (ctrl == NULL) {
        return NULL;
    }
    es7210_codec_cfg_t es_cfg = {
        .ctrl_if = ctrl,
    };
    const audio_codec_if_t *codec = es7210_codec_new(&es_cfg);
    if (codec == NULL) {
        return NULL;
    }
    esp_codec_dev_cfg_t dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN,
        .codec_if = codec,
        .data_if = s_i2s_data_if,
    };
    return esp_codec_dev_new(&dev_cfg);
}
