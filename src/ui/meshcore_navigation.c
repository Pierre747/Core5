#include "meshcore_navigation.h"
#include <stdio.h>
#include "app/meshcore_trace.h"
#include "app/meshcore_i18n.h"
#include "meshcore_chrome.h"
#include "meshcore_home.h"
#include "meshcore_map.h"
#include "meshcore_messages.h"
#include "meshcore_notify.h"
#include "meshcore_radio_sheet.h"
#include "meshcore_contacts.h"
#include "meshcore_device_settings.h"
#include "meshcore_device.h"
#include "meshcore_motion.h"
#include "app/meshcore_mesh_auto.h"
#include "app/meshcore_radio_link.h"
#include "meshcore_settings.h"
#include "meshcore_statusbar.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include "app/meshcore_names.h"
#include "app/meshcore_nodes_file.h"
#include "app/meshcore_seen.h"
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    lv_obj_t *pages[MESHCORE_TAB_COUNT];
    lv_obj_t *nav;             /* the navigation itself */
    meshcore_chrome_t *chrome; /* owned by the navigation object */
    meshcore_model_t *model;   /* borrowed, single subscription */
    lv_obj_t *messages;        /* Messages screen handle, inside its workspace */
    lv_obj_t *contacts;        /* Contacts screen handle, inside its workspace */
    lv_obj_t *settings;        /* Options screen handle, inside its workspace */
    lv_obj_t *map;             /* Carte map handle, inside its workspace */
    unsigned int shown;        /* page synced last */
    unsigned int wanted;       /* page asked while typed text waits for a choice */
    uint32_t defer_ms;         /* 0: refresh on every model change; else at most this often */
    uint32_t names_saved;      /* 0.9.44: alias generation last written to names.txt */
    bool names_loading;        /* reading names.txt: nothing to write back */
    uint32_t nodes_saved;      /* 0.9.49: detail generation last written to nodes.txt */
    uint32_t nodes_saved_at;   /* lv_tick of that write */
    lv_timer_t *refresh;       /* pending deferred refresh */
    lv_obj_t *notify;          /* new message banner, on the display's top layer */
    lv_timer_t *mesh_timer;    /* automatic MeshCore actions (0.8.0) */
    bool two_radios;           /* 0.9.28: the two-radios warning was shown for this time */
    char update_wait[24];      /* 0.9.29: a version whose banner could not show yet */
    int usb_problem;           /* 0.9.31: the hardware warning shown for this device */
    meshcore_ble_watch_t ble_watch; /* 0.9.40: companion lost / back banners */
    bool update_wait_beta;
    meshcore_mesh_auto_t mesh_auto;
} navigation_t;
static const char *const names[] = {N_("Home"), N_("Messages"), N_("Contacts"), N_("Map"), N_("Options")};
static void bubble_presses(lv_obj_t *object)
{
    lv_obj_set_event_bubble(object, true);
    for (uint32_t i = 0; i < lv_obj_get_child_count(object); ++i)
        bubble_presses(lv_obj_get_child(object, (int32_t)i));
}
lv_obj_t *meshcore_navigation_get_home(lv_obj_t *navigation)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    return s ? s->pages[0] : NULL;
}
lv_obj_t *meshcore_navigation_get_settings(lv_obj_t *navigation)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    return s ? s->settings : NULL;
}
lv_obj_t *meshcore_navigation_get_map(lv_obj_t *navigation)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    return s ? s->map : NULL;
}
lv_obj_t *meshcore_navigation_get_contacts(lv_obj_t *navigation)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    return s ? s->contacts : NULL;
}
lv_obj_t *meshcore_navigation_get_messages(lv_obj_t *navigation)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    return s ? s->messages : NULL;
}
static void sync_pages(lv_obj_t *navigation);
/* ABANDONNER on a page change: the typed text goes, the page changes. */
static void leave_anyway(void *user)
{
    lv_obj_t *navigation = user;
    navigation_t *s = lv_obj_get_user_data(navigation);
    if (!s || s->wanted >= MESHCORE_TAB_COUNT)
        return;
    meshcore_overlay_close_outside(s->pages[s->wanted]);
    meshcore_navigation_select(navigation, s->wanted);
}
/* 0.9.41: only the active tab of the rail is lit. On the Tab5 touch screen,
 * LVGL can leave a tab touched before "hovered" (a tap without movement
 * does not update the hover at the release), which lit it like the active
 * one (photo of 18/12): the transient states go from every other tab. */
static void rail_clear(lv_obj_t *navigation, unsigned int active)
{
    const lv_state_t stale = LV_STATE_HOVERED | LV_STATE_PRESSED | LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY;
    for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i) {
        lv_obj_t *button = lv_tabview_get_tab_button(navigation, (int32_t)i);
        if (button != NULL && i != active && (lv_obj_get_state(button) & stale) != 0)
            lv_obj_remove_state(button, stale);
    }
}

