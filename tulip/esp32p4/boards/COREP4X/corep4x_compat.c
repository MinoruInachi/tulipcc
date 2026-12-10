// The Tab5 modules that are hardware through and through -- power rails, the
// camera, the IMU, and telling Tab5 board revisions apart -- are not built for
// the CoreP4X. This file implements their APIs (the headers stay in
// boards/TAB5) on this board's parts, so modtulip_tab5.c, tab5_startup.c and
// usb_host_tab5.c link unchanged.

#include <math.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_hosted.h"

#include "corep4x_board.h"
#include "power_tab5.h"
#include "camera_tab5.h"
#include "imu_tab5.h"
#include "tab5_revision.h"

static const char *TAG = "COREP4X-COMPAT";

// ---------------------------------------------------------------------------
// Power (power_tab5.h)

// Wi-Fi and BLE come from the optional Stamp-AddOn C6. Its ESP-Hosted firmware
// (2.12.1 on the unit here) leaves the C6's BT controller off until the host
// starts it -- the Tab5's C6 firmware starts it by itself -- and MicroPython's
// NimBLE never does, so BLE.active(True) timed out waiting for the controller.
// Start it here, in the background: the RPC waits for the SDIO link, and on a
// board without the add-on nothing ever answers.
static void coprocessor_bt_task(void *arg)
{
    // Started at once, the controller never came up: the link reports itself
    // up before the C6 will take a request, so wait a moment and then retry
    // each step rather than giving up on its first failure.
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_hosted_coprocessor_fwver_t ver = {0};
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < 40 && err != ESP_OK; i++) {
        err = esp_hosted_get_coprocessor_fwversion(&ver);
        if (err != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(250));
        }
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No Wi-Fi/BLE co-processor answers (Stamp-AddOn C6 not fitted?)");
        vTaskDelete(NULL);
        return;
    }
    err = ESP_FAIL;
    for (int i = 0; i < 10 && err != ESP_OK; i++) {
        err = esp_hosted_bt_controller_init();
        if (err != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
    if (err == ESP_OK) {
        err = ESP_FAIL;
        for (int i = 0; i < 10 && err != ESP_OK; i++) {
            err = esp_hosted_bt_controller_enable();
            if (err != ESP_OK) {
                vTaskDelay(pdMS_TO_TICKS(500));
            }
        }
    }
    ESP_LOGI(TAG, "C6 firmware %u.%u.%u, BT controller %s",
             (unsigned)ver.major1, (unsigned)ver.minor1, (unsigned)ver.patch1,
             err == ESP_OK ? "on" : "failed");
    vTaskDelete(NULL);
}

void tab5_power_init(void)
{
    esp_err_t err = corep4x_board_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Board init failed: %s", esp_err_to_name(err));
    }
    xTaskCreatePinnedToCore(coprocessor_bt_task, "c6_bt", 4096, NULL, 5, NULL, 0);
}

void tab5_power_enable_display(void)
{
    (void)corep4x_set_lcd_power(true);
}

bool tab5_power_set_usb_host(bool on)
{
    esp_err_t err = corep4x_set_usb_a_power(on);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "USB-A power %s failed: %s", on ? "on" : "off", esp_err_to_name(err));
        return false;
    }
    return true;
}

void tab5_power_enable_usb_host(void)
{
    (void)tab5_power_set_usb_host(true);
}

bool tab5_power_get_usb_host(bool *on)
{
    *on = corep4x_get_usb_a_power();
    return true;
}

// The C6 is an optional Stamp-AddOn on this board, powered with the rest of
// the board; there is no separate rail to switch.
void tab5_power_enable_wifi(void)
{
}

// 5V out on Port A (Grove).
void tab5_power_enable_ext5v(void)
{
    (void)corep4x_set_grove_power(true);
}

bool tab5_power_set_charge(bool on)
{
    return corep4x_set_charge(on) == ESP_OK;
}

bool tab5_power_get_charge(bool *on)
{
    return corep4x_get_charge(on);
}

