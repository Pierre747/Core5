#include "meshcore_ui_common.h"

void meshcore_ui_surface(lv_obj_t * object)
{
    lv_obj_set_style_bg_color(object, lv_color_hex(0x0B0B10), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_radius(object, 0, 0);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_style_pad_gap(object, 0, 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
    lv_obj_set_scrollable(object, false);
}

lv_obj_t * meshcore_ui_panel(lv_obj_t * parent)
{
    if(parent == NULL) return NULL;
    lv_obj_t * object = lv_obj_create(parent);
    if(object == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore panel");
        return NULL;
    }
    meshcore_ui_surface(object);
    lv_obj_set_clickable(object, false);
    return object;
}

lv_obj_t * meshcore_ui_label(lv_obj_t * parent, const char * text,
                            const lv_font_t * font, uint32_t color)
{
    if(parent == NULL || text == NULL || font == NULL) return NULL;
    lv_obj_t * label = lv_label_create(parent);
    if(label == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore label");
        return NULL;
    }
    lv_label_set_text_static(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

bool meshcore_ui_compact(lv_obj_t * object)
{
    return lv_display_get_horizontal_resolution(lv_obj_get_display(object)) < 640;
}

/* Scrollbar in the CORE5 charter: thin violet gradient on a dark rail. The
 * rail is drawn by draw_rail() only while the content overflows. */
static void draw_rail(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (layer == NULL || lv_obj_get_scroll_top(obj) + lv_obj_get_scroll_bottom(obj) <= 0)
        return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int32_t border = lv_obj_get_style_border_width(obj, 0);
    lv_area_t rail = {a.x2 - border - 9, a.y1 + border, a.x2 - border, a.y2 - border};
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(0x150F20);
    d.bg_opa = LV_OPA_COVER;
    lv_draw_rect(layer, &d, &rail);
    rail.x2 = rail.x1;
    d.bg_color = lv_color_hex(0x2A2038);
    lv_draw_rect(layer, &d, &rail);
}

bool meshcore_ui_scroller(lv_obj_t *obj)
{
    lv_obj_set_scrollable(obj, true);
    lv_obj_set_scroll_dir(obj, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_elastic(obj, false);
    lv_obj_set_style_pad_right(obj, 14, 0); /* content stays left of the rail */
    lv_obj_set_style_width(obj, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(obj, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_ver(obj, 8, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xC99AFF), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x7B4FD0), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xE2CCFF), LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x9A6BE8), LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    return lv_obj_add_event_cb(obj, draw_rail, LV_EVENT_DRAW_MAIN_END, NULL) != NULL;
}