static void sync_pages(lv_obj_t *navigation)
{
    navigation_t *s = lv_obj_get_user_data(navigation);
    if (!s)
        return;
    unsigned int active = lv_tabview_get_tab_active(navigation);
    rail_clear(navigation, active);
    /* Leaving a page where typed text would be lost (a key, a password, a
     * name): back to it, and ask first. */
    if (active != s->shown && s->shown < MESHCORE_TAB_COUNT && s->pages[active] != NULL) {
        lv_obj_t *unsaved = meshcore_overlay_unsaved_outside(s->pages[active]);
        if (unsaved != NULL && meshcore_overlay_confirm(unsaved, leave_anyway, navigation)) {
            s->wanted = active;
            active = s->shown;
            lv_tabview_set_active(navigation, active, LV_ANIM_OFF);
        }
    }
    if (active != s->shown && active < MESHCORE_TAB_COUNT) {
        /* 0.9.19: the log says which page was on screen when (a flash, a lost transfer). */
        static const char *const names[MESHCORE_TAB_COUNT] = {"Home", "Messages", "Contacts", "Map", "Options"};
        meshcore_notice("ui", "page %s", names[active]);
    }
    s->shown = active;
    for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i)
        meshcore_workspace_set_active(s->pages[i],
                                      i == active && s->pages[i] && lv_obj_is_visible(s->pages[i]));
    /* Leaving Messages returns it to the conversation list. */
    if (active != MESHCORE_TAB_MESSAGES)
        meshcore_messages_close(s->messages);
    if (active != MESHCORE_TAB_CONTACTS)
        meshcore_contacts_dismiss(s->contacts);
    /* Leaving Options returns it to its tiles (0.8.2). */
    if (active != MESHCORE_TAB_SETTINGS)
        meshcore_settings_leave(s->settings);
    /* Whatever the module: nothing of a page left stays open over another. */
    if (s->pages[active] != NULL)
        meshcore_overlay_close_outside(s->pages[active]);
}
/* Messages cards: configured channels, direct-message conversations, rooms
 * listed below the cards; the unread messages of each in a badge (0.9.18). */
static void forward_messages(navigation_t *s, const meshcore_model_t *model)
{
    unsigned int channels = 0;
    bool known = model != NULL && meshcore_model_channel_count(model, &channels);
    static const meshcore_conversation_type_t types[3] = {MESHCORE_CONVERSATION_CHANNEL, MESHCORE_CONVERSATION_DIRECT,
                                                          MESHCORE_CONVERSATION_ROOM};
    int counts[3], unread[3];
    for (unsigned int i = 0; i < 3; ++i) {
        counts[i] = model ? (int)meshcore_model_conversation_count_of(model, types[i]) : -1;
        unread[i] = model ? (int)meshcore_model_unread_of(model, types[i]) : 0;
    }
    counts[0] = known ? (int)channels : -1; /* the radio's channels, listed or not */
    meshcore_workspace_set_messages(s->pages[MESHCORE_TAB_MESSAGES], counts, unread);
}
/* One listener for the whole navigation: status bar and page indicators. */
static void refresh_pages(navigation_t *s, const meshcore_model_t *model)
{
    meshcore_chrome_refresh(s->chrome);
    for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i) {
        meshcore_workspace_set_link(s->pages[i], meshcore_model_link(model));
        meshcore_workspace_set_radio(s->pages[i], meshcore_model_radio(model));
        meshcore_workspace_set_identity(s->pages[i], meshcore_model_self_name(model));
    }
    meshcore_home_update(s->pages[MESHCORE_TAB_HOME], model);
    forward_messages(s, model);
    meshcore_messages_update(s->messages);
    meshcore_contacts_update(s->contacts);
    meshcore_settings_update(s->settings);
    meshcore_notify_update(s->notify);
    meshcore_map_update(s->map);
}
static void deferred_refresh(lv_timer_t *t)
{
    navigation_t *s = lv_obj_get_user_data(lv_timer_get_user_data(t));
    if (s == NULL)
        return;
    s->refresh = NULL; /* one-shot: LVGL deletes it after this call */
    if (s->model != NULL)
        refresh_pages(s, s->model);
}
static void model_changed(const meshcore_model_t *model, void *user_data)
{
    navigation_t *s = lv_obj_get_user_data(user_data);
    if (!s)
        return;
    /* 0.9.44: a name given or removed by the user, kept at once. */
    if (!s->names_loading && meshcore_model_alias_generation(model) != s->names_saved) {
        s->names_saved = meshcore_model_alias_generation(model);
        const char *root = meshcore_device_storage();
        if (root != NULL && root[0] != '\0' && !meshcore_names_save(model, root))
            LV_LOG_WARN("names: not written to %s", root);
    }
    /* 0.9.49: what was learned of the nodes goes to the Tab5's memory, but
     * no longer from here: 0.9.53 (issue #6) writes it at most every
     * MESHCORE_NAVIGATION_SAVE_MS (save_learned). Written at each change,
     * a busy mesh (hundreds of contacts, Krakow) rewrote nodes.txt hundreds
     * of times inside the radio reading: the screen froze, the start guard
     * restarted the Tab5 and put the default settings back. */
    if (s->defer_ms == 0) {
        refresh_pages(s, model);
        return;
    }
    /* A burst of changes (hundreds of contacts read from the radio at
     * start-up) costs one refresh, not one per change. */
    if (s->refresh == NULL) {
        s->refresh = lv_timer_create(deferred_refresh, s->defer_ms, user_data);
        if (s->refresh == NULL) {
            refresh_pages(s, model);
            return;
        }
        lv_timer_set_repeat_count(s->refresh, 1);
    }
}
void meshcore_navigation_set_deferred(lv_obj_t *navigation, uint32_t period_ms)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    if (s != NULL)
        s->defer_ms = period_ms;
}
/* A client or a room touched in Contacts: its conversation in Messages. */
static void open_from_contacts(size_t conversation, void *user_data)
{
    lv_obj_t *nav = user_data;
    navigation_t *s = lv_obj_get_user_data(nav);
    if (s == NULL || s->messages == NULL)
        return;
    meshcore_navigation_select(nav, MESHCORE_TAB_MESSAGES);
    meshcore_messages_open(s->messages, conversation);
}
/* New message banner: tapping it opens the conversation. */
static void notify_open(void *user, size_t conversation)
{
    lv_obj_t *nav = user;
    navigation_t *s = lv_obj_get_user_data(nav);
    if (s == NULL || s->messages == NULL)
        return;
    meshcore_navigation_select(nav, MESHCORE_TAB_MESSAGES);
    meshcore_messages_open(s->messages, conversation);
}
static void notify_node(void *user, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    lv_obj_t *nav = user;
    navigation_t *s = lv_obj_get_user_data(nav);
    if (s == NULL || s->contacts == NULL)
        return;
    meshcore_navigation_select(nav, MESHCORE_TAB_CONTACTS);
    meshcore_contacts_show_node(s->contacts, key);
}
/* A new version (automatic check, 0.9.0): the banner; a tap opens
 * Options > À propos. Not shown now (a message banner, Ne pas déranger):
 * tried again every second until it is (0.9.29). */