// No INA226 here: the M5PM1 measures the cell's voltage but not its current,
// so amps comes back NaN and battery_status() reports current as None.
esp_err_t tab5_power_read_battery(float *volts, float *amps)
{
    float vbat = 0.0f;
    esp_err_t err = corep4x_read_power(&vbat, NULL);
    if (err != ESP_OK) {
        return err;
    }
    if (volts) *volts = vbat;
    if (amps) *amps = NAN;
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Camera (camera_tab5.h): the CoreP4X has a CSI expansion connector but no
// camera, so every entry point reports that.

esp_err_t tab5_camera_start(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t tab5_camera_stop(void) { return ESP_OK; }
bool tab5_camera_running(void) { return false; }
void tab5_camera_info(tab5_camera_info_t *out) { memset(out, 0, sizeof(*out)); }
uint32_t tab5_camera_wait(uint32_t seq, uint32_t timeout_ms) { (void)timeout_ms; return seq; }
uint32_t tab5_camera_seq(void) { return 0; }
esp_err_t tab5_camera_read_rgb565(uint16_t *dst, int w, int h) { (void)dst; (void)w; (void)h; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t tab5_camera_draw_bg(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t tab5_camera_encode_jpeg(int quality, uint8_t **out, size_t *out_len) { (void)quality; (void)out; (void)out_len; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t tab5_camera_encode_png(uint8_t **out, size_t *out_len) { (void)out; (void)out_len; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t tab5_camera_set_flip(int hflip, int vflip) { (void)hflip; (void)vflip; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t tab5_camera_set_test_pattern(bool on) { (void)on; return ESP_ERR_NOT_SUPPORTED; }

// ---------------------------------------------------------------------------
// IMU (imu_tab5.h): the CoreP4X carries an ST LSM6DS3TR-C at 0x6A on the
// internal bus. The same contract as the Tab5's BMI270 -- accel in g, gyro in
// degrees/second, up on the first read, polled on demand -- with the parts of
// the register map that takes, rather than a driver component.

#define LSM_REG_WHO_AM_I 0x0F
#define LSM_WHO_AM_I 0x6A
#define LSM_REG_CTRL1_XL 0x10
#define LSM_REG_CTRL2_G 0x11
#define LSM_REG_CTRL3_C 0x12
#define LSM_REG_OUTX_L_G 0x22 // gyro x,y,z then accel x,y,z, 16-bit LE each
#define LSM_CTRL3_SW_RESET 0x01
#define LSM_CTRL3_BDU_IF_INC 0x44 // block data update, register auto-increment
// 104 Hz, +/-4 g; 104 Hz, +/-2000 dps -- the Tab5's 100 Hz, +/-4 g, +/-2000 dps.
#define LSM_CTRL1_104HZ_4G 0x48
#define LSM_CTRL2_104HZ_2000DPS 0x4C
#define LSM_G_PER_LSB (0.122f / 1000.0f)
#define LSM_DPS_PER_LSB (70.0f / 1000.0f)

static i2c_master_dev_handle_t s_imu = NULL;

static esp_err_t lsm_write(uint8_t reg, uint8_t v)
{
    const uint8_t buf[2] = { reg, v };
    return i2c_master_transmit(s_imu, buf, 2, 100);
}

static esp_err_t lsm_read(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_imu, &reg, 1, buf, len, 100);
}

static esp_err_t imu_ensure(void)
{
    if (s_imu != NULL) {
        return ESP_OK;
    }
    i2c_master_bus_handle_t bus = corep4x_i2c_bus();
    if (bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = COREP4X_ADDR_LSM6DS3,
        .scl_speed_hz = COREP4X_I2C_HZ,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &s_imu);
    if (err != ESP_OK) {
        s_imu = NULL;
        return err;
    }
    uint8_t who = 0;
    err = lsm_read(LSM_REG_WHO_AM_I, &who, 1);
    if (err == ESP_OK && who != LSM_WHO_AM_I) {
        ESP_LOGW(TAG, "IMU WHO_AM_I 0x%02x, expected 0x%02x", who, LSM_WHO_AM_I);
        err = ESP_ERR_NOT_FOUND;
    }
    if (err == ESP_OK) {
        err = lsm_write(LSM_REG_CTRL3_C, LSM_CTRL3_SW_RESET);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (err == ESP_OK) err = lsm_write(LSM_REG_CTRL3_C, LSM_CTRL3_BDU_IF_INC);
    if (err == ESP_OK) err = lsm_write(LSM_REG_CTRL1_XL, LSM_CTRL1_104HZ_4G);
    if (err == ESP_OK) err = lsm_write(LSM_REG_CTRL2_G, LSM_CTRL2_104HZ_2000DPS);
    if (err != ESP_OK) {
        i2c_master_bus_rm_device(s_imu);
        s_imu = NULL;
        return err;
    }
    // The gyro takes ~70 ms to turn on, and the outputs read 0 until the first
    // sample lands; wait for a real accelerometer sample (gravity is ~1 g on
    // some axis at rest) so the caller's first read already reflects it.
    for (int i = 0; i < 25; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
        uint8_t raw[6];
        if (lsm_read(LSM_REG_OUTX_L_G + 6, raw, 6) == ESP_OK &&
            (raw[0] | raw[1] | raw[2] | raw[3] | raw[4] | raw[5]) != 0) {
            break;
        }
    }
    ESP_LOGI(TAG, "LSM6DS3TR-C up (accel 104Hz/+-4g, gyro 104Hz/+-2000dps)");
    return ESP_OK;
}

esp_err_t tab5_imu_read(float *ax, float *ay, float *az, float *gx, float *gy, float *gz)
{
    esp_err_t err = imu_ensure();
    if (err != ESP_OK) {
        return err;
    }
    uint8_t raw[12];
    err = lsm_read(LSM_REG_OUTX_L_G, raw, sizeof(raw));
    if (err != ESP_OK) {
        return err;
    }
    int16_t v[6];
    for (int i = 0; i < 6; i++) {
        v[i] = (int16_t)(raw[2 * i] | (raw[2 * i + 1] << 8));
    }
    // Turned to the screen as it is shown: x to its right, y to its top, z out
    // of it towards you, so flat on a desk reads az = +1 and held upright
    // ay = +1. Measured on the board: flat face up the chip reads z = -1, and
    // upright x = -1, which makes the screen's right the chip's -y.
    if (gx) *gx = -v[1] * LSM_DPS_PER_LSB;
    if (gy) *gy = -v[0] * LSM_DPS_PER_LSB;
    if (gz) *gz = -v[2] * LSM_DPS_PER_LSB;
    if (ax) *ax = -v[4] * LSM_G_PER_LSB;
    if (ay) *ay = -v[3] * LSM_G_PER_LSB;
    if (az) *az = -v[5] * LSM_G_PER_LSB;
    return ESP_OK;
}

bool tab5_imu_ready(void)
{
    return s_imu != NULL;
}

// ---------------------------------------------------------------------------
// Board revision (tab5_revision.h). There is one CoreP4X.

tab5_board_revision_t tab5_detect_board_revision(void)
{
    return TAB5_REV_UNKNOWN;
}

const char *tab5_board_revision_name(tab5_board_revision_t rev)
{
    (void)rev;
    return "M5Stack CoreP4X";
}

uint32_t tab5_board_revision_probe_ms(void)
{
    return 0;
}
