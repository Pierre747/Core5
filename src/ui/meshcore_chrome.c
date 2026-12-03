#include "meshcore_chrome.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdint.h>
static void line(lv_layer_t *layer, int32_t x, int32_t y, int32_t xx, int32_t yy, uint32_t color,
                 lv_opa_t opa)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = lv_color_hex(color);
    d.opa = opa;
    d.width = 1;
    d.p1.x = x;
    d.p1.y = y;
    d.p2.x = xx;
    d.p2.y = yy;
    lv_draw_line(layer, &d);
}
static void text(lv_layer_t *layer, const char *value, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
                 uint32_t color, int32_t space)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = font;
    d.text = value;
    d.color = lv_color_hex(color);
    d.letter_space = space;
    d.text_static = 1;
    lv_area_t a = {x, y, x + w - 1, y + font->line_height + 1};
    lv_draw_label(layer, &d, &a);
}
static void chrome(lv_event_t *e)
{
    lv_obj_t *nav = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != nav)
        return;
    lv_layer_t *l = lv_event_get_layer(e);
    if (!l)
        return;
    lv_area_t a;
    lv_obj_get_coords(nav, &a);
    int32_t w = lv_area_get_width(&a);
    bool compact = meshcore_ui_compact(nav);
    int32_t top = compact ? 52 : 73, foot = compact ? 24 : 43;
    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = lv_color_hex(0x080711);
    bg.bg_opa = 100;
    lv_area_t b = {a.x1, a.y1, a.x2, a.y1 + top - 1};
    lv_draw_rect(l, &bg, &b);
    b.y1 = a.y2 - foot + 1;
    b.y2 = a.y2;
    bg.bg_opa = 150;
    lv_draw_rect(l, &bg, &b);
    line(l, a.x1, a.y1 + top, a.x2, a.y1 + top, 0x55436B, 119);
    line(l, a.x1, a.y2 - foot, a.x2, a.y2 - foot, 0x483A5A, 128);
    int32_t cx = a.x1 + (compact ? 22 : 52), cy = a.y1 + top / 2, r = compact ? 11 : 18;
    line(l, cx, cy - r, cx + r, cy, 0xAE72FD, 255);
    line(l, cx + r, cy, cx, cy + r, 0xAE72FD, 255);
    line(l, cx, cy + r, cx - r, cy, 0xAE72FD, 255);
    line(l, cx - r, cy, cx, cy - r, 0xAE72FD, 255);
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.radius = LV_RADIUS_CIRCLE;
    dot.bg_color = lv_color_hex(0xAD79FF);
    dot.shadow_color = lv_color_hex(0x8933FF);
    dot.shadow_width = 18;
    dot.shadow_opa = 80;
    b = (lv_area_t){cx - 4, cy - 4, cx + 4, cy + 4};
    lv_draw_rect(l, &dot, &b);
    text(l, "CORE5", a.x1 + (compact ? 42 : 78), a.y1 + (compact ? 8 : 17), w - 80,
         meshcore_typography_brand(), 0xEEE5FF, compact ? 1 : 5);
    text(l, "MESHCORE • TAB5", a.x1 + (compact ? 42 : 78), a.y1 + (compact ? 32 : 43), w - 60,
         meshcore_typography_mono(), 0xB4A7C8, compact ? 0 : 1);
    if (!compact) {
        lv_draw_arc_dsc_t online;
        lv_draw_arc_dsc_init(&online);
        online.center = (lv_point_t){a.x2 - 173, a.y1 + 35};
        online.radius = 4;
        online.width = 1;
        online.start_angle = 0;
        online.end_angle = 360;
        online.color = lv_color_hex(0xC6A2FF);
        lv_draw_arc(l, &online);
        text(l, "UI CONCEPT V3.0     SIMULATION ONLINE", a.x2 - 300, a.y1 + 29, 290,
             meshcore_typography_mono(), 0xB4A7C8, 0);
        text(l, "MESHCORE TAB5 // MOTION DESIGN STUDY", a.x1 + 38, a.y2 - 25, 500,
             meshcore_typography_micro(), 0x786E8D, 1);
        text(l, "DEMO DATA • NO DEVICE CONNECTED", a.x2 - 260, a.y2 - 25, 250, meshcore_typography_micro(),
             0x9D87B7, 1);
        text(l, "MC / UI-LAB", a.x1 + 18, a.y2 - 67, 95, meshcore_typography_micro(), 0x70617B, 0);
    } else
        text(l, "DEMO DATA • NO DEVICE CONNECTED", a.x1 + 14, a.y2 - 17, w - 20, meshcore_typography_micro(),
             0x9D87B7, 1);
}
static void icon(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != obj)
        return;
    lv_layer_t *l = lv_event_get_layer(e);
    if (!l)
        return;
    unsigned int index = (unsigned int)(uintptr_t)lv_event_get_user_data(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    /* With a visible name below, the icon sits in the upper part of the tile. */
    lv_obj_t *name = lv_obj_get_child(obj, 0);
    bool labelled = name != NULL && !lv_obj_is_hidden(name);
    int32_t cx = (a.x1 + a.x2) / 2, cy = labelled ? a.y1 + 27 : (a.y1 + a.y2) / 2;
    int32_t mid = (a.y1 + a.y2) / 2;
    uint32_t color = lv_obj_has_state(obj, LV_STATE_CHECKED) ? 0xD9B8FF : 0x8F82A9;
    if (lv_obj_has_state(obj, LV_STATE_CHECKED))
        line(l, a.x1 - (labelled ? 4 : 8), mid - 12, a.x1 - (labelled ? 4 : 8), mid + 12, 0xC99AFF, 255);
    if (index == 0) {
        for (int32_t j = 0; j < 4; ++j) {
            int32_t x = cx - 8 + (j % 2) * 10, y = cy - 8 + (j / 2) * 10;
            line(l, x, y, x + 6, y, color, 255);
            line(l, x, y + 6, x + 6, y + 6, color, 255);
            line(l, x, y, x, y + 6, color, 255);
            line(l, x + 6, y, x + 6, y + 6, color, 255);
        }
    } else if (index == 1) {
        line(l, cx - 9, cy - 7, cx + 9, cy - 7, color, 255);
        line(l, cx - 9, cy - 7, cx - 9, cy + 5, color, 255);
        line(l, cx + 9, cy - 7, cx + 9, cy + 5, color, 255);
        line(l, cx + 9, cy + 5, cx - 2, cy + 5, color, 255);
        line(l, cx - 2, cy + 5, cx - 7, cy + 9, color, 255);
        line(l, cx - 7, cy + 9, cx - 7, cy + 5, color, 255);
        line(l, cx - 5, cy - 2, cx + 5, cy - 2, color, 255);
    } else if (index == 2) {
        lv_draw_arc_dsc_t d;
        lv_draw_arc_dsc_init(&d);
        d.center = (lv_point_t){cx, cy - 5};
        d.radius = 4;
        d.start_angle = 0;
        d.end_angle = 360;
        d.width = 1;
        d.color = lv_color_hex(color);
        lv_draw_arc(l, &d);
        d.center.y = cy + 7;
        d.radius = 8;
        d.start_angle = 180;
        d.end_angle = 360;
        lv_draw_arc(l, &d);
        line(l, cx - 8, cy + 7, cx + 8, cy + 7, color, 255);
    } else if (index == 3) {
        const int32_t xs[] = {-8, -3, 3, 8}, ys[] = {-7, -9, -7, -9};
        for (int i = 0; i < 4; ++i)
            line(l, cx + xs[i], cy + ys[i], cx + xs[i], cy + ys[i] + 16, color, 255);
        for (int i = 0; i < 3; ++i) {
            line(l, cx + xs[i], cy + ys[i], cx + xs[i + 1], cy + ys[i + 1], color, 255);
            line(l, cx + xs[i], cy + ys[i] + 16, cx + xs[i + 1], cy + ys[i + 1] + 16, color, 255);
        }
    } else {
        for (int32_t i = 0; i < 3; ++i) {
            int32_t y = cy - 6 + i * 6;
            line(l, cx - 9, y, cx + 9, y, color, 255);
            lv_draw_rect_dsc_t d;
            lv_draw_rect_dsc_init(&d);
            d.bg_color = lv_color_hex(0x080811);
            d.bg_opa = 255;
            d.border_width = 1;
            d.border_color = lv_color_hex(color);
            d.radius = LV_RADIUS_CIRCLE;
            int32_t x = cx + (i == 1 ? 4 : -4);
            lv_area_t b = {x - 2, y - 2, x + 2, y + 2};
            lv_draw_rect(l, &d, &b);
        }
    }
}
bool meshcore_chrome_attach(lv_obj_t *navigation)
{
    return navigation && lv_obj_add_event_cb(navigation, chrome, LV_EVENT_DRAW_POST, NULL) != NULL;
}
bool meshcore_chrome_style_button(lv_obj_t *b, unsigned int index)
{
    if (!b || index >= 5)
        return false;
    lv_obj_set_overflow_visible(b, true);
    return lv_obj_add_event_cb(b, icon, LV_EVENT_DRAW_MAIN, (void *)(uintptr_t)index) != NULL;
}