static void update_notice(void *context, const char *version, bool beta)
{
    navigation_t *s = context != NULL ? lv_obj_get_user_data(context) : NULL;
    if (s == NULL || version == NULL)
        return;
    snprintf(s->update_wait, sizeof(s->update_wait), "%s", version);
    s->update_wait_beta = beta;
    if (s->notify != NULL && meshcore_notify_show_update(s->notify, version, beta))
        s->update_wait[0] = '\0';
}

static void notify_radio(void *user) /* 0.9.28 */
{
    lv_obj_t *nav = user;
    navigation_t *s = lv_obj_get_user_data(nav);
    if (s == NULL || s->settings == NULL)
        return;
    meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS);
    meshcore_settings_open(s->settings, MESHCORE_OPTIONS_RADIO);
}

/* 0.9.41: a message's path asked: the map on screen. */
static void path_shown(void *user)
{
    lv_obj_t *nav = user;
    if (nav != NULL && lv_obj_get_user_data(nav) != NULL)
        meshcore_navigation_select(nav, MESHCORE_TAB_MAP);
}

static void notify_update(void *user)
{
    lv_obj_t *nav = user;
    navigation_t *s = lv_obj_get_user_data(nav);
    if (s == NULL || s->settings == NULL)
        return;
    meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS);
    meshcore_settings_open(s->settings, MESHCORE_OPTIONS_ABOUT);
}

/* A touch on the update icon of the top bar (0.9.29): Options > À propos. */
static void mode_tap(void *user, unsigned int mode)
{
    if (mode == MESHCORE_STATUSBAR_UPDATE)
        notify_update(user);
    else if (mode == MESHCORE_STATUSBAR_BLUETOOTH) { /* 0.9.41: the RADIO sheet, quicker than the Options */
        lv_display_t *d = lv_display_get_default();
        meshcore_radio_sheet_open(d != NULL && lv_display_get_horizontal_resolution(d) < 600);
    }
}

