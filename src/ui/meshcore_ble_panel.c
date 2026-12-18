#include "meshcore_ble_panel.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_prefs.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_pinpad.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REFRESH_MS 500U

typedef struct {
    lv_obj_t *root, *line, *buttons, *search, *forget, *list, *pad;
    lv_obj_t *found[MESHCORE_BLE_FOUND_MAX];
    meshcore_ble_found_t shown[MESHCORE_BLE_FOUND_MAX];
    size_t shown_count;
    /* 0.9.37: the other named devices of the last search */
    lv_obj_t *others_title, *others_list;
    lv_obj_t *other[MESHCORE_BLE_OTHERS_MAX];
    meshcore_ble_found_t others[MESHCORE_BLE_OTHERS_MAX];
    size_t others_count;
    bool waiting; /* a search asked while Bluetooth starts: it begins once ready */
    /* 0.9.40: the other companions paired before, one touch to use one */
    lv_obj_t *known_title, *known_list;
    lv_obj_t *known[MESHCORE_PREFS_BLE_OTHERS];
    char known_shown[MESHCORE_PREFS_BLE_OTHERS][18];
    /* 0.9.38: CANCEL, and a pairing started here (stopped if the panel is left) */
    lv_obj_t *cancel_row, *cancel;
    bool connecting, seen_busy, cancelled;
    meshcore_ble_found_t chosen; /* waiting for its PIN */
    bool choosing;
    lv_timer_t *timer;
    bool compact;
    char text[300];
} panel_t;

static panel_t *state(lv_obj_t *panel) { return panel != NULL ? lv_obj_get_user_data(panel) : NULL; }

static const char *state_text(const meshcore_ble_status_t *st)
{
    switch (st->state) {
    case MESHCORE_BLE_SCANNING:
        return _("Searching for companions (8 s)…");
    case MESHCORE_BLE_CONNECTING:
        return _("Connecting…");
    case MESHCORE_BLE_PAIRING:
        return _("Pairing (PIN)…");
    case MESHCORE_BLE_READY:
        return _("connected");
    default:
        return _("not connected");
    }
}

static void compose(panel_t *p, char *out, size_t size)
{
    const meshcore_ble_status_t *st = meshcore_ble_status();
    const meshcore_prefs_t *prefs = meshcore_device_prefs();
    const char *fail = meshcore_ble_fail_text(st->fail);
    if (!st->available && st->fail == MESHCORE_BLE_FAIL_NO_STACK) {
        snprintf(out, size, "%s", fail);
    } else if (!st->available && (p->waiting || st->starting)) {
        snprintf(out, size, "%s",
                 p->waiting ? _("Bluetooth starts on the Tab5 (a few seconds): the search begins as soon as it is ready.")
                            : _("Bluetooth starts on the Tab5 (a few seconds)…"));
    } else if (!st->available) {
        snprintf(out, size, "%s",
                 prefs->ble_address[0]
                     ? _("Bluetooth starts with the ESP32-C6 of the Tab5 (a few seconds after the start).")
                     : _("Bluetooth: on the Tab5, through its ESP32-C6. Flash your companion with the companion firmware "
                         "for Bluetooth, then SEARCH."));
    } else if (p->cancelled && st->state == MESHCORE_BLE_IDLE) {
        snprintf(out, size, "%s", _("Pairing cancelled. SEARCH, then touch your companion."));
    } else if (p->choosing) {
        snprintf(out, size, _("PIN of %s: 123456 by default, or the one shown on its screen."), p->chosen.name);
    } else if (st->state == MESHCORE_BLE_SCANNING) {
        snprintf(out, size, "%s", state_text(st));
    } else if (st->state == MESHCORE_BLE_CONNECTING || st->state == MESHCORE_BLE_PAIRING ||
               st->state == MESHCORE_BLE_READY) {
        if (st->state == MESHCORE_BLE_READY && st->has_peer_rssi) /* 0.9.41 */
            snprintf(out, size, _("%s: %s, signal %d dBm%s."), st->peer_name[0] ? st->peer_name : "MeshCore", state_text(st),
                     st->peer_rssi, st->peer_rssi < -90 ? _(" (weak: bring it closer)") : "");
        else
            snprintf(out, size, _("%s: %s."), st->peer_name[0] ? st->peer_name : "MeshCore", state_text(st));
    } else if (prefs->ble_address[0]) {
        snprintf(out, size, _("Paired: %s (%s), %s.%s%s"), prefs->ble_name[0] ? prefs->ble_name : "MeshCore",
                 prefs->ble_address, state_text(st), fail[0] ? " " : "", fail);
    } else if (fail[0]) {
        snprintf(out, size, "%s", fail);
    } else if (p->shown_count > 0) {
        snprintf(out, size, "%s", _("Touch your companion to pair it."));
    } else if (st->searches > 0 && p->others_count > 0) {
        snprintf(out, size, "%s",
                 _("No device says it is a MeshCore companion. If yours is among the other devices, touch it: CORE5 "
                   "checks it."));
    } else if (st->searches > 0) {
        snprintf(out, size, "%s",
                 _("No companion found. Check that it is on, flashed with the companion firmware for Bluetooth, and "
                   "not connected to a phone (a connected phone hides it), then SEARCH again."));
    } else {
        snprintf(out, size, "%s", _("No companion paired. SEARCH, then touch yours."));
    }
}

