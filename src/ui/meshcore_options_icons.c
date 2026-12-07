#include "meshcore_options_icons.h"
#include <math.h>

/* Coordinates on the 40 × 40 design grid, centre at (20, 20). */
typedef struct {
    lv_layer_t *layer;
    int32_t cx, cy, size, width;
    lv_color_t colour;
} pen_t;

static int32_t px(const pen_t *p, float v) { return p->cx + (int32_t)lroundf((v - 20.0f) * (float)p->size / 40.0f); }
static int32_t py(const pen_t *p, float v) { return p->cy + (int32_t)lroundf((v - 20.0f) * (float)p->size / 40.0f); }
static int32_t len(const pen_t *p, float v) { return (int32_t)lroundf(v * (float)p->size / 40.0f); }

static void stroke(const pen_t *p, float x1, float y1, float x2, float y2)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = p->colour;
    d.width = p->width;
    d.round_start = 1;
    d.round_end = 1;
    d.p1.x = px(p, x1);
    d.p1.y = py(p, y1);
    d.p2.x = px(p, x2);
    d.p2.y = py(p, y2);
    lv_draw_line(p->layer, &d);
}

/* Angles in degrees, 0 at 3 o'clock, clockwise (LVGL's). */
static void arc(const pen_t *p, float x, float y, float r, int32_t start, int32_t end)
{
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = p->colour;
    d.width = p->width;
    d.center.x = px(p, x);
    d.center.y = py(p, y);
    d.radius = (uint16_t)LV_MAX(1, len(p, r) + p->width / 2);
    d.start_angle = start;
    d.end_angle = end;
    d.rounded = 1;
    lv_draw_arc(p->layer, &d);
}

static void outline(const pen_t *p, float x1, float y1, float x2, float y2, float radius)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_TRANSP;
    d.border_color = p->colour;
    d.border_width = p->width;
    d.border_opa = LV_OPA_COVER;
    d.radius = len(p, radius);
    lv_area_t a = {px(p, x1) - p->width / 2, py(p, y1) - p->width / 2, px(p, x2) + (p->width - 1) / 2,
                   py(p, y2) + (p->width - 1) / 2};
    lv_draw_rect(p->layer, &d, &a);
}

static void display(const pen_t *p)
{
    outline(p, 4, 6, 36, 27, 3);   /* the screen */
    stroke(p, 14, 33, 26, 33);     /* its stand */
    stroke(p, 20, 27, 20, 33);
    outline(p, 15.5f, 15, 24.5f, 22.5f, 1.5f); /* the padlock */
    arc(p, 20, 13, 2.6f, 180, 360);
    stroke(p, 17.4f, 13, 17.4f, 15);
    stroke(p, 22.6f, 13, 22.6f, 15);
}

static void gear(const pen_t *p)
{
    arc(p, 20, 20, 5.5f, 0, 360);
    arc(p, 20, 20, 11, 0, 360);
    for (int i = 0; i < 8; ++i) { /* the teeth */
        float a = (float)i * 0.785398f, c = cosf(a), s = sinf(a);
        stroke(p, 20 + 11 * c, 20 + 11 * s, 20 + 16 * c, 20 + 16 * s);
    }
}

static void update(const pen_t *p)
{
    arc(p, 20, 20, 13, 0, 312); /* open at the top right, where the arrow points */
    stroke(p, 33, 6, 33, 13);
    stroke(p, 33, 13, 26, 13);
    stroke(p, 20, 13, 20, 25.5f); /* down: install */
    stroke(p, 15, 20.5f, 20, 25.5f);
    stroke(p, 25, 20.5f, 20, 25.5f);
}

void meshcore_options_icon_draw(lv_layer_t *layer, meshcore_options_icon_t icon, int32_t cx, int32_t cy, int32_t size,
                                int32_t width, uint32_t colour)
{
    if (layer == NULL || size < 8 || width < 1)
        return;
    pen_t p = {layer, cx, cy, size, width, lv_color_hex(colour)};
    if (icon == MESHCORE_OPTIONS_ICON_DISPLAY)
        display(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_SYSTEM)
        gear(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_UPDATE)
        update(&p);
}