/* The banner can go first (its layer is deleted with the display). */
static void notify_deleted(lv_event_t *e)
{
    navigation_t *s = lv_obj_get_user_data(lv_event_get_user_data(e));
    if (s != NULL && s->notify == lv_event_get_current_target(e))
        s->notify = NULL;
}
/* No banner for the conversation on screen. */
static bool notify_reading(void *user, size_t conversation)
{
    lv_obj_t *nav = user;
    navigation_t *s = lv_obj_get_user_data(nav);
    meshcore_messages_snapshot_t m;
    return s != NULL && s->messages != NULL && lv_tabview_get_tab_active(nav) == MESHCORE_TAB_MESSAGES &&
           meshcore_messages_snapshot(s->messages, &m) && m.open && m.conversation == conversation;
}
static void page_deleted(lv_event_t *e)
{
    if(lv_event_get_target(e) != lv_event_get_current_target(e)) return;
    lv_obj_t *nav = lv_event_get_user_data(e);
    navigation_t *s = lv_obj_get_user_data(nav);
    if (!s)
        return;
    for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i)
        if (s->pages[i] == lv_event_get_current_target(e)) {
            s->pages[i] = NULL;
            if (i == MESHCORE_TAB_MESSAGES)
                s->messages = NULL; /* deleted with its workspace */
            if (i == MESHCORE_TAB_CONTACTS)
                s->contacts = NULL;
            if (i == MESHCORE_TAB_SETTINGS)
                s->settings = NULL;
            if (i == MESHCORE_TAB_MAP)
                s->map = NULL;
        }
}
/* Automatic MeshCore actions: the position in adverts (Options > Profil),
 * from the GPS fix or the fixed position (a point touched on the map is
 * not "where I am"), and the automatic advert. */
/* Ne pas déranger and Hors ligne, as icons beside the clock (0.9.1); a new
 * version found (0.9.29) as a lit icon there and a pastille on Options,
 * on every page, until it is installed. */
static void sync_modes(navigation_t *s)
{
    bool update = meshcore_update_settings_available(NULL, 0);
    /* 0.9.40: the Bluetooth companion, lit when it answers, amber while it
     * connects or is lost. */
    meshcore_ble_icon_t ble =
        meshcore_radio_link_ble_icon(meshcore_radio_link_status(), meshcore_device_prefs()->ble_address[0] != '\0');
    meshcore_chrome_set_modes(s->chrome, (meshcore_device_dnd() ? MESHCORE_STATUSBAR_DND : 0U) |
                                             (meshcore_map_config()->offline_only ? MESHCORE_STATUSBAR_OFFLINE : 0U) |
                                             (update ? MESHCORE_STATUSBAR_UPDATE : 0U) |
                                             (ble != MESHCORE_BLE_ICON_NONE ? MESHCORE_STATUSBAR_BLUETOOTH : 0U) |
                                             (ble == MESHCORE_BLE_ICON_WAIT ? MESHCORE_STATUSBAR_BLUETOOTH_WAIT : 0U));
    lv_obj_t *button = s->nav != NULL ? lv_tabview_get_tab_button(s->nav, MESHCORE_TAB_SETTINGS) : NULL;
    if (button != NULL && lv_obj_has_state(button, MESHCORE_CHROME_BADGE) != update)
        lv_obj_set_state(button, MESHCORE_CHROME_BADGE, update);
}

/* 0.9.53 (issue #6): what was learned of the nodes (nodes.txt, internal
 * memory) and the nodes already announced (seen_nodes.txt), written at most
 * every MESHCORE_NAVIGATION_SAVE_MS, and only when they changed. The internal
 * flash takes a fraction of a second per file: never once per radio frame. */
static void save_learned(navigation_t *s, bool now)
{
    if (s == NULL)
        return;
    if (!now && lv_tick_elaps(s->nodes_saved_at) < MESHCORE_NAVIGATION_SAVE_MS)
        return;
    s->nodes_saved_at = lv_tick_get();
    meshcore_seen_flush();
    if (s->model == NULL || s->names_loading || meshcore_model_detail_generation(s->model) == s->nodes_saved)
        return;
    s->nodes_saved = meshcore_model_detail_generation(s->model);
    const char *root = meshcore_device_internal_storage();
    if (root != NULL && root[0] != '\0' && !meshcore_nodes_save(s->model, root))
        LV_LOG_WARN("nodes: not written to %s", root);
}

void meshcore_navigation_save_now(lv_obj_t *navigation)
{
    save_learned(navigation != NULL ? lv_obj_get_user_data(navigation) : NULL, true);
}

