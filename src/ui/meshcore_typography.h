#ifndef MESHCORE_TYPOGRAPHY_H
#define MESHCORE_TYPOGRAPHY_H

#include "lvgl/lvgl.h"

/* Immutable static resources: never free these pointers. Text must be UTF-8 NFC.
 * Unsupported scripts and decomposed combining sequences are not included. */
const lv_font_t * meshcore_typography_title(void);
const lv_font_t * meshcore_typography_section(void);
const lv_font_t * meshcore_typography_body(void);
/* Logical viewport width, independent of SDL zoom. Compact below 640 pixels. */
const lv_font_t * meshcore_typography_navigation(int32_t viewport_width);

#endif
