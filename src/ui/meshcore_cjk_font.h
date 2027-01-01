#ifndef MESHCORE_CJK_FONT_H
#define MESHCORE_CJK_FONT_H

/* Full set of common Chinese characters (1.0.9), read at start from
 * <root>/core5/fonts/zh-common.font (src/app/meshcore_cjk_file.h) and
 * chained by meshcore_typography.c after the firmware's Chinese fonts, so
 * that names and messages received in Chinese show. Without the file (no
 * download yet, no storage) nothing changes. Load it before any text font is
 * handed out: the chains are made once. */

#include "lvgl/lvgl.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Reads the file of root (may be NULL or ""); true when its fonts are ready.
 * A second call does nothing and returns the first's answer. */
bool meshcore_cjk_font_load(const char *root);
/* From a copy already in memory, taken over (freed here if refused). For the
 * tests and meshcore_cjk_font_load. */
bool meshcore_cjk_font_take(uint8_t *data, size_t size);
/* The loaded font for a size (13 or 20 px), NULL without the file. */
const lv_font_t * meshcore_cjk_font_common(unsigned int size);
/* Characters of the file (0 without it). */
uint32_t meshcore_cjk_font_chars(void);
/* Tests: forgets the loaded file. */
void meshcore_cjk_font_unload(void);

#endif
