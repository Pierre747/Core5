#ifndef MESHCORE_MAP_DRAW_H
#define MESHCORE_MAP_DRAW_H
/* Small drawing helpers shared by the map overlays (acquisition sequence,
 * reticle): lines, rectangles, arcs and short texts drawn into a layer
 * during a draw event, opacity 0 drawing nothing. Colours as 0xRRGGBB. */
#include "lvgl/lvgl.h"
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_DRAW_VIOLET 0xC99AFFU
#define MESHCORE_DRAW_VIOLET_DEEP 0x9A6BE8U
#define MESHCORE_DRAW_PALE 0xE2CCFFU
#define MESHCORE_DRAW_WHITE 0xF0E8FFU
#define MESHCORE_DRAW_TEXT 0xCBB8EAU
#define MESHCORE_DRAW_PINK 0xFF8FB5U
#define MESHCORE_DRAW_PLATE 0x05040AU

/* base × f, clamped to 0..255. */
lv_opa_t meshcore_draw_opa(float f, int base);
uint32_t meshcore_draw_hash(uint32_t v);
void meshcore_draw_stroke(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width, uint32_t colour,
                          lv_opa_t opa);
void meshcore_draw_fill(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t colour, lv_opa_t opa);
/* Arc of radius r from angle from to to (degrees, clockwise from 3 o'clock). */
void meshcore_draw_ring(lv_layer_t *layer, int32_t x, int32_t y, int32_t r, int32_t from, int32_t to, int32_t width,
                        uint32_t colour, lv_opa_t opa);
/* The first bytes of s (at most 95), top-left at x, y. */
void meshcore_draw_text(lv_layer_t *layer, const lv_font_t *font, int32_t x, int32_t y, const char *s, size_t bytes,
                        uint32_t colour, lv_opa_t opa, int32_t spacing);
int32_t meshcore_draw_text_width(const char *s, size_t bytes, const lv_font_t *font, int32_t spacing);
/* Bytes of s shown after typing for ms at 80 characters a second (never
 * inside a UTF-8 character). */
size_t meshcore_draw_typed(const char *s, int32_t ms);
/* Four L-shaped corners of a square of half-side d around x, y. */
void meshcore_draw_brackets(lv_layer_t *layer, int32_t x, int32_t y, int32_t d, int32_t len, int32_t width, uint32_t colour,
                            lv_opa_t opa);
#endif
