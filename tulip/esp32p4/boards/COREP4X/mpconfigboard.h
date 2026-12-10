// M5Stack CoreP4X. See boards/TAB5/mpconfigboard.h for why each of these is
// set: the two boards share everything here but the name.

void tab5_board_startup(void);

#define MICROPY_HW_BOARD_NAME               "TulipCC CoreP4X"
#define MICROPY_HW_MCU_NAME                 "ESP32P4"

#define MICROPY_PY_MACHINE_DAC              (0)

#define MICROPY_HW_ENABLE_UART_REPL         (1)

// The USB-A connector is a host port, on the P4's one HS controller.
#define MICROPY_HW_ENABLE_USBDEV            (0)

#define MICROPY_PY_CRYPTOLIB_CTR            (1)

// Wi-Fi and BLE need the optional Stamp-AddOn C6 For P4 (ESP-Hosted over SDIO).
#define MICROPY_PY_NETWORK_WLAN             (1)
#define MICROPY_PY_BLUETOOTH                (1)
#define MICROPY_PY_ESPNOW                   (0)

#define MICROPY_BOARD_STARTUP               tab5_board_startup
