#ifndef MESHCORE_TYPOGRAPHY_H
#define MESHCORE_TYPOGRAPHY_H

#include "lvgl/lvgl.h"

/* 0.9.26, "large text": bigger fonts drawn at their own size (body 30 px,
 * menus 27, sections 29, mono 13 and 18). Set before the first font is
 * asked for; false (refused) once fonts were handed out with the other
 * choice: the user's change applies at the next start. */
bool meshcore_typography_set_large(bool on);
bool meshcore_typography_large(void);

/* Immutable static resources: never free these pointers. Text must be UTF-8 NFC.
 * Unsupported scripts and decomposed combining sequences are not included. */
const lv_font_t * meshcore_typography_title(void);
const lv_font_t * meshcore_typography_section(void);
const lv_font_t * meshcore_typography_body(void);
/* Logical viewport width, independent of SDL zoom. Compact below 640 pixels. */
const lv_font_t * meshcore_typography_navigation(int32_t viewport_width);

const lv_font_t * meshcore_typography_hero(bool compact);
const lv_font_t * meshcore_typography_brand(void);
const lv_font_t * meshcore_typography_mono(void);
const lv_font_t * meshcore_typography_terminal(void);
const lv_font_t * meshcore_typography_micro(void);
const lv_font_t * meshcore_typography_value(bool compact);
/* Screensaver clock: digits, ":", "-", "AM"/"PM" and the space only. */
const lv_font_t * meshcore_typography_clock(bool compact);
/* Message bubbles (Rajdhani 24). */
const lv_font_t * meshcore_typography_message(void);
/* Rajdhani 22 then Montserrat 22 for LV_SYMBOL_* icons: keyboard keys and
 * buttons that mix an icon with text. */
const lv_font_t * meshcore_typography_controls(void);
/* Keys of the emoji page: controls, symbols, emoji at 36 px. */
const lv_font_t * meshcore_typography_emoji_keys(void);
/* Mono 11 then Montserrat 12 for LV_SYMBOL_OK in message status lines. */
const lv_font_t * meshcore_typography_status(void);
/* 1.0.7: the Chinese characters chained after base: 13 px for the small
 * fonts (up to 16 px of line height), 40 px for the page titles (from 50 px,
 * those few characters, then 20 px), 20 px for the others. */
const lv_font_t * meshcore_typography_cjk_for(const lv_font_t * base);

#endif
