/* LVGL configuration of CORE5 on the M5Stack Tab5: the simulator's
 * (../lv_conf.h), then what differs on the device. Loaded by ../lv_conf.h
 * when ESP_PLATFORM is defined.
 *
 * Kept from the simulator: rendering (software, complex gradients), the
 * QR code (contact sharing) and TJPGD (map tiles, decoded to RGB565).
 * Changed: 16-bit colour (the panel's RGB565), memory in PSRAM
 * (tab5_lv_mem.c), two drawing threads on FreeRTOS, no SDL, no demos or examples, no slow checks, only
 * the fonts and libraries the screens use. */
#ifndef CORE5_LV_CONF_TAB5_H
#define CORE5_LV_CONF_TAB5_H

#define MESHCORE_LV_CONF_BASE 1
#include "lv_conf.h"

#undef LV_COLOR_DEPTH
#define LV_COLOR_DEPTH 16

#undef LV_USE_STDLIB_MALLOC
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CUSTOM /* in PSRAM: firmware/main/tab5_lv_mem.c */
#undef LV_USE_STDLIB_STRING
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#undef LV_USE_STDLIB_SPRINTF
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* Two drawing threads on FreeRTOS: the P4's second core was idle (0.3.6
 * log: IDLE1 100 %). Only the LVGL task calls LVGL; the GPS and tile
 * threads hand their data over through mailboxes. */
#undef LV_USE_OS
#define LV_USE_OS LV_OS_FREERTOS
#undef LV_DRAW_SW_DRAW_UNIT_CNT
#define LV_DRAW_SW_DRAW_UNIT_CNT 2
#undef LV_DRAW_THREAD_STACK_SIZE
#define LV_DRAW_THREAD_STACK_SIZE (24 * 1024)

/* The PSRAM's cache line, which DMA2D reads from. */
#undef LV_DRAW_BUF_ALIGN
#define LV_DRAW_BUF_ALIGN 64

#undef LV_USE_SDL
#define LV_USE_SDL 0
#undef LV_USE_FS_STDIO
#define LV_USE_FS_STDIO 0
#undef LV_FS_STDIO_LETTER
#define LV_FS_STDIO_LETTER '\0'

/* Not used by the screens. */
#undef LV_USE_LOTTIE
#define LV_USE_LOTTIE 0
#undef LV_USE_VECTOR_GRAPHIC
#define LV_USE_VECTOR_GRAPHIC 0
#undef LV_USE_THORVG
#define LV_USE_THORVG 0
#undef LV_USE_THORVG_INTERNAL
#define LV_USE_THORVG_INTERNAL 0
#undef LV_USE_TINY_TTF
#define LV_USE_TINY_TTF 0
#undef LV_USE_BARCODE
#define LV_USE_BARCODE 0
#undef LV_USE_IMGFONT
#define LV_USE_IMGFONT 1 /* colour emoji (src/ui/meshcore_emoji.c), images in flash */
#undef LV_USE_LODEPNG
#define LV_USE_LODEPNG 0
#undef LV_USE_BMP
#define LV_USE_BMP 0
#undef LV_USE_RLE
#define LV_USE_RLE 0
#undef LV_USE_LZ4_INTERNAL
#define LV_USE_LZ4_INTERNAL 0
#undef LV_USE_SYSMON
#define LV_USE_SYSMON 0

/* Montserrat 14 (LVGL's default font), 12 and 22 (used by the screens);
 * the CORE5 fonts are in src/ui/fonts. */
#undef LV_FONT_MONTSERRAT_16
#define LV_FONT_MONTSERRAT_16 0
#undef LV_FONT_MONTSERRAT_18
#define LV_FONT_MONTSERRAT_18 0
#undef LV_FONT_MONTSERRAT_20
#define LV_FONT_MONTSERRAT_20 0
#undef LV_FONT_MONTSERRAT_24
#define LV_FONT_MONTSERRAT_24 0
#undef LV_FONT_MONTSERRAT_26
#define LV_FONT_MONTSERRAT_26 0
#undef LV_FONT_MONTSERRAT_28
#define LV_FONT_MONTSERRAT_28 0
#undef LV_FONT_MONTSERRAT_30
#define LV_FONT_MONTSERRAT_30 0
#undef LV_FONT_MONTSERRAT_32
#define LV_FONT_MONTSERRAT_32 0
#undef LV_FONT_MONTSERRAT_34
#define LV_FONT_MONTSERRAT_34 0
#undef LV_FONT_MONTSERRAT_36
#define LV_FONT_MONTSERRAT_36 0
#undef LV_FONT_MONTSERRAT_38
#define LV_FONT_MONTSERRAT_38 0
#undef LV_FONT_MONTSERRAT_40
#define LV_FONT_MONTSERRAT_40 0
#undef LV_FONT_MONTSERRAT_42
#define LV_FONT_MONTSERRAT_42 0
#undef LV_FONT_MONTSERRAT_44
#define LV_FONT_MONTSERRAT_44 0
#undef LV_FONT_MONTSERRAT_46
#define LV_FONT_MONTSERRAT_46 0
#undef LV_FONT_MONTSERRAT_48
#define LV_FONT_MONTSERRAT_48 0
#undef LV_FONT_MONTSERRAT_28_COMPRESSED
#define LV_FONT_MONTSERRAT_28_COMPRESSED 0
#undef LV_FONT_DEJAVU_16_PERSIAN_HEBREW
#define LV_FONT_DEJAVU_16_PERSIAN_HEBREW 0
#undef LV_FONT_SOURCE_HAN_SANS_SC_16_CJK
#define LV_FONT_SOURCE_HAN_SANS_SC_16_CJK 0
#undef LV_FONT_UNSCII_8
#define LV_FONT_UNSCII_8 0

/* Logs through the CORE5 logbook and the serial console (tab5_main.c). */
#undef LV_LOG_PRINTF
#define LV_LOG_PRINTF 0

/* Checks that cost frames on the device; NULL and allocation stay. */
#undef LV_USE_ASSERT_STYLE
#define LV_USE_ASSERT_STYLE 0
#undef LV_USE_ASSERT_MEM_INTEGRITY
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#undef LV_USE_ASSERT_NULL
#define LV_USE_ASSERT_NULL 1
#undef LV_USE_ASSERT_MALLOC
#define LV_USE_ASSERT_MALLOC 1

#undef LV_BUILD_EXAMPLES
#define LV_BUILD_EXAMPLES 0
#undef LV_USE_DEMO_BENCHMARK
#define LV_USE_DEMO_BENCHMARK 0
#undef LV_USE_DEMO_KEYPAD_AND_ENCODER
#define LV_USE_DEMO_KEYPAD_AND_ENCODER 0
#undef LV_USE_DEMO_MUSIC
#define LV_USE_DEMO_MUSIC 0
#undef LV_USE_DEMO_RENDER
#define LV_USE_DEMO_RENDER 0
#undef LV_USE_DEMO_STRESS
#define LV_USE_DEMO_STRESS 0
#undef LV_USE_DEMO_WIDGETS
#define LV_USE_DEMO_WIDGETS 0
#undef LV_USE_DEMO_FLEX_LAYOUT
#define LV_USE_DEMO_FLEX_LAYOUT 0
#undef LV_USE_DEMO_MULTILANG
#define LV_USE_DEMO_MULTILANG 0
#undef LV_USE_DEMO_TRANSFORM
#define LV_USE_DEMO_TRANSFORM 0
#undef LV_USE_DEMO_SCROLL
#define LV_USE_DEMO_SCROLL 0

#endif