/* 0.9.38: the PIN keypad closes, and what was started here stops. */
static void cancel_now(panel_t *p, bool tell)
{
    bool was = p->choosing || p->connecting;
    if (p->choosing) {
        p->choosing = false;
        meshcore_pinpad_clear(p->pad);
    }
    if (p->connecting || meshcore_ble_status()->state == MESHCORE_BLE_CONNECTING ||
        meshcore_ble_status()->state == MESHCORE_BLE_PAIRING)
        meshcore_ble_request_cancel();
    p->connecting = p->seen_busy = false;
    p->cancelled = tell && was;
}

static void cancel_clicked(lv_event_t *e)
{
    panel_t *p = lv_event_get_user_data(e);
    cancel_now(p, true);
    meshcore_ble_panel_update(p->root);
}

/* Shown on the active screen or above it (the assistant sits on the top
 * layer), with no hidden parent: else the panel was left. */
static bool on_screen(lv_obj_t *obj)
{
    lv_obj_t *screen = lv_obj_get_screen(obj);
    if (screen != lv_screen_active() && screen != lv_layer_top() && screen != lv_layer_sys())
        return false;
    for (lv_obj_t *o = obj; o != NULL; o = lv_obj_get_parent(o))
        if (lv_obj_is_hidden(o))
            return false;
    return true;
}

static void search(panel_t *p)
{
    p->choosing = false;
    p->cancelled = false;
    p->waiting = !meshcore_ble_status()->available;
    meshcore_ble_request_scan();
    meshcore_ble_panel_update(p->root);
}

static void search_clicked(lv_event_t *e) { search(lv_event_get_user_data(e)); }

void meshcore_ble_panel_activate(lv_obj_t *panel)
{
    panel_t *p = state(panel);
    if (p == NULL)
        return;
    const meshcore_ble_status_t *st = meshcore_ble_status();
    bool busy = st->state == MESHCORE_BLE_SCANNING || st->state == MESHCORE_BLE_CONNECTING ||
                st->state == MESHCORE_BLE_PAIRING || st->state == MESHCORE_BLE_READY;
    if (meshcore_device_prefs()->ble_address[0] == '\0' && !busy && !p->choosing)
        search(p); /* 0.9.37: nothing paired yet: the search starts with the Bluetooth mode */
}

static void known_clicked(lv_event_t *e)
{
    panel_t *p = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (size_t i = 0; i < MESHCORE_PREFS_BLE_OTHERS; ++i)
        if (t == p->known[i]) {
            meshcore_prefs_t prefs = *meshcore_device_prefs();
            if (meshcore_prefs_ble_choose(&prefs, i))
                meshcore_device_set_prefs(&prefs); /* the firmware drops the one connected, reaches this one */
            p->cancelled = false;
        }
    meshcore_ble_panel_update(p->root);
}

