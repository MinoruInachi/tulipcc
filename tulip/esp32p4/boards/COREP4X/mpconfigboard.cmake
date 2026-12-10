set(IDF_TARGET esp32p4)

# M5Stack CoreP4X: an ESP32-P4 (rev v3) with a 480x480 MIPI-DSI panel.
#
# Most of the firmware is the Tab5's: the CoreP4X builds the sources in
# boards/TAB5 and replaces only what is wired differently. Two kinds of
# replacement:
#   - whole modules that are hardware through and through (power, camera, IMU,
#     board revision) are not built from boards/TAB5 at all; corep4x_compat.c
#     implements their APIs instead;
#   - the display, touch and audio code is shared, with the few calls that
#     reach the Tab5 BSP swapped for corep4x_board.c behind #ifdef COREP4X.
#
# TAB5 stays defined as well: in shared/ and in the Tab5 sources it means "the
# ESP32-P4 DSI board family" (RGB565 planes, the LVGL overlay, the render
# bridge), which this board is part of. COREP4X marks what differs.

get_filename_component(TULIP_P4_COMMON_DIR ${MICROPY_BOARD_DIR}/../TAB5 ABSOLUTE)

set(MICROPY_PY_TINYUSB ON)

get_filename_component(AMY_DIR ${MICROPY_BOARD_DIR}/../../../../amy ABSOLUTE)

get_filename_component(ULAB_DIR ${MICROPY_BOARD_DIR}/../../../../ulab ABSOLUTE)
if(NOT USER_C_MODULES AND EXISTS ${ULAB_DIR}/code/micropython.cmake)
    set(USER_C_MODULES ${ULAB_DIR}/code/micropython.cmake)
endif()

set(BOARD_DEFINITION1 COREP4X)
set(BOARD_DEFINITION2 COREP4X)

add_compile_definitions(TAB5)
add_compile_definitions(COREP4X)
add_compile_definitions(STATIC=static)
add_compile_definitions(MALLOC_CAPS_DEFINED)
# The TR-808 ROM sample set; see boards/TAB5/mpconfigboard.cmake.
add_compile_definitions(GAMMA9001)
list(APPEND MICROPY_CPP_FLAGS_EXTRA -DLV_CONF_SKIP)
# The qstr pass needs the same platform and board defines the compiler sees;
# see boards/TAB5/mpconfigboard.cmake for why each one is here.
list(APPEND MICROPY_CPP_FLAGS_EXTRA -DESP_PLATFORM -DTAB5 -DCOREP4X)
list(APPEND MICROPY_CPP_FLAGS_EXTRA -DGAMMA9001)
add_compile_definitions(TULIP_USER_C_DSP)
list(APPEND MICROPY_CPP_FLAGS_EXTRA -DTULIP_USER_C_DSP)

# The Tab5's settings first, then this board's overrides on top.
set(SDKCONFIG_DEFAULTS
    boards/TAB5/sdkconfig.board
    boards/COREP4X/sdkconfig.board
)

list(APPEND MICROPY_QSTRDEFS_PORT
    ${MICROPY_BOARD_DIR}/../../qstrdefsport.h
)

set(MICROPY_SOURCE_BOARD
    ${CMAKE_BINARY_DIR}/esp-idf/main/tab5_lv_mpy.c
    ${TULIP_P4_COMMON_DIR}/modtulip_tab5.c
    ${TULIP_P4_COMMON_DIR}/tsequencer_tab5.c
    ${TULIP_P4_COMMON_DIR}/display_tab5.c
    ${TULIP_P4_COMMON_DIR}/pie_blend_tab5.c
    ${TULIP_P4_COMMON_DIR}/pie_blend_tab5.S
    ${TULIP_P4_COMMON_DIR}/lv_mem_tab5.c
    ${MICROPY_BOARD_DIR}/../../../shared/display.c
    ${MICROPY_BOARD_DIR}/../../../shared/lodepng.c
    ${MICROPY_BOARD_DIR}/../../../shared/smallfont.c
    ${MICROPY_BOARD_DIR}/../../../shared/bigfont.c
    ${MICROPY_BOARD_DIR}/../../../shared/keyscan.c
    ${MICROPY_BOARD_DIR}/../../../shared/bresenham.c
    ${MICROPY_BOARD_DIR}/../../../shared/polyfills.c
    ${MICROPY_BOARD_DIR}/../../../shared/tulip_helpers.c
    ${MICROPY_BOARD_DIR}/../../../shared/editor.c
    ${MICROPY_BOARD_DIR}/../../../shared/ui.c
    ${MICROPY_BOARD_DIR}/../../../shared/lvgl_u8g2.c
    ${MICROPY_BOARD_DIR}/../../../shared/u8fontdata.c
    ${MICROPY_BOARD_DIR}/../../../shared/u8fontdata_jp.c
    ${MICROPY_BOARD_DIR}/../../../shared/jpfont.c
    ${MICROPY_BOARD_DIR}/../../../shared/u8g2_fonts.c
    ${TULIP_P4_COMMON_DIR}/shared_renderer_tab5_glue.c
    ${TULIP_P4_COMMON_DIR}/audio_tab5.c
    ${TULIP_P4_COMMON_DIR}/touch_tab5.c
    ${TULIP_P4_COMMON_DIR}/keyboard_tab5.c
    ${TULIP_P4_COMMON_DIR}/usb_host_tab5.c
    ${TULIP_P4_COMMON_DIR}/mic_tab5.c
    ${TULIP_P4_COMMON_DIR}/storage_tab5.c
    ${TULIP_P4_COMMON_DIR}/tab5_startup.c
    ${MICROPY_BOARD_DIR}/corep4x_board.c
    ${MICROPY_BOARD_DIR}/corep4x_compat.c
    ${MICROPY_BOARD_DIR}/esp_lcd_st7102.c
    ${MICROPY_BOARD_DIR}/esp_lcd_touch_cst3xx.c
    ${AMY_DIR}/src/algorithms.c
    ${AMY_DIR}/src/custom.c
    ${AMY_DIR}/src/patches.c
    ${AMY_DIR}/src/amy.c
    ${AMY_DIR}/src/delay.c
    ${AMY_DIR}/src/envelope.c
    ${AMY_DIR}/src/filters.c
    ${AMY_DIR}/src/oscillators.c
    ${AMY_DIR}/src/amy_midi.c
    ${AMY_DIR}/src/transfer.c
    ${AMY_DIR}/src/api.c
    ${AMY_DIR}/src/sequencer.c
    ${AMY_DIR}/src/pcm.c
    ${AMY_DIR}/src/i2s.c
    ${AMY_DIR}/src/log2_exp2.c
    ${AMY_DIR}/src/interp_partials.c
    ${AMY_DIR}/src/parse.c
    ${AMY_DIR}/src/instrument.c
    ${AMY_DIR}/src/midi_mappings.c
    ${AMY_DIR}/src/note_output.c
    ${AMY_DIR}/src/cv_trigger.c
)
