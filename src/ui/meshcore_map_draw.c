#include "meshcore_map_draw.h"
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

uint32_t meshcore_draw_hash(uint32_t v)
{
    v ^= v >> 16;
    v *= 0x7FEB352DU;
    v ^= v >> 15;
    v *= 0x846CA68BU;
    v ^= v >> 16;
    return v;
}

lv_opa_t meshcore_draw_opa(float f, int base)
{
    int v = (int)(base * f);
    return (lv_opa_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}

void meshcore_draw_stroke(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t w, uint32_t c, lv_opa_t opa)
{
    if (opa == 0)
        return;
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.p1.x = x1;
    l.p1.y = y1;
    l.p2.x = x2;
    l.p2.y = y2;
    l.width = w;
    l.color = lv_color_hex(c);
    l.opa = opa;
    lv_draw_line(layer, &l);
}

void meshcore_draw_fill(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t c, lv_opa_t opa)
{
    if (opa == 0 || x2 < x1 || y2 < y1)
        return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(c);
    d.bg_opa = opa;
    lv_area_t a = {x1, y1, x2, y2};
    lv_draw_rect(layer, &d, &a);
}

void meshcore_draw_ring(lv_layer_t *layer, int32_t x, int32_t y, int32_t r, int32_t from, int32_t to, int32_t w, uint32_t c,
                 lv_opa_t opa)
{
    if (opa == 0 || r <= 0)
        return;
    lv_draw_arc_dsc_t a;
    lv_draw_arc_dsc_init(&a);
    a.center.x = x;
    a.center.y = y;
    a.radius = (uint16_t)r;
    a.start_angle = from;
    a.end_angle = to;
    a.width = w;
    a.color = lv_color_hex(c);
    a.opa = opa;
    lv_draw_arc(layer, &a);
}

void meshcore_draw_text(lv_layer_t *layer, const lv_font_t *font, int32_t x, int32_t y, const char *s, size_t bytes,
                 uint32_t c, lv_opa_t opa, int32_t spacing)
{
    if (opa == 0 || bytes == 0)
        return;
    char buf[96];
    if (bytes >= sizeof(buf))
        bytes = sizeof(buf) - 1;
    memcpy(buf, s, bytes);
    buf[bytes] = '\0';
    lv_draw_label_dsc_t l;
    lv_draw_label_dsc_init(&l);
    l.font = font;
    l.color = lv_color_hex(c);
    l.opa = opa;
    l.letter_space = spacing;
    l.text = buf;
    l.text_local = 1;
    lv_area_t a = {x, y, x + 900, y + lv_font_get_line_height(font)};
    lv_draw_label(layer, &l, &a);
}

/* Width of the first bytes of s (public API: a copy, then its size). */
int32_t meshcore_draw_text_width(const char *s, size_t bytes, const lv_font_t *font, int32_t spacing)
{
    char buf[96];
    if (bytes >= sizeof(buf))
        bytes = sizeof(buf) - 1;
    memcpy(buf, s, bytes);
    buf[bytes] = '\0';
    lv_point_t size;
    lv_text_get_size(&size, buf, font, spacing, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

/* Bytes of s shown after typing for ms at 80 characters a second. */
size_t meshcore_draw_typed(const char *s, int32_t ms)
{
    size_t n = strlen(s);
    if (ms <= 0)
        return 0;
    size_t chars = (size_t)ms * 80U / 1000U, i = 0, c = 0;
    while (i < n && c < chars) {
        ++i;
        while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80)
            ++i;
        ++c;
    }
    return i;
}

/* Four L-shaped corners of a square of half-side d around x, y. */
void meshcore_draw_brackets(lv_layer_t *layer, int32_t x, int32_t y, int32_t d, int32_t len, int32_t w, uint32_t c, lv_opa_t opa)
{
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {
            int32_t cx = x + sx * d, cy = y + sy * d;
            meshcore_draw_stroke(layer, cx, cy, cx - sx * len, cy, w, c, opa);
            meshcore_draw_stroke(layer, cx, cy, cx, cy - sy * len, w, c, opa);
        }
}