static void forget_clicked(lv_event_t *e)
{
    panel_t *p = lv_event_get_user_data(e);
    p->choosing = false;
    /* Gone from the settings at once (0.9.40: the most recent other
     * companion takes its place); the firmware drops the link and keys. */
    meshcore_prefs_t prefs = *meshcore_device_prefs();
    meshcore_ble_request_forget_address(prefs.ble_address, prefs.ble_type);
    if (prefs.ble_address[0]) {
        meshcore_prefs_ble_forget(&prefs);
        meshcore_device_set_prefs(&prefs);
    }
    meshcore_ble_panel_update(p->root);
}

static void found_clicked(lv_event_t *e)
{
    panel_t *p = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (size_t i = 0; i < p->shown_count + p->others_count; ++i)
        if (i < p->shown_count ? t == p->found[i] : t == p->other[i - p->shown_count]) {
            p->chosen = i < p->shown_count ? p->shown[i] : p->others[i - p->shown_count];
            p->choosing = true;
            p->cancelled = false;
            meshcore_pinpad_clear(p->pad);
            meshcore_pinpad_set_title(p->pad, _("PIN OF THE COMPANION"));
            meshcore_pinpad_set_message(p->pad, "", false);
        }
    meshcore_ble_panel_update(p->root);
    if (p->choosing) { /* the keypad in view (the assistant's page scrolls) */
        lv_obj_update_layout(p->root);
        lv_obj_scroll_to_view_recursive(p->pad, LV_ANIM_OFF);
    }
}

static void pin_entered(lv_obj_t *pad, const char *pin, void *user_data)
{
    (void)pad;
    panel_t *p = user_data;
    if (!p->choosing)
        return;
    meshcore_ble_request_connect(&p->chosen, (uint32_t)strtoul(pin, NULL, 10));
    p->choosing = false;
    p->connecting = true; /* until ready or failed; CANCEL or leaving stops it */
    p->seen_busy = false;
    meshcore_ble_panel_update(p->root);
}

static void tick(lv_timer_t *t)
{
    lv_obj_t *root = lv_timer_get_user_data(t);
    panel_t *p = state(root);
    /* 0.9.38: Options or the assistant left, another page, another mode:
     * the PIN and a pairing started here are cancelled by themselves. */
    if (p != NULL && (p->choosing || p->connecting) && !on_screen(root))
        cancel_now(p, false);
    meshcore_ble_panel_update(root);
}

static void deleted(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != obj)
        return;
    panel_t *p = lv_obj_get_user_data(obj);
    if (p == NULL)
        return;
    if (p->timer != NULL)
        lv_timer_delete(p->timer);
    if (p->connecting) /* 0.9.38: the page closed during a pairing */
        meshcore_ble_request_cancel();
    lv_obj_set_user_data(obj, NULL);
    memset(&p->chosen, 0, sizeof(p->chosen));
    lv_free(p);
}

