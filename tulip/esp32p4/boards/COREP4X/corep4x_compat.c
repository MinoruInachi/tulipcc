// The Tab5 modules that are hardware through and through -- power rails, the
// camera, the IMU, and telling Tab5 board revisions apart -- are not built for
// the CoreP4X. This file implements their APIs (the headers stay in
// boards/TAB5) on this board's parts, so modtulip_tab5.c, tab5_startup.c and
// usb_host_tab5.c link unchanged.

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

// No INA226 here. The M5PM1 can measure the battery; not wired up yet.
esp_err_t tab5_power_read_battery(float *volts, float *amps)
{
    (void)volts;
    (void)amps;
    return ESP_ERR_NOT_SUPPORTED;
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
// IMU (imu_tab5.h). The CoreP4X has an LSM6DS3TR-C at 0x6A; not wired up yet.

esp_err_t tab5_imu_read(float *ax, float *ay, float *az, float *gx, float *gy, float *gz)
{
    (void)ax; (void)ay; (void)az; (void)gx; (void)gy; (void)gz;
    return ESP_ERR_NOT_SUPPORTED;
}

bool tab5_imu_ready(void)
{
    return false;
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
