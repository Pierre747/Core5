#ifndef MESHCORE_NAVIGATION_H
#define MESHCORE_NAVIGATION_H

/* Automatic MeshCore actions (advert position, automatic advert): checked this often. */
#define MESHCORE_NAVIGATION_MESH_MS 1000U
/* 0.9.53 (issue #6): nodes.txt and seen_nodes.txt, written at most this often;
 * 1.0.1 (issue #6, flash wear): every 10 min instead of 30 s, and before a
 * restart. Lost on a power cut: at most 10 min of what the adverts told,
 * which the next adverts tell again. */
#define MESHCORE_NAVIGATION_SAVE_MS 600000U
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

enum {
    MESHCORE_TAB_HOME,
    MESHCORE_TAB_MESSAGES,
    MESHCORE_TAB_CONTACTS,
    MESHCORE_TAB_MAP,
    MESHCORE_TAB_SETTINGS,
    MESHCORE_TAB_COUNT
};

/* Create a native LVGL tabview on the LVGL thread after display initialization.
 * Parent must be live and non-NULL. Returns NULL on failure.
 * Parent owns the entire tree, including LVGL's navigation callbacks.
 * A borrowed home pointer is cleared on deletion; user_data is reserved.
 * Use lv_tabview_* with this object for programmatic navigation; indices must
 * be less than MESHCORE_TAB_COUNT. */
lv_obj_t * meshcore_navigation_create(lv_obj_t * parent);
bool meshcore_navigation_select(lv_obj_t * navigation, unsigned int index);
lv_obj_t * meshcore_navigation_get_home(lv_obj_t * navigation);
/* Messages screen handle (see meshcore_messages.h), NULL once deleted. */
lv_obj_t * meshcore_navigation_get_messages(lv_obj_t * navigation);
/* Contacts screen handle (see meshcore_contacts.h), NULL once deleted. */
lv_obj_t * meshcore_navigation_get_contacts(lv_obj_t * navigation);
/* Map of the Carte page (see meshcore_map.h), NULL once deleted. */
lv_obj_t * meshcore_navigation_get_map(lv_obj_t * navigation);
/* Options screen (see meshcore_settings.h), NULL if absent. */
lv_obj_t * meshcore_navigation_get_settings(lv_obj_t * navigation);
/* Shows the model's device status (clock, Wi-Fi, battery) in the top bar.
 * The model is borrowed and must outlive the navigation, or be unbound with
 * NULL first. Without a model, values are shown as unknown. */
bool meshcore_navigation_bind_model(lv_obj_t * navigation, meshcore_model_t * model);
/* 0 (default): the screens follow every model change at once. Otherwise
 * changes are gathered and the screens refreshed once, period_ms after the
 * first one (the Tab5: hundreds of contacts arrive at start-up). */
void meshcore_navigation_set_deferred(lv_obj_t * navigation, uint32_t period_ms);
/* The new message banner (meshcore_notify.h), for tests. */
lv_obj_t * meshcore_navigation_get_notify(lv_obj_t * navigation);
/* 0.9.29: the icons beside the clock (MESHCORE_STATUSBAR_DND | _OFFLINE |
 * _UPDATE), and what a touch on one of them does (tests, the top bar). */
unsigned int meshcore_navigation_modes(lv_obj_t * navigation);
void meshcore_navigation_tap_mode(lv_obj_t * navigation, unsigned int mode);
/* Mode icons shown beside the clock (MESHCORE_STATUSBAR_DND | _OFFLINE,
 * 0.9.1): Ne pas déranger and Hors ligne, checked every second. */
unsigned int meshcore_navigation_status_modes(lv_obj_t * navigation);

/* 0.9.53 (issue #6): nodes.txt and seen_nodes.txt written now if they
 * changed (otherwise at most every MESHCORE_NAVIGATION_SAVE_MS): before a
 * restart. */
void meshcore_navigation_save_now(lv_obj_t *navigation);
#endif
