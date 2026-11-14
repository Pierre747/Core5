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
