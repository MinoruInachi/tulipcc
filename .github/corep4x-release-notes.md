Rolling Tulip build for the **M5Stack CoreP4X** (ESP32-P4, 480×480 MIPI-DSI),
rebuilt on every push to `dev_tab5`. Not a tagged version.

Unofficial port on a fork; not built or supported by
[shorepine/tulipcc](https://github.com/shorepine/tulipcc). It is the Tab5 port
built for another board, so the
[rolling `tab5` release](https://github.com/MinoruInachi/tulipcc/releases/tag/tab5)
describes most of what it does; this page covers what differs.

## Assets

| File | Flash at | Notes |
|---|---|---|
| `tulip-full-COREP4X.bin` | `0x0` | Everything: bootloader, partition table, otadata, app, `/sys` and `/user`. Erases the whole flash. |
| `tulip-firmware-COREP4X.bin` | `0x10000` | App only; keeps `/user` and NVS. |
| `tulip-sys.bin` | — | The CoreP4X's `/sys` littlefs image, fetched by `tulip.upgrade()`. Not the same file as the Tab5's. |
| `tulip-full-COREP4X-@DATE_CODE@.bin` | `0x0` | Date-coded copy of the full image. |

Flashing requires [esptool](https://github.com/espressif/esptool)
(`pip install esptool`):

```
esptool.py --chip esp32p4 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write_flash 0x0 tulip-full-COREP4X.bin
```

On esptool v5 the subcommand is spelled `write-flash`. Opening the USB serial
port resets the board; if the port does not enumerate, put it into download
mode first.

Do not flash Tab5 images onto a CoreP4X or the other way round: the display,
touch, audio and power wiring differ.

## Upgrading

`tulip.upgrade()` OTAs from this release: on a CoreP4X it reads
`releases/tags/corep4x` on this fork. It needs wifi, and offers the firmware
and `/sys` separately.

## Known limitations

- The UI is laid out for 480×480. The Tab5-only examples (Kanplay, Loop
  Studio, Scope, Pieces, Camera, Solitaire, Sprite editor, RGB565 demo) need
  the Tab5's 1280×720 screen or its camera, and are left out of this `/sys`.
- No camera.
- Wi-Fi and BLE need the Stamp-AddOn ESP32-C6 module. Ethernet works without
  it: `tulip.ethernet()`.
- microSD runs in SPI mode (the SDMMC host belongs to the C6 link):
  `tulip.sd_mount()` handles it.
- No `drums` partition, as on the Tab5 — see the `tab5` release notes for
  loading `drums.bin` from microSD.
- The IMU is an LSM6DS3TR-C, not the Tab5's BMI270: `tulip.imu()` reports
  axes relative to the screen, and the two boards may disagree in sign.
- Built against forked `amy` and `micropython` branches, not their upstreams.

## Build provenance

| | |
|---|---|
| Commit | `@COMMIT@` |
| Branch | `dev_tab5` |
| Build | [run @RUN_ID@](@RUN_URL@) |
| ESP-IDF | `v5.5.5` |
| Board | `COREP4X` (`idf.py -DMICROPY_BOARD=COREP4X -B build-COREP4X build`) |
| `amy` | `@AMY_SHA@` |
| `micropython` | `@MPY_SHA@` |
