#include "meshcore_home.h"
#include "meshcore_typography.h"

lv_obj_t * meshcore_home_create(lv_obj_t * parent)
{
    if(parent == NULL) {
        LV_LOG_ERROR("MeshCore home requires a live parent");
        return NULL;
    }

    lv_obj_t * home = lv_obj_create(parent);
    if(home == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore home");
        return NULL;
    }

    lv_obj_remove_style_all(home);
    lv_obj_set_size(home, lv_pct(100), lv_pct(100));
    lv_obj_center(home);
    lv_obj_set_scrollable(home, false);
    lv_obj_set_clickable(home, false);
    lv_obj_set_style_bg_color(home, lv_color_hex(0x0B0B10), 0);
    lv_obj_set_style_bg_opa(home, LV_OPA_COVER, 0);

    lv_obj_t * title = lv_label_create(home);
    if(title == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore title");
        lv_obj_delete(home);
        return NULL;
    }
    /* Literal has static lifetime; LVGL does not need a text allocation. */
    lv_label_set_text_static(title, "MeshCore T5");
    lv_obj_set_style_text_font(title, meshcore_typography_title(), 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xA855F7), 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_center(title);

    /* A restrained geometric accent, with no timers or callback data. */
    lv_obj_t * accent = lv_obj_create(home);
    if(accent == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore accent");
        lv_obj_delete(home);
        return NULL;
    }
    lv_obj_remove_style_all(accent);
    lv_obj_set_size(accent, 64, 2);
    lv_obj_set_style_bg_color(accent, lv_color_hex(0xA855F7), 0);
    lv_obj_set_style_bg_opa(accent, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(accent, false);
    lv_obj_set_clickable(accent, false);
    lv_obj_align(accent, LV_ALIGN_CENTER, 0, 40);
    return home;
}