static void mesh_tick(lv_timer_t *t)
{
    navigation_t *s = lv_obj_get_user_data(lv_timer_get_user_data(t));
    if (s != NULL)
        sync_modes(s);
    save_learned(s, false);
    if (s != NULL && s->update_wait[0] != '\0' && s->notify != NULL) { /* 0.9.29 */
        if (!meshcore_update_settings_available(NULL, 0))
            s->update_wait[0] = '\0'; /* installed or withdrawn meanwhile */
        else if (meshcore_notify_show_update(s->notify, s->update_wait, s->update_wait_beta))
            s->update_wait[0] = '\0';
    }
    /* 0.9.28: two radios plugged in: the warning, once each time it starts. */
    const meshcore_radio_link_status_t *link = meshcore_radio_link_status();
    if (s != NULL && link->grove_also != s->two_radios) {
        s->two_radios = link->grove_also;
        if (link->grove_also && s->notify != NULL)
            meshcore_notify_show_radio(s->notify, link->device, link->port == MESHCORE_RADIO_PORT_BLE);
    }
    /* 0.9.40: the Bluetooth companion lost, then back. */
    if (s != NULL) {
        const meshcore_prefs_t *bp = meshcore_device_prefs();
        bool wanted = link->mode == MESHCORE_RADIO_LINK_BLUETOOTH ||
                      (link->mode == MESHCORE_RADIO_LINK_AUTO && bp->ble_address[0] != '\0');
        meshcore_ble_watch_event_t ev = meshcore_ble_watch(
            &s->ble_watch, lv_tick_get(), link->available && link->port == MESHCORE_RADIO_PORT_BLE && link->ready, wanted);
        if (ev != MESHCORE_BLE_WATCH_NONE && s->notify != NULL)
            meshcore_notify_show_ble(s->notify, ev == MESHCORE_BLE_WATCH_BACK, bp->ble_name);
    }
    /* 0.9.31: a device on the USB-A port that cannot work: once, as it is found. */
    if (s != NULL && (int)link->usb_problem != s->usb_problem) {
        s->usb_problem = (int)link->usb_problem;
        if (link->usb_problem != MESHCORE_USB_FINE && s->notify != NULL)
            meshcore_notify_show_hardware(s->notify, (int)link->usb_problem, link->usb_ids);
    }
    if (s == NULL || s->model == NULL)
        return;
    const meshcore_prefs_t *p = meshcore_device_prefs();
    meshcore_mesh_auto_input_t in = {.advert_every_min = p->advert_every_min, .position = p->advert_position};
    meshcore_map_position_t where;
    meshcore_map_position(&where);
    /* 0.9.8: the time zone follows any position (even approximate), the
     * battery curve gets its reading. */
    if (where.source != MESHCORE_MAP_POSITION_NONE)
        meshcore_device_position(where.point.latitude, where.point.longitude);
    const meshcore_device_status_t *power = meshcore_model_device(s->model);
    if (power != NULL)
        meshcore_device_battery(power->has_battery, power->battery_percent, power->charging, power->external_power);
    if (where.source == MESHCORE_MAP_POSITION_GPS || where.source == MESHCORE_MAP_POSITION_FIXED) {
        in.has_point = true;
        in.latitude_e6 = (int32_t)(where.point.latitude * 1e6 + (where.point.latitude >= 0 ? 0.5 : -0.5));
        in.longitude_e6 = (int32_t)(where.point.longitude * 1e6 + (where.point.longitude >= 0 ? 0.5 : -0.5));
    }
    uint32_t now;
    if (!meshcore_model_now(s->model, &now))
        now = lv_tick_get();
    meshcore_mesh_auto_step(&s->mesh_auto, s->model, &in, now);
}

/* What the screensaver summarizes: unread messages, nodes heard in the
 * last hour, the radio link and frequency. */
static bool saver_source(meshcore_screensaver_info_t *out, void *context)
{
    navigation_t *s = context != NULL ? lv_obj_get_user_data(context) : NULL;
    if (s == NULL || s->model == NULL)
        return false;
    out->unread = (int)meshcore_model_unread(s->model);
    uint32_t now;
    out->heard = meshcore_model_now(s->model, &now) ? (int)meshcore_model_heard_within(s->model, 3600000U, now) : -1;
    out->link = meshcore_model_link(s->model);
    const meshcore_radio_config_t *radio = meshcore_model_radio(s->model);
    out->frequency_hz = radio != NULL ? radio->frequency_hz : 0;
    /* 1.0.9: the watch board's battery and last node heard; the radar's
     * plots (as Home draws them), only for that style. */
    const meshcore_device_status_t *dv = meshcore_model_device(s->model);
    out->battery = dv != NULL && dv->has_battery ? (int)dv->battery_percent : -1;
    out->charging = dv != NULL && dv->charging;
    const meshcore_node_t *last = NULL;
    for (size_t i = 0; i < meshcore_model_node_count(s->model); ++i) {
        const meshcore_node_t *nd = meshcore_model_node(s->model, i);
        if (nd != NULL && nd->last_heard_ms != 0 && (last == NULL || nd->last_heard_ms > last->last_heard_ms))
            last = nd;
    }
    if (last != NULL && out->heard >= 0) {
        snprintf(out->last_name, sizeof(out->last_name), "%s", meshcore_model_node_name(s->model, last));
        out->last_age_s = now >= last->last_heard_ms ? (now - last->last_heard_ms) / 1000U : 0;
    }
    if (meshcore_device_prefs()->saver_style == MESHCORE_SAVER_RADAR) {
        meshcore_map_position_t own;
        char note[MESHCORE_RADAR_NOTE_SIZE];
        meshcore_map_position(&own);
        meshcore_home_plot(s->model, &own, out->plots, &out->plot_count, out->range, note);
    }
    return true;
}

