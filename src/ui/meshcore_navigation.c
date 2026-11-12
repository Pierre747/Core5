#include "meshcore_navigation.h"
#include "meshcore_home.h"
#include "meshcore_typography.h"
#include "meshcore_map.h"
#include "meshcore_settings.h"

static const struct {
    const char * button_text;
    const char * marker;
} tabs[MESHCORE_TAB_COUNT] = {
    {"01\nAccueil", NULL},
    {"02\nMessages", "02 / MESSAGES"},
    {"03\nContacts", "03 / CONTACTS"},
    {"04\nCarte", NULL},
    {"05\nRéglages", NULL},
};

lv_obj_t * meshcore_navigation_get_home(lv_obj_t * navigation)
{
    return navigation == NULL ? NULL : lv_obj_get_user_data(navigation);
}

static void sync_home(lv_obj_t * navigation)
{
    lv_obj_t * home = meshcore_navigation_get_home(navigation);
    if(home != NULL) meshcore_home_set_active(home,
        lv_tabview_get_tab_active(navigation) == MESHCORE_TAB_HOME && lv_obj_is_visible(home));
}

static void home_deleted(lv_event_t * event)
{
    lv_obj_t * navigation = lv_event_get_user_data(event);
    if(meshcore_navigation_get_home(navigation) == lv_event_get_current_target(event)) {
        lv_obj_set_user_data(navigation, NULL);
    }
}

static void navigation_event(lv_event_t * event)
{
    lv_obj_t * navigation = lv_event_get_current_target(event);
    lv_event_code_t code = lv_event_get_code(event);
    if(code == LV_EVENT_DELETE) {
        lv_obj_t * home = meshcore_navigation_get_home(navigation);
        /* Clear before children disappear; content callbacks then become no-ops. */
        lv_obj_set_user_data(navigation, NULL);
        meshcore_home_set_active(home, false);
    }
    else if(code == LV_EVENT_VALUE_CHANGED || code == LV_EVENT_LAYOUT_CHANGED || code == LV_EVENT_SIZE_CHANGED) {
        sync_home(navigation);
    }
}

static void content_event(lv_event_t * event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if(code == LV_EVENT_SCROLL || code == LV_EVENT_SCROLL_BEGIN ||
       code == LV_EVENT_SCROLL_END || code == LV_EVENT_LAYOUT_CHANGED) {
        /* The parent navigation outlives its content and clears its home on DELETE. */
        sync_home(lv_event_get_user_data(event));
    }
}

bool meshcore_navigation_select(lv_obj_t * navigation, unsigned int index)
{
    if(navigation == NULL || index >= MESHCORE_TAB_COUNT) return false;
    lv_tabview_set_active(navigation, index, LV_ANIM_OFF);
    sync_home(navigation);
    return true;
}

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
    if(lv_obj_add_event_cb(navigation, navigation_event, LV_EVENT_ALL, NULL) == NULL) goto fail;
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
    if(lv_obj_add_event_cb(content, content_event, LV_EVENT_ALL, navigation) == NULL) goto fail;
    style_surface(bar);
    style_surface(content);
    lv_obj_set_scrollable(bar, false);

    for(unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i) {
        lv_obj_t * page = lv_tabview_add_tab(navigation, tabs[i].button_text);
        if(page == NULL) goto fail;
        style_surface(page);
        lv_obj_set_scrollable(page, false);
        if(i == MESHCORE_TAB_HOME) {
            lv_obj_t * home = meshcore_home_create(page);
            if(home == NULL) goto fail;
            lv_obj_set_user_data(navigation, home);
            if(lv_obj_add_event_cb(home, home_deleted, LV_EVENT_DELETE, navigation) == NULL) goto fail;
        }
        else if(i == MESHCORE_TAB_MAP) {
            if(meshcore_map_create(page) == NULL) goto fail;
        }
        else if(i == MESHCORE_TAB_SETTINGS) {
            if(meshcore_settings_create(page) == NULL) goto fail;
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
    lv_obj_update_layout(navigation);
    sync_home(navigation);
    return navigation;

fail:
    LV_LOG_ERROR("Cannot create MeshCore navigation content");
    lv_obj_delete(navigation);
    return NULL;
}
