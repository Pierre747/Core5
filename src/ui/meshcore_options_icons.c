#include "meshcore_options_icons.h"
#include <math.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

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

static void user(const pen_t *p)
{
    arc(p, 20, 13, 6, 0, 360);
    arc(p, 20, 36, 13, 180, 360);
}

static void tower(const pen_t *p)
{
    stroke(p, 20, 17, 20, 36);
    stroke(p, 14, 36, 26, 36);
    arc(p, 20, 15, 2, 0, 360);
    arc(p, 20, 15, 7, 140, 220);
    arc(p, 20, 15, 7, 320, 40);
    arc(p, 20, 15, 13, 145, 215);
    arc(p, 20, 15, 13, 325, 35);
}

static void users(const pen_t *p)
{
    arc(p, 15, 14, 5, 0, 360);
    arc(p, 15, 34, 10, 180, 360);
    arc(p, 28, 15, 4, 0, 360);
    arc(p, 29, 33, 8, 235, 360);
}

static void bell(const pen_t *p)
{
    arc(p, 20, 18, 9, 180, 360);
    stroke(p, 11, 18, 11, 28);
    stroke(p, 29, 18, 29, 28);
    stroke(p, 7, 29, 33, 29);
    arc(p, 20, 31, 3, 0, 180);
}

static void pin(const pen_t *p)
{
    arc(p, 20, 16, 10, 150, 30);
    stroke(p, 11.3f, 21, 20, 36);
    stroke(p, 28.7f, 21, 20, 36);
    arc(p, 20, 16, 3, 0, 360);
}

static void wifi(const pen_t *p)
{
    arc(p, 20, 32, 7, 225, 315);
    arc(p, 20, 32, 14, 225, 315);
    arc(p, 20, 32, 21, 225, 315);
    arc(p, 20, 32, 1, 0, 360);
}

static void clock_face(const pen_t *p)
{
    arc(p, 20, 20, 14, 0, 360);
    stroke(p, 20, 20, 20, 11);
    stroke(p, 20, 20, 27, 24);
}

static void card(const pen_t *p)
{
    outline(p, 10, 5, 30, 35, 2);
    stroke(p, 15, 9, 15, 13);
    stroke(p, 19.5f, 9, 19.5f, 13);
    stroke(p, 24, 9, 24, 13);
}

static void sun(const pen_t *p)
{
    arc(p, 20, 20, 6, 0, 360);
    for (int i = 0; i < 8; ++i) {
        float a = (float)i * 0.785398f, c = cosf(a), s = sinf(a);
        stroke(p, 20 + 10.5f * c, 20 + 10.5f * s, 20 + 14.5f * c, 20 + 14.5f * s);
    }
}

static void keyboard(const pen_t *p)
{
    outline(p, 4, 11, 36, 29, 3);
    for (int i = 0; i < 5; ++i)
        stroke(p, 9.5f + 5.25f * (float)i, 16, 9.5f + 5.25f * (float)i, 16);
    for (int i = 0; i < 4; ++i)
        stroke(p, 12 + 5.25f * (float)i, 20, 12 + 5.25f * (float)i, 20);
    stroke(p, 13, 24.5f, 27, 24.5f);
}

static void pulse(const pen_t *p)
{
    stroke(p, 4, 20, 12, 20);
    stroke(p, 12, 20, 16, 10);
    stroke(p, 16, 10, 23, 30);
    stroke(p, 23, 30, 27, 20);
    stroke(p, 27, 20, 36, 20);
}

static void moon(const pen_t *p)
{
    arc(p, 20, 20, 13, 60, 330);
    arc(p, 27, 14, 9, 100, 250);
}

static void cloud(const pen_t *p)
{
    arc(p, 14, 23, 6, 90, 270);
    arc(p, 21, 19, 8, 190, 350);
    arc(p, 28, 24, 5, 270, 90);
    stroke(p, 14, 29, 28, 29);
}

/* 0.9.40: the Bluetooth rune. */
static void bluetooth(const pen_t *p)
{
    stroke(p, 20, 5, 20, 35);
    stroke(p, 20, 5, 28, 13);
    stroke(p, 28, 13, 12, 27);
    stroke(p, 20, 35, 28, 27);
    stroke(p, 28, 27, 12, 13);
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
    else if (icon == MESHCORE_OPTIONS_ICON_USER)
        user(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_TOWER)
        tower(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_USERS)
        users(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_BELL)
        bell(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_PIN)
        pin(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_WIFI)
        wifi(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_CLOCK)
        clock_face(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_CARD)
        card(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_SUN)
        sun(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_KEYBOARD)
        keyboard(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_PULSE)
        pulse(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_MOON)
        moon(&p);
    else if (icon == MESHCORE_OPTIONS_ICON_BELL_OFF) {
        bell(&p);
        stroke(&p, 6, 6, 34, 34);
    } else if (icon == MESHCORE_OPTIONS_ICON_CLOUD_OFF) {
        cloud(&p);
        stroke(&p, 6, 6, 34, 34);
    } else if (icon == MESHCORE_OPTIONS_ICON_BLUETOOTH) {
        bluetooth(&p);
    }
}