lv_obj_t *meshcore_ble_panel_create(lv_obj_t *parent, bool compact)
{
    panel_t *p = parent != NULL ? lv_zalloc(sizeof(*p)) : NULL;
    if (p == NULL)
        return NULL;
    p->root = lv_obj_create(parent);
    if (p->root == NULL || lv_obj_add_event_cb(p->root, deleted, LV_EVENT_DELETE, NULL) == NULL) {
        if (p->root != NULL)
            lv_obj_delete(p->root);
        lv_free(p);
        return NULL;
    }
    lv_obj_set_user_data(p->root, p);
    p->compact = compact;
    bool c = compact;
    meshcore_ui_surface(p->root);
    lv_obj_set_size(p->root, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(p->root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(p->root, c ? 3 : 8, 0);
    lv_obj_t *row = NULL;
    bool ok = (p->line = meshcore_form_text(p->root, "", true, 0xCBB8EA, true, c)) != NULL &&
              (row = p->buttons = meshcore_form_row(p->root, c)) != NULL &&
              (p->search = meshcore_form_button(row, _("SEARCH"), true, c, search_clicked, p)) != NULL &&
              (p->forget = meshcore_form_button(row, _("FORGET"), false, c, forget_clicked, p)) != NULL &&
              (p->list = meshcore_form_row(p->root, c)) != NULL &&
              (p->others_title = meshcore_form_text(p->root, _("Other devices nearby (touch one to try it):"), false,
                                                    0x9C8CB8, true, c)) != NULL &&
              (p->others_list = meshcore_form_row(p->root, c)) != NULL &&
              (p->known_title = meshcore_form_text(p->root, _("Other companions paired before (touch one to use it):"),
                                                   false, 0x9C8CB8, true, c)) != NULL &&
              (p->known_list = meshcore_form_row(p->root, c)) != NULL &&
              /* 0.9.38: CANCEL above the keypad, in view without scrolling */
              (p->cancel_row = meshcore_form_row(p->root, c)) != NULL &&
              (p->cancel = meshcore_form_button(p->cancel_row, _("CANCEL"), false, c, cancel_clicked, p)) != NULL &&
              (p->pad = meshcore_pinpad_create(p->root, c, pin_entered, p)) != NULL &&
              (p->timer = lv_timer_create(tick, REFRESH_MS, p->root)) != NULL;
    if (!ok) {
        lv_obj_delete(p->root); /* frees p */
        return NULL;
    }
    lv_obj_set_flex_flow(p->list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_flow(p->others_list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_flow(p->known_list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_hidden(p->pad, true);
    meshcore_pinpad_set_digits(p->pad, MESHCORE_PIN_MAX); /* 0.9.38: a Bluetooth PIN has six digits */
    meshcore_ble_panel_update(p->root);
    return p->root;
}

void meshcore_ble_panel_update(lv_obj_t *panel)
{
    panel_t *p = state(panel);
    if (p == NULL)
        return;
    const meshcore_ble_status_t *st = meshcore_ble_status();
    /* The list: what the last search found (kept once it is over). */
    bool changed = st->found_count != p->shown_count;
    for (size_t i = 0; !changed && i < st->found_count; ++i)
        changed = strcmp(st->found[i].address, p->shown[i].address) != 0 || strcmp(st->found[i].name, p->shown[i].name) != 0;
    if (changed && (st->found_count > 0 || st->state == MESHCORE_BLE_SCANNING)) {
        lv_obj_clean(p->list);
        memset(p->found, 0, sizeof(p->found));
        p->shown_count = 0;
        for (size_t i = 0; i < st->found_count && i < MESHCORE_BLE_FOUND_MAX; ++i) {
            char label[MESHCORE_BLE_NAME_SIZE + 16];
            snprintf(label, sizeof(label), "%s  %d dBm", st->found[i].name, st->found[i].rssi);
            p->found[i] = meshcore_form_button(p->list, label, false, p->compact, found_clicked, p);
            if (p->found[i] == NULL)
                break;
            p->shown[i] = st->found[i];
            p->shown_count = i + 1;
        }
    }
    /* 0.9.37: the other named devices, the same way. */
    changed = st->others_count != p->others_count;
    for (size_t i = 0; !changed && i < st->others_count; ++i)
        changed = strcmp(st->others[i].address, p->others[i].address) != 0 || strcmp(st->others[i].name, p->others[i].name) != 0;
    if (changed && (st->others_count > 0 || st->state == MESHCORE_BLE_SCANNING)) {
        lv_obj_clean(p->others_list);
        memset(p->other, 0, sizeof(p->other));
        p->others_count = 0;
        for (size_t i = 0; i < st->others_count && i < MESHCORE_BLE_OTHERS_MAX; ++i) {
            char label[MESHCORE_BLE_NAME_SIZE + 16];
            snprintf(label, sizeof(label), "%s  %d dBm", st->others[i].name, st->others[i].rssi);
            p->other[i] = meshcore_form_button(p->others_list, label, false, p->compact, found_clicked, p);
            if (p->other[i] == NULL)
                break;
            p->others[i] = st->others[i];
            p->others_count = i + 1;
        }
    }
    if (st->available || st->fail == MESHCORE_BLE_FAIL_NO_STACK || st->state == MESHCORE_BLE_SCANNING)
        p->waiting = false;
    bool busy = st->state == MESHCORE_BLE_SCANNING || st->state == MESHCORE_BLE_CONNECTING ||
                st->state == MESHCORE_BLE_PAIRING;
    /* 0.9.37: touchable while Bluetooth starts too (the search waits for it). */
    lv_obj_set_state(p->search, LV_STATE_DISABLED, busy || p->waiting);
    lv_obj_set_hidden(p->forget, meshcore_device_prefs()->ble_address[0] == '\0' && st->state != MESHCORE_BLE_READY);
    for (size_t i = 0; i < p->shown_count; ++i)
        lv_obj_set_state(p->found[i], LV_STATE_DISABLED, busy);
    for (size_t i = 0; i < p->others_count; ++i)
        lv_obj_set_state(p->other[i], LV_STATE_DISABLED, busy);
    lv_obj_set_hidden(p->list, p->shown_count == 0 || p->choosing);
    lv_obj_set_hidden(p->others_title, p->others_count == 0 || p->choosing);
    /* 0.9.40: the other companions paired before. */
    const meshcore_prefs_t *kp = meshcore_device_prefs();
    bool known_changed = false;
    for (size_t i = 0; i < MESHCORE_PREFS_BLE_OTHERS; ++i)
        known_changed |= strcmp(p->known_shown[i], kp->ble_others[i].address) != 0;
    if (known_changed) {
        lv_obj_clean(p->known_list);
        memset(p->known, 0, sizeof(p->known));
        memset(p->known_shown, 0, sizeof(p->known_shown));
        for (size_t i = 0; i < MESHCORE_PREFS_BLE_OTHERS && kp->ble_others[i].address[0] != '\0'; ++i) {
            p->known[i] = meshcore_form_button(p->known_list,
                                               kp->ble_others[i].name[0] ? kp->ble_others[i].name : kp->ble_others[i].address,
                                               false, p->compact, known_clicked, p);
            if (p->known[i] == NULL)
                break;
            snprintf(p->known_shown[i], sizeof(p->known_shown[i]), "%s", kp->ble_others[i].address);
        }
    }
    bool any_known = p->known[0] != NULL;
    lv_obj_set_hidden(p->known_title, !any_known || p->choosing);
    lv_obj_set_hidden(p->known_list, !any_known || p->choosing);
    for (size_t i = 0; i < MESHCORE_PREFS_BLE_OTHERS; ++i)
        if (p->known[i] != NULL)
            lv_obj_set_state(p->known[i], LV_STATE_DISABLED, busy);
    lv_obj_set_hidden(p->others_list, p->others_count == 0 || p->choosing);
    lv_obj_set_hidden(p->pad, !p->choosing);
    /* 0.9.38: a pairing started here is over (ready, refused, out of reach). */
    if (p->connecting) {
        if (busy)
            p->seen_busy = true;
        else if (st->state == MESHCORE_BLE_READY || (p->seen_busy && st->state == MESHCORE_BLE_IDLE) ||
                 st->fail != MESHCORE_BLE_FAIL_NONE)
            p->connecting = p->seen_busy = false;
    }
    lv_obj_set_hidden(p->cancel_row, !(p->choosing || st->state == MESHCORE_BLE_CONNECTING ||
                                       st->state == MESHCORE_BLE_PAIRING || (p->connecting && !p->seen_busy)));
    lv_obj_set_hidden(p->buttons, p->choosing);
    char text[sizeof(p->text)];
    compose(p, text, sizeof(text));
    snprintf(p->text, sizeof(p->text), "%s", text);
    meshcore_form_set(p->line, p->text);
}

bool meshcore_ble_panel_snapshot(lv_obj_t *panel, meshcore_ble_panel_snapshot_t *out)
{
    panel_t *p = state(panel);
    if (p == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->search = p->search;
    out->forget = p->forget;
    out->pad = p->pad;
    for (size_t i = 0; i < p->shown_count; ++i)
        out->found[i] = p->found[i];
    for (size_t i = 0; i < p->others_count; ++i)
        out->others[i] = p->other[i];
    out->waiting = p->waiting;
    out->cancel = p->cancel;
    for (size_t i = 0; i < MESHCORE_PREFS_BLE_OTHERS; ++i)
        out->known[i] = p->known[i];
    out->connecting = p->connecting;
    snprintf(out->line, sizeof(out->line), "%s", p->text);
    out->pin_shown = p->choosing;
    return true;
}