static void nav_event(lv_event_t *e)
{
    lv_obj_t *nav = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != nav)
        return;
    navigation_t *s = lv_obj_get_user_data(nav);
    if (!s)
        return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_DELETE) {
        meshcore_device_clear_saver_source(nav);
        meshcore_update_settings_clear_notice(nav);
        if (s->model)
            meshcore_model_unsubscribe(s->model, model_changed, nav);
        if (s->refresh != NULL)
            lv_timer_delete(s->refresh);
        if (s->mesh_timer != NULL)
            lv_timer_delete(s->mesh_timer);
        if (s->notify != NULL) {
            lv_obj_t *notify = s->notify;
            s->notify = NULL;
            lv_obj_delete(notify);
        }
        lv_obj_set_user_data(nav, NULL);
        for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i)
            meshcore_workspace_set_active(s->pages[i], false);
        lv_free(s);
    } else if (code == LV_EVENT_VALUE_CHANGED || code == LV_EVENT_LAYOUT_CHANGED ||
               code == LV_EVENT_SIZE_CHANGED)
        sync_pages(nav);
}
/* 1.0.12: Options touched in the rail while one of its pages is open: back
 * to the tiles, as ‹ OPTIONS does (it did nothing: the tab was the active
 * one). */
static void settings_tab_clicked(lv_event_t *e)
{
    lv_obj_t *nav = lv_event_get_user_data(e);
    navigation_t *s = nav != NULL ? lv_obj_get_user_data(nav) : NULL;
    if (s == NULL || s->settings == NULL || lv_tabview_get_tab_active(nav) != MESHCORE_TAB_SETTINGS)
        return;
    if (meshcore_settings_opened(s->settings) >= 0)
        meshcore_settings_open(s->settings, -1);
}
static void content_event(lv_event_t *e)
{
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCROLL || code == LV_EVENT_SCROLL_BEGIN || code == LV_EVENT_SCROLL_END ||
        code == LV_EVENT_LAYOUT_CHANGED)
        sync_pages(lv_event_get_user_data(e));
}
bool meshcore_navigation_bind_model(lv_obj_t *navigation, meshcore_model_t *model)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    if (s == NULL)
        return false;
    if (model == s->model)
        return true;
    /* Subscribe first: on failure the previous binding stays untouched. */
    if (model && !meshcore_model_subscribe(model, model_changed, navigation))
        return false;
    if (s->model)
        meshcore_model_unsubscribe(s->model, model_changed, navigation);
    s->model = model;
    /* 0.9.44: the names given by the user, before anything shows a name. */
    if (model != NULL) {
        const char *root = meshcore_device_storage();
        s->names_loading = true;
        bool read = root != NULL && root[0] != '\0' && meshcore_names_load(model, root);
        s->names_loading = false;
        if (read)
            meshcore_notice("names", "%u name(s) given by the user read", (unsigned)meshcore_model_alias_count(model));
        s->names_saved = meshcore_model_alias_generation(model);
        const char *inner = meshcore_device_internal_storage(); /* 0.9.49 */
        s->names_loading = true;
        if (inner != NULL && inner[0] != '\0' && meshcore_nodes_load(model, inner))
            meshcore_notice("nodes", "%u repeater(s), room(s) or sensor(s) known from before read",
                            (unsigned)meshcore_model_detail_count(model));
        s->names_loading = false;
        s->nodes_saved = meshcore_model_detail_generation(model);
    }
    meshcore_device_set_saver_source(saver_source, navigation);
    meshcore_chrome_bind_model(s->chrome, model);
    meshcore_link_state_t link = model ? meshcore_model_link(model) : MESHCORE_LINK_DISCONNECTED;
    for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i) {
        meshcore_workspace_set_link(s->pages[i], link);
        meshcore_workspace_set_radio(s->pages[i], model ? meshcore_model_radio(model) : NULL);
        meshcore_workspace_set_identity(s->pages[i], model ? meshcore_model_self_name(model) : NULL);
    }
    meshcore_home_update(s->pages[MESHCORE_TAB_HOME], model);
    forward_messages(s, model);
    meshcore_messages_bind_model(s->messages, model);
    meshcore_contacts_bind_model(s->contacts, model);
    meshcore_settings_bind_model(s->settings, model);
    meshcore_home_bind_model(s->pages[MESHCORE_TAB_HOME], model);
    meshcore_notify_bind_model(s->notify, model);
    meshcore_map_bind_model(s->map, model);
    return true;
}

unsigned int meshcore_navigation_modes(lv_obj_t *navigation)
{
    navigation_t *s = navigation != NULL ? lv_obj_get_user_data(navigation) : NULL;
    return s != NULL ? meshcore_chrome_modes(s->chrome) : 0U;
}

