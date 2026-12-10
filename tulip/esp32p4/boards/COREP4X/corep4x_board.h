#pragma once

// M5Stack CoreP4X board layer.
//
// The CoreP4X shares the ESP32-P4 with the Tab5 and nothing else: every IC
// around it is different, and there is no Espressif BSP for it. So the Tab5
// sources under boards/TAB5 are built for this board too, and wherever they
// call into the Tab5 BSP they call into this file instead (behind #ifdef
// COREP4X). Pin numbers and the power-up order come from M5's own factory
// firmware, github.com/m5stack/M5CoreP4X-UserDemo (m5_corep4_pinmap.h and
// m5_corep4_component.cpp).

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_lcd_types.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_touch.h"
#include "esp_codec_dev.h"

// ---- Panel ----------------------------------------------------------------
// 2.64" 480x480 ST7102 on two MIPI-DSI lanes. Square, so unlike the Tab5 it is
// scanned out in the same orientation Tulip draws in: no rotation.
#define COREP4X_LCD_H_RES 480
#define COREP4X_LCD_V_RES 480

// ---- Internal I2C bus (touch, codecs, IMU, RTC, M5IOE1, M5PM1) ------------
// Port 1, as the Tab5 BSP uses: port 0 stays free for machine.I2C(0) on Grove.
#define COREP4X_I2C_PORT 1
#define COREP4X_I2C_SDA 11
#define COREP4X_I2C_SCL 9
#define COREP4X_I2C_HZ 400000

// Port A (Grove, HY2.0-4P).
#define COREP4X_PORT_A_SDA 18
#define COREP4X_PORT_A_SCL 16

// ---- I2S: ES8311 (DAC) and ES7210 (mics) share the clocks -----------------
#define COREP4X_I2S_MCLK 2
#define COREP4X_I2S_BCLK 6
#define COREP4X_I2S_WS 4
#define COREP4X_I2S_DOUT 3   // to the ES8311's DSDIN
#define COREP4X_I2S_DIN 5    // from the ES7210's SDOUT

#define COREP4X_TOUCH_INT 1

// ---- I2C addresses --------------------------------------------------------
#define COREP4X_ADDR_ES8311 0x18
#define COREP4X_ADDR_RTC 0x32
#define COREP4X_ADDR_ES7210 0x40
#define COREP4X_ADDR_CST3530 0x58
#define COREP4X_ADDR_LSM6DS3 0x6A
#define COREP4X_ADDR_PM1 0x6E

// ---- M5IOE1 pins (0-based: the IOE1's P1 is 0) ----------------------------
#define COREP4X_IOE_AU_PWR_EN 0    // ES8311 / ES7210 supply
#define COREP4X_IOE_USBA_OUT_EN 1  // 5V out on the USB-A host port
#define COREP4X_IOE_SPK_PWR_EN 2   // AW8737A speaker amp
#define COREP4X_IOE_USBC_OUT_EN 3  // 5V out on the second USB-C
#define COREP4X_IOE_GROVE_PWR_EN 4 // 5V on Port A
#define COREP4X_IOE_CHG_STAT 5     // charger status (input)
#define COREP4X_IOE_TP_RST 7       // touch reset, open drain
#define COREP4X_IOE_LCD_BL_PWM 8   // backlight, the IOE1's PWM channel 0
#define COREP4X_IOE_LCD_PWR_EN 9
#define COREP4X_IOE_LCD_RST 10     // panel reset, open drain
#define COREP4X_IOE_L3B_EN 11      // the peripheral 3V3 rail
#define COREP4X_IOE_SD_DET 12      // microSD card detect (input)

// Bring up the I2C bus, the M5IOE1 and the M5PM1, and switch the rails on in
// M5's order. Safe to call more than once.
esp_err_t corep4x_board_init(void);
i2c_master_bus_handle_t corep4x_i2c_bus(void);
bool corep4x_ioe_ready(void);
uint8_t corep4x_ioe_addr(void);

// M5IOE1 pin access. `pin` is 0-based (COREP4X_IOE_*).
esp_err_t corep4x_ioe_output(uint8_t pin, bool level, bool open_drain);
esp_err_t corep4x_ioe_input(uint8_t pin, int *level);

esp_err_t corep4x_set_backlight(uint8_t percent);
esp_err_t corep4x_set_lcd_power(bool on);
esp_err_t corep4x_set_audio_power(bool on);
esp_err_t corep4x_set_speaker_amp(bool on);
esp_err_t corep4x_set_usb_a_power(bool on);
bool corep4x_get_usb_a_power(void);
esp_err_t corep4x_set_grove_power(bool on);
esp_err_t corep4x_set_charge(bool on);
bool corep4x_get_charge(bool *on);
// Battery and USB-C input voltages (V) from the M5PM1. Either may be NULL.
esp_err_t corep4x_read_power(float *vbat, float *vin);
// True while the charger says it is charging (CHG_STAT low).
bool corep4x_charging(bool *charging);

// Panel: power, reset, the DSI bus, the ST7102. Fills the three handles the
// Tab5 display code keeps (bus, DBI io, DPI panel).
esp_err_t corep4x_display_new(esp_lcd_dsi_bus_handle_t *bus,
                              esp_lcd_panel_io_handle_t *io,
                              esp_lcd_panel_handle_t *panel);

// CST3530 on the internal bus. `cfg` carries the interrupt callback and so on;
// x_max/y_max and the mirroring are filled in here.
esp_err_t corep4x_touch_new(esp_lcd_touch_config_t *cfg, esp_lcd_touch_handle_t *out);

// Duplex I2S for both codecs, then a codec device for each direction.
esp_err_t corep4x_audio_init(const i2s_std_config_t *i2s_config);
esp_codec_dev_handle_t corep4x_audio_codec_speaker_init(void);
esp_codec_dev_handle_t corep4x_audio_codec_microphone_init(void);
