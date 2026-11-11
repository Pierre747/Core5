#include "meshcore_navigation.h"
#include "meshcore_home.h"
#include "meshcore_typography.h"

static const struct {
    const char * button_text;
    const char * marker;
} tabs[MESHCORE_TAB_COUNT] = {
    {"01\nAccueil", NULL},
    {"02\nMessages", "02 / MESSAGES"},
    {"03\nContacts", "03 / CONTACTS"},
    {"04\nRéseau", "04 / RÉSEAU"},
    {"05\nRéglages", "05 / RÉGLAGES"},
};

/* Preserve the native widget's layout, sizing and event handling. */
static void style_surface(lv_obj_t * object)
{
    lv_obj_set_style_bg_color(object, lv_color_hex(0x0B0B10), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_radius(object, 0, 0);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_style_pad_gap(object, 0, 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
}

lv_obj_t * meshcore_navigation_create(lv_obj_t * parent)
{
    if(parent == NULL) {
        LV_LOG_ERROR("MeshCore navigation requires a live parent");
        return NULL;
    }
    lv_obj_t * navigation = lv_tabview_create(parent);
    if(navigation == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore navigation");
        return NULL;
    }
    style_surface(navigation);
    lv_obj_set_style_text_font(navigation, meshcore_typography_body(), 0);
    lv_obj_set_size(navigation, lv_pct(100), lv_pct(100));
    lv_obj_center(navigation);
    lv_obj_set_scrollable(navigation, false);
    lv_tabview_set_tab_bar_position(navigation, LV_DIR_BOTTOM);
    /* Touch target height, independent of the logical display width. */
    lv_tabview_set_tab_bar_size(navigation, LV_DPX(64));
    lv_obj_t * bar = lv_tabview_get_tab_bar(navigation);
    lv_obj_t * content = lv_tabview_get_content(navigation);
    if(bar == NULL || content == NULL) goto fail;
    style_surface(bar);
    style_surface(content);
    lv_obj_set_scrollable(bar, false);

    for(unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i) {
        lv_obj_t * page = lv_tabview_add_tab(navigation, tabs[i].button_text);
        if(page == NULL) goto fail;
        style_surface(page);
        lv_obj_set_scrollable(page, false);
        if(i == MESHCORE_TAB_HOME) {
            if(meshcore_home_create(page) == NULL) goto fail;
        }
        else {
            lv_obj_t * marker = lv_label_create(page);
            if(marker == NULL) goto fail;
            lv_label_set_text_static(marker, tabs[i].marker);
            lv_obj_set_style_text_font(marker, meshcore_typography_section(), 0);
            lv_obj_set_style_text_color(marker, lv_color_hex(0xA855F7), 0);
            lv_obj_set_style_text_align(marker, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_align(marker, LV_ALIGN_CENTER, 0, -24);
            lv_obj_t * body = lv_label_create(page);
            if(body == NULL) goto fail;
            lv_label_set_text_static(body, "Espace réservé");
            lv_obj_set_style_text_font(body, meshcore_typography_body(), 0);
            lv_obj_set_style_text_color(body, lv_color_hex(0xA855F7), 0);
            lv_obj_align(body, LV_ALIGN_CENTER, 0, 24);
        }

        lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)i);
        if(button == NULL) goto fail;
        style_surface(button);
        lv_obj_set_style_pad_all(button, 2, 0);
        lv_obj_set_style_text_font(button, meshcore_typography_navigation(
            lv_display_get_horizontal_resolution(lv_obj_get_display(navigation))), 0);
        lv_obj_set_style_text_color(button, lv_color_hex(0xAAA4B5), 0);
        lv_obj_set_style_text_align(button, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x241334), LV_STATE_CHECKED);
        lv_obj_set_style_text_color(button, lv_color_hex(0xA855F7), LV_STATE_CHECKED);
        lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(0xA855F7), LV_STATE_CHECKED);
        lv_obj_set_style_border_width(button, 2, LV_STATE_CHECKED);
    }
    lv_tabview_set_active(navigation, MESHCORE_TAB_HOME, LV_ANIM_OFF);
    return navigation;

fail:
    LV_LOG_ERROR("Cannot create MeshCore navigation content");
    lv_obj_delete(navigation);
    return NULL;
}