void meshcore_navigation_tap_mode(lv_obj_t *navigation, unsigned int mode) { mode_tap(navigation, mode); }

lv_obj_t *meshcore_navigation_get_notify(lv_obj_t *navigation)
{
    navigation_t *s = navigation ? lv_obj_get_user_data(navigation) : NULL;
    return s ? s->notify : NULL;
}
bool meshcore_navigation_select(lv_obj_t *navigation, unsigned int index)
{
    if (!navigation || index >= MESHCORE_TAB_COUNT)
        return false;
    lv_tabview_set_active(navigation, index, LV_ANIM_OFF);
    sync_pages(navigation);
    return true;
}
static void surface(lv_obj_t *obj)
{
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_pad_gap(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
}
lv_obj_t *meshcore_navigation_create(lv_obj_t *parent)
{
    if (!parent) {
        LV_LOG_ERROR("Navigation requires a live parent");
        return NULL;
    }
    lv_obj_t *nav = lv_tabview_create(parent);
    if (!nav)
        return NULL;
    navigation_t *s = lv_zalloc(sizeof(*s));
    if (!s) {
        lv_obj_delete(nav);
        return NULL;
    }
    lv_obj_set_user_data(nav, s);
    if (lv_obj_add_event_cb(nav, nav_event, LV_EVENT_ALL, NULL) == NULL) {
        lv_obj_set_user_data(nav, NULL);
        lv_free(s);
        lv_obj_delete(nav);
        return NULL;
    }
    surface(nav);
    bool compact = meshcore_ui_compact(nav);
    /* Landscape but short (under 640 lines): the five tiles of the bar
     * are shorter to fit them. */
    lv_display_t *shown_on = lv_obj_get_display(nav);
    bool short_bar = !compact && shown_on != NULL && lv_display_get_vertical_resolution(shown_on) < 640;
    lv_obj_set_size(nav, lv_pct(100), lv_pct(100));
    lv_obj_center(nav);
    lv_obj_set_scrollable(nav, false);
    lv_obj_set_style_pad_top(nav, compact ? 52 : 73, 0);
    lv_tabview_set_tab_bar_position(nav, LV_DIR_LEFT);
    /* 0.9.26: the large text widens the rail by 20 px, names in full. */
    bool large = meshcore_typography_large();
    lv_tabview_set_tab_bar_size(nav, compact ? 48 : large ? 129 : 109);
    if (!meshcore_motion_attach(nav))
        goto fail;
    s->nav = nav;
    s->chrome = meshcore_chrome_attach(nav);
    if (!s->chrome)
        goto fail;
    meshcore_chrome_on_tap(s->chrome, mode_tap, nav);
    sync_modes(s);
    lv_obj_t *bar = lv_tabview_get_tab_bar(nav), *content = lv_tabview_get_content(nav);
    if (!bar || !content)
        goto fail;
    surface(bar);
    surface(content);
    /* Pages change only through the navigation: no swipe between pages, and
     * a wheel, a drag or a focus scroll can never slide the stack of pages
     * to another one behind the selected tab (lv_tabview_set_active still
     * scrolls it). Each page scrolls inside its own scrollers. */
    lv_obj_set_scroll_dir(content, LV_DIR_NONE);
    lv_obj_set_scrollable(bar, false);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x080712), 0);
    lv_obj_set_style_bg_opa(bar, 85, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x32283E), 0);
    lv_obj_set_style_pad_top(bar, compact ? 18 : short_bar ? 14 : 38, 0);
    lv_obj_set_style_pad_row(bar, compact ? 12 : short_bar ? 8 : 14, 0);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (lv_obj_add_event_cb(content, content_event, LV_EVENT_ALL, nav) == NULL)
        goto fail;
    for (unsigned int i = 0; i < MESHCORE_TAB_COUNT; ++i) {
        lv_obj_t *page = lv_tabview_add_tab(nav, _(names[i]));
        if (!page)
            goto fail;
        surface(page);
        lv_obj_set_scrollable(page, false);
        lv_obj_t *workspace = i == 0 ? meshcore_home_create(page) : meshcore_workspace_create(page, i);
        if (!workspace)
            goto fail;
        s->pages[i] = workspace;
        if (lv_obj_add_event_cb(workspace, page_deleted, LV_EVENT_DELETE, nav) == NULL)
            goto fail;
        if (i != 0) {
            lv_obj_t *body = meshcore_workspace_body(workspace);
            if (i == MESHCORE_TAB_MAP) {
                s->map = meshcore_map_create(workspace);
                if (!s->map)
                    goto fail;
            } else if (i == MESHCORE_TAB_SETTINGS) {
                s->settings = meshcore_settings_create(workspace);
                if (!s->settings)
                    goto fail;
            } else if (i == MESHCORE_TAB_MESSAGES) {
                s->messages = meshcore_messages_create(workspace);
                if (!s->messages)
                    goto fail;
            } else if (i == MESHCORE_TAB_CONTACTS) {
                s->contacts = meshcore_contacts_create(workspace);
                if (!s->contacts)
                    goto fail;
                meshcore_contacts_set_open(s->contacts, open_from_contacts, nav);
            } else {
                lv_obj_t *label =
                    meshcore_ui_label(body, _("Placeholder"), meshcore_typography_section(), 0xB7A3CF);
                if (!label)
                    goto fail;
                lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
                lv_obj_center(label);
            }
        }
        lv_obj_t *button = lv_tabview_get_tab_button(nav, (int32_t)i);
        if (!button)
            goto fail;
        if (i == MESHCORE_TAB_SETTINGS && lv_obj_add_event_cb(button, settings_tab_clicked, LV_EVENT_CLICKED, nav) == NULL)
            goto fail;
        surface(button);
        lv_obj_set_flex_grow(button, 0);
        /* Labelled tiles on the landscape layout: icon above a readable name,
         * one larger touch target. The compact layout keeps icons only. */
        lv_obj_set_size(button, compact ? 34 : large ? 118 : 98, compact ? 40 : short_bar ? 58 : large ? 84 : 78);
        lv_obj_set_style_radius(button, 9, 0);
        lv_obj_set_style_border_side(button, LV_BORDER_SIDE_FULL, 0);
        lv_obj_set_style_border_side(button, LV_BORDER_SIDE_FULL, LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_NONE, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(button, lv_color_hex(0xA25AFF), LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(button, 24, LV_STATE_CHECKED);
        lv_obj_set_style_border_color(button, lv_color_hex(0x945FE0), LV_STATE_CHECKED);
        lv_obj_set_style_border_opa(button, 230, LV_STATE_CHECKED);
        lv_obj_set_style_border_width(button, 1, LV_STATE_CHECKED);
        lv_obj_set_style_shadow_color(button, lv_color_hex(0x975DFF), LV_STATE_CHECKED);
        meshcore_ui_shadow(button, 18, LV_STATE_CHECKED);
        lv_obj_set_style_shadow_opa(button, 40, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x9950FF), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, 60, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x9950FF), LV_STATE_HOVERED);
        lv_obj_set_style_bg_opa(button, 30, LV_STATE_HOVERED);
        lv_obj_set_style_outline_color(button, lv_color_hex(0xDECAFF), LV_STATE_FOCUS_KEY);
        lv_obj_set_style_outline_width(button, 2, LV_STATE_FOCUS_KEY);
        lv_obj_t *label = lv_obj_get_child(button, 0);
        if (!label)
            goto fail;
        /* The label inherits font and state colours from its button. */
        /* Short tiles (480-576 lines): a smaller name under a higher icon. */
        lv_obj_set_style_text_font(button, meshcore_typography_navigation(short_bar ? 320 : 1280), 0);
        lv_obj_set_style_text_color(button, lv_color_hex(0x9C90B4), 0);
        lv_obj_set_style_text_color(button, lv_color_hex(0xE2CCFF), LV_STATE_CHECKED);
        lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, short_bar ? -5 : -7);
        lv_obj_set_hidden(label, compact);
        if (!meshcore_chrome_style_button(button, i))
            goto fail;
    }
    meshcore_mesh_auto_init(&s->mesh_auto);
    if ((s->mesh_timer = lv_timer_create(mesh_tick, MESHCORE_NAVIGATION_MESH_MS, nav)) == NULL)
        goto fail;
    {
        const meshcore_notify_ops_t ops = {
            .open = notify_open, .reading = notify_reading, .user = nav, .open_node = notify_node,
            .open_update = notify_update, .open_radio = notify_radio};
        lv_display_t *display = lv_obj_get_display(nav);
        s->notify = display ? meshcore_notify_create(lv_display_get_layer_top(display), &ops) : NULL;
        meshcore_map_set_path_hook(path_shown, nav); /* 0.9.41 */
        if (!s->notify || lv_obj_add_event_cb(s->notify, notify_deleted, LV_EVENT_DELETE, nav) == NULL)
            goto fail;
    }
    meshcore_update_settings_set_notice(update_notice, nav);
    lv_tabview_set_active(nav, 0, LV_ANIM_OFF);
    lv_obj_update_layout(nav);
    sync_pages(nav);
    bubble_presses(nav);
    return nav;
fail:
    LV_LOG_ERROR("Cannot assemble Vector navigation");
    lv_obj_delete(nav);
    return NULL;
}

unsigned int meshcore_navigation_status_modes(lv_obj_t *navigation)
{
    navigation_t *s = navigation != NULL ? lv_obj_get_user_data(navigation) : NULL;
    return s != NULL ? meshcore_chrome_modes(s->chrome) : 0U;
}
