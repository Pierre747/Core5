#include "meshcore_wifi_settings.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_keys.h"
#include "meshcore_connectivity.h"
#include "meshcore_field.h"
#include "meshcore_keyboard.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define ROWS MESHCORE_WIFI_SETTINGS_ROWS

typedef struct {
    lv_obj_t *workspace, *section, *summary, *section_switch, *networks_button;
    lv_obj_t *scrim, *panel, *content, *close, *status, *sheet_switch, *scan, *disconnect, *list, *store_note;
    lv_obj_t *row[ROWS], *forget[ROWS];
    char ssid[ROWS][MESHCORE_WIFI_SSID_SIZE];
    unsigned int rows, known_rows;
    uint32_t shown_generation;
    lv_timer_t *live;
    lv_obj_t *editor, *editor_panel, *editor_title, *field, *editor_status, *editor_reveal, *editor_connect,
        *editor_cancel, *keyboard;
    char editing[MESHCORE_WIFI_SSID_SIZE];
    bool compact, updating;
} wifi_ui_t;

static wifi_ui_t *state(lv_obj_t *section) { return section ? lv_obj_get_user_data(section) : NULL; }
static const lv_font_t *small(const wifi_ui_t *s) { return s->compact ? meshcore_typography_micro() : meshcore_typography_mono(); }
static meshcore_wifi_t *wifi(void) { return meshcore_connectivity_wifi(); }

static lv_obj_t *box(lv_obj_t *parent, bool clickable)
{
    lv_obj_t *b = lv_obj_create(parent);
    if (b != NULL) {
        meshcore_ui_surface(b);
        lv_obj_set_clickable(b, clickable);
    }
    return b;
}

static lv_obj_t *text(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t color, bool wrap)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, value);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    if (wrap) {
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(l, lv_pct(100));
    }
    return l;
}

static void set_text(lv_obj_t *label, const char *value)
{
    if (label != NULL && strcmp(lv_label_get_text(label), value) != 0)
        lv_label_set_text(label, value);
}

static lv_obj_t *button(wifi_ui_t *s, lv_obj_t *parent, const char *label, bool primary, lv_event_cb_t cb)
{
    bool c = s->compact;
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, c ? meshcore_typography_micro() : meshcore_typography_controls(), 0xF0E8FF, false) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, c ? 28 : 40);
    lv_obj_set_style_pad_hor(b, c ? 8 : 16, 0);
    lv_obj_set_style_radius(b, 9, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x7B5BB0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 100, LV_STATE_DISABLED);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_obj_center(l);
    return b;
}

static lv_obj_t *row_of(lv_obj_t *parent, bool compact)
{
    lv_obj_t *r = box(parent, false);
    if (r == NULL)
        return NULL;
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, compact ? 4 : 10, 0);
    lv_obj_set_style_pad_row(r, compact ? 3 : 6, 0);
    return r;
}

static lv_obj_t *wifi_switch(wifi_ui_t *s, lv_obj_t *parent, lv_event_cb_t cb)
{
    lv_obj_t *sw = lv_switch_create(parent);
    if (sw == NULL || lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, s) == NULL)
        return NULL;
    lv_obj_set_size(sw, s->compact ? 34 : 50, s->compact ? 18 : 26);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x2A1F3D), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x9A5DFF), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0xF0E8FF), LV_PART_KNOB);
    lv_obj_set_style_opa(sw, 100, LV_STATE_DISABLED);
    return sw;
}

/* Four bars, lit up to the signal. */
static void bars(lv_obj_t *parent, int rssi, bool compact)
{
    lv_obj_t *holder = box(parent, false);
    if (holder == NULL)
        return;
    unsigned int lit = meshcore_wifi_bars(rssi);
    int unit = compact ? 3 : 4;
    lv_obj_set_size(holder, 4 * (unit + 2), unit * 4 + 2);
    for (unsigned int i = 0; i < 4; ++i) {
        lv_obj_t *b = box(holder, false);
        if (b == NULL)
            return;
        int h = unit * (int)(i + 1);
        lv_obj_set_size(b, unit, h);
        lv_obj_set_pos(b, (int)i * (unit + 2), unit * 4 + 2 - h);
        lv_obj_set_style_radius(b, 1, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(i < lit ? 0xC99AFF : 0x3A2A55), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    }
}

/* ---- Actions ---------------------------------------------------------------------------- */

static void refresh(wifi_ui_t *s, bool force);

static void switch_changed(lv_event_t *e)
{
    wifi_ui_t *s = lv_event_get_user_data(e);
    if (s->updating)
        return;
    bool on = lv_obj_has_state(lv_event_get_current_target(e), LV_STATE_CHECKED);
    if (wifi() == NULL) { /* the Wi-Fi chip did not answer: turning on tries it again */
        if (on)
            meshcore_connectivity_retry();
        refresh(s, true);
        return;
    }
    meshcore_wifi_enable(wifi(), on);
    if (on)
        meshcore_wifi_scan(wifi());
    refresh(s, true);
}

static void scan_clicked(lv_event_t *e)
{
    wifi_ui_t *s = lv_event_get_user_data(e);
    meshcore_wifi_scan(wifi());
    refresh(s, false);
}

static void disconnect_clicked(lv_event_t *e)
{
    wifi_ui_t *s = lv_event_get_user_data(e);
    meshcore_wifi_disconnect(wifi());
    refresh(s, true);
}

/* ---- Password editor ------------------------------------------------------------------------- */

static void wipe_field(lv_obj_t *field)
{
    char *t = field ? (char *)lv_textarea_get_text(field) : NULL;
    if (t != NULL)
        meshcore_keys_wipe(t, strlen(t));
    if (field != NULL)
        lv_textarea_set_text(field, "");
}

static void wipe_on_delete(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    char *t = lv_event_get_target(e) == obj ? (char *)lv_textarea_get_text(obj) : NULL;
    if (t != NULL)
        meshcore_keys_wipe(t, strlen(t));
}

static void editor_close(wifi_ui_t *s)
{
    wipe_field(s->field);
    meshcore_field_mask(s->field);
    lv_keyboard_set_textarea(s->keyboard, NULL);
    meshcore_keyboard_set_target(s->keyboard, NULL);
    lv_obj_set_hidden(s->editor, true);
    meshcore_overlay_hidden(s->editor);
}

static void editor_close_overlay(void *user) { editor_close(user); }
/* A password typed and not sent: closing would lose it. */
static bool editor_unsaved(void *user) { return lv_textarea_get_text(((wifi_ui_t *)user)->field)[0] != '\0'; }
static const meshcore_overlay_ops_t editor_ops = {editor_close_overlay, editor_unsaved};

static void editor_backdrop_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        meshcore_overlay_request_close(lv_event_get_current_target(e));
}

static void editor_open(wifi_ui_t *s, const char *ssid)
{
    char title[80];
    snprintf(s->editing, sizeof(s->editing), "%s", ssid);
    snprintf(title, sizeof(title), _("PASSWORD • %s"), ssid);
    set_text(s->editor_title, title);
    wipe_field(s->field);
    meshcore_field_mask(s->field);
    set_text(s->editor_status, _("8 to 63 characters (WPA2)."));
    lv_obj_set_hidden(s->editor, false);
    lv_obj_move_foreground(s->editor);
    meshcore_overlay_shown(s->editor, &editor_ops, s);
    meshcore_keyboard_show(s->keyboard, true);
    lv_keyboard_set_textarea(s->keyboard, s->field);
    meshcore_keyboard_set_target(s->keyboard, s->field);
    meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_PLAIN);
    lv_obj_move_foreground(s->keyboard);
    lv_obj_add_state(s->field, LV_STATE_FOCUSED);
    /* Keyboard over the body, at its bottom; panel at the top. */
    lv_obj_t *body = meshcore_workspace_body(s->workspace);
    lv_obj_update_layout(s->editor);
    lv_area_t b, w;
    lv_obj_get_coords(body, &b);
    lv_obj_get_coords(s->editor, &w);
    if (!meshcore_keyboard_docked(s->keyboard)) { /* docked: across the screen's bottom already */
        lv_obj_set_width(s->keyboard, lv_area_get_width(&b));
        lv_obj_set_align(s->keyboard, LV_ALIGN_TOP_LEFT);
        lv_obj_set_pos(s->keyboard, b.x1 - w.x1, b.y2 - w.y1 + 1 - lv_obj_get_height(s->keyboard));
    }
    lv_obj_align(s->editor_panel, LV_ALIGN_TOP_MID, 0, s->compact ? 4 : 10);
}

static void editor_connect(wifi_ui_t *s)
{
    const char *password = lv_textarea_get_text(s->field);
    size_t n = strlen(password);
    if (n < 8 || n >= MESHCORE_WIFI_PASSWORD_SIZE) {
        set_text(s->editor_status, _("Password of 8 to 63 characters."));
        lv_obj_set_style_text_color(s->editor_status, lv_color_hex(0xFF8FB5), 0);
        return;
    }
    if (!meshcore_wifi_connect(wifi(), s->editing, password)) {
        set_text(s->editor_status, _("Cannot connect: Wi-Fi off?"));
        return;
    }
    editor_close(s);
    refresh(s, true);
}

static void editor_connect_clicked(lv_event_t *e) { editor_connect(lv_event_get_user_data(e)); }
static void editor_cancel_clicked(lv_event_t *e) { editor_close(lv_event_get_user_data(e)); }

static void editor_keyboard(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user)
{
    (void)keyboard;
    if (action == MESHCORE_KEYBOARD_ENTER)
        editor_connect(user);
    else
        editor_close(user);
}

/* ---- Network rows -------------------------------------------------------------------------- */

static int row_index(wifi_ui_t *s, lv_obj_t *target, lv_obj_t *const *list)
{
    for (unsigned int i = 0; i < s->rows; ++i)
        if (list[i] == target)
            return (int)i;
    return -1;
}

static void network_clicked(lv_event_t *e)
{
    wifi_ui_t *s = lv_event_get_user_data(e);
    int i = row_index(s, lv_event_get_current_target(e), s->row);
    meshcore_wifi_t *w = wifi();
    if (i < 0 || w == NULL)
        return;
    const meshcore_wifi_status_t *st = meshcore_wifi_status(w);
    for (size_t k = 0; k < st->network_count; ++k) {
        const meshcore_wifi_network_t *n = &st->networks[k];
        if (strcmp(n->ssid, s->ssid[i]) != 0)
            continue;
        if (st->link == MESHCORE_WIFI_LINK_CONNECTED && strcmp(st->ssid, n->ssid) == 0)
            return; /* already there */
        if (n->secure && !n->known)
            editor_open(s, n->ssid);
        else
            meshcore_wifi_connect(w, n->ssid, NULL);
        return;
    }
}

static void forget_async(void *user)
{
    wifi_ui_t *s = user;
    refresh(s, true); /* rows made again outside the click */
}

static void forget_clicked(lv_event_t *e)
{
    wifi_ui_t *s = lv_event_get_user_data(e);
    int i = row_index(s, lv_event_get_current_target(e), s->forget);
    if (i >= 0)
        meshcore_wifi_forget(wifi(), s->ssid[i]);
    lv_async_call_cancel(forget_async, s);
    lv_async_call(forget_async, s);
}

static void add_row(wifi_ui_t *s, const meshcore_wifi_network_t *n, bool visible, bool connected)
{
    if (s->rows >= ROWS)
        return;
    unsigned int i = s->rows;
    lv_obj_t *r = box(s->list, visible);
    if (r == NULL)
        return;
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(r, s->compact ? 4 : 8, 0);
    lv_obj_set_style_pad_column(r, s->compact ? 6 : 12, 0);
    lv_obj_set_style_radius(r, 10, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, lv_color_hex(connected ? 0xC99AFF : 0x3A2A55), 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(connected ? 0x2C1B4C : 0x160F24), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    if (visible)
        bars(r, n->rssi, s->compact);
    lv_obj_t *name = text(r, n->ssid, s->compact ? meshcore_typography_mono() : meshcore_typography_controls(), 0xF0E8FF, false);
    char tag[96];
    if (visible)
        snprintf(tag, sizeof(tag), "%s%s%s • %d dBm", n->secure ? _("secured") : _("open"), n->known ? _(" • known") : "",
                 connected ? _(" • connected") : "", n->rssi);
    else
        snprintf(tag, sizeof(tag), "%s", _("saved • out of range"));
    lv_obj_t *t = name ? text(r, tag, small(s), 0x9D8CBD, false) : NULL;
    if (t == NULL)
        return;
    if (visible)
        lv_obj_add_event_cb(r, network_clicked, LV_EVENT_CLICKED, s);
    s->forget[i] = NULL;
    if (n->known)
        s->forget[i] = button(s, r, _("FORGET"), false, forget_clicked);
    snprintf(s->ssid[i], sizeof(s->ssid[i]), "%s", n->ssid);
    s->row[i] = r;
    ++s->rows;
    if (n->known)
        ++s->known_rows;
}

static void build_rows(wifi_ui_t *s)
{
    lv_obj_clean(s->list);
    s->rows = s->known_rows = 0;
    memset(s->row, 0, sizeof(s->row));
    memset(s->forget, 0, sizeof(s->forget));
    meshcore_wifi_t *w = wifi();
    const meshcore_wifi_status_t *st = w ? meshcore_wifi_status(w) : NULL;
    if (st == NULL || !st->enabled) {
        const char *why = meshcore_connectivity_absent_reason();
        text(s->list, st != NULL ? _("Turn on the Wi-Fi to see the networks.") : why != NULL ? why : _("Wi-Fi unavailable on this device."),
             small(s), 0x81758E, true);
        return;
    }
    for (size_t k = 0; k < st->network_count; ++k)
        add_row(s, &st->networks[k], true,
                st->link == MESHCORE_WIFI_LINK_CONNECTED && strcmp(st->ssid, st->networks[k].ssid) == 0);
    for (size_t k = 0; k < st->known_count; ++k) { /* remembered, not in view */
        bool seen = false;
        for (size_t j = 0; j < st->network_count; ++j)
            seen = seen || strcmp(st->networks[j].ssid, st->known[k]) == 0;
        if (!seen) {
            meshcore_wifi_network_t n;
            memset(&n, 0, sizeof(n));
            snprintf(n.ssid, sizeof(n.ssid), "%s", st->known[k]);
            n.known = true;
            add_row(s, &n, false, false);
        }
    }
    if (s->rows == 0)
        text(s->list, st->scanning ? _("Searching…") : _("No network: SEARCH."), small(s), 0x81758E, true);
}

/* Where passwords go, for the backend really in use (no simulator text on the Tab5). */
static const char *store_note(const meshcore_wifi_t *w)
{
    if (w == NULL)
        return "";
    if (w->backend.name != NULL && strcmp(w->backend.name, "simulator") == 0)
        return _("Simulator: made-up networks (demo password “core5-demo”); passwords in RAM only, forgotten when "
                 "the simulator closes.");
    if (w->store.persistent) {
        static char note[200];
        snprintf(note, sizeof(note), _("Passwords saved (%s), never in the logs."),
                 w->store.description != NULL ? _(w->store.description) : _("Tab5 memory"));
        return note;
    }
    return _("Passwords kept in RAM in this beta, never on the microSD or in the logs: to be entered again "
             "after a restart.");
}

static void refresh(wifi_ui_t *s, bool force)
{
    meshcore_wifi_t *w = wifi();
    const meshcore_wifi_status_t *st = w ? meshcore_wifi_status(w) : NULL;
    char line[160];
    meshcore_wifi_status_text(st, line, sizeof(line));
    if (st == NULL)
    {
        const char *why = meshcore_connectivity_absent_reason();
        snprintf(line, sizeof(line), "%s", meshcore_connectivity_can_retry() ? _("Wi-Fi unavailable • turn it on to try again")
                                           : why != NULL                     ? why
                                                                             : _("Wi-Fi unavailable"));
    }
    set_text(s->summary, line);
    set_text(s->status, line);
    s->updating = true;
    lv_obj_set_state(s->section_switch, LV_STATE_CHECKED, st != NULL && st->enabled);
    lv_obj_set_state(s->sheet_switch, LV_STATE_CHECKED, st != NULL && st->enabled);
    s->updating = false;
    bool usable = st != NULL || meshcore_connectivity_can_retry();
    lv_obj_set_state(s->section_switch, LV_STATE_DISABLED, !usable);
    lv_obj_set_state(s->sheet_switch, LV_STATE_DISABLED, !usable);
    lv_obj_set_state(s->scan, LV_STATE_DISABLED, st == NULL || !st->enabled || st->scanning);
    lv_obj_set_hidden(s->disconnect, st == NULL || st->link == MESHCORE_WIFI_LINK_OFF || st->link == MESHCORE_WIFI_LINK_IDLE);
    if (!lv_obj_is_hidden(s->scrim) && (force || st == NULL || st->generation != s->shown_generation)) {
        s->shown_generation = st ? st->generation : 0;
        build_rows(s);
    }
    set_text(s->store_note, store_note(w));
}

static void live_tick(lv_timer_t *timer) { refresh(lv_timer_get_user_data(timer), false); }

static void close_sheet(wifi_ui_t *s)
{
    if (s->editor != NULL && !lv_obj_is_hidden(s->editor))
        editor_close(s);
    if (s->live != NULL)
        lv_timer_delete(s->live);
    s->live = NULL;
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
}

static void close_clicked(lv_event_t *e) { close_sheet(lv_event_get_user_data(e)); }
static void close_sheet_overlay(void *user) { close_sheet(user); }
static const meshcore_overlay_ops_t sheet_ops = {close_sheet_overlay, NULL};
static void networks_clicked(lv_event_t *e) { meshcore_wifi_settings_open(((wifi_ui_t *)lv_event_get_user_data(e))->section); }

static void scrim_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        meshcore_overlay_request_close(lv_event_get_current_target(e));
}

/* ---- Construction ------------------------------------------------------------------------------ */

static bool build_editor(wifi_ui_t *s)
{
    bool c = s->compact;
    s->editor = box(s->workspace, true);
    s->editor_panel = s->editor ? box(s->editor, false) : NULL;
    s->editor_title = s->editor_panel ? text(s->editor_panel, "", meshcore_typography_controls(), 0xE2CCFF, false) : NULL;
    s->field = s->editor_title ? lv_textarea_create(s->editor_panel) : NULL;
    meshcore_ui_text_cursor(s->field);
    s->editor_status = s->field ? text(s->editor_panel, "", small(s), 0x8A82A0, true) : NULL;
    lv_obj_t *row = s->editor_status ? row_of(s->editor_panel, c) : NULL;
    s->editor_cancel = row ? button(s, row, _("CANCEL"), false, editor_cancel_clicked) : NULL;
    s->editor_connect = s->editor_cancel ? button(s, row, _("CONNECT"), true, editor_connect_clicked) : NULL;
    s->keyboard = s->editor_connect ? meshcore_keyboard_create(s->editor, c, editor_keyboard, s) : NULL;
    if (s->keyboard == NULL || lv_obj_add_event_cb(s->field, wipe_on_delete, LV_EVENT_DELETE, NULL) == NULL ||
        lv_obj_add_event_cb(s->editor, editor_backdrop_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_floating(s->editor, true);
    lv_obj_set_size(s->editor, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s->editor, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->editor, 200, 0);
    lv_obj_set_size(s->editor_panel, c ? lv_pct(96) : 720, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->editor_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->editor_panel, c ? 8 : 18, 0);
    lv_obj_set_style_pad_row(s->editor_panel, c ? 4 : 8, 0);
    lv_obj_set_style_radius(s->editor_panel, 16, 0);
    lv_obj_set_style_border_width(s->editor_panel, 1, 0);
    lv_obj_set_style_border_color(s->editor_panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->editor_panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->editor_panel, LV_OPA_COVER, 0);
    lv_label_set_long_mode(s->editor_title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(s->editor_title, lv_pct(100));
    lv_textarea_set_one_line(s->field, true);
    lv_textarea_set_password_show_time(s->field, 0);
    lv_textarea_set_max_length(s->field, MESHCORE_WIFI_PASSWORD_SIZE - 1U);
    lv_textarea_set_placeholder_text(s->field, _("password"));
    lv_obj_set_size(s->field, lv_pct(100), c ? 32 : 44);
    lv_obj_set_scroll_on_focus(s->field, false);
    lv_obj_set_style_text_font(s->field, c ? meshcore_typography_mono() : meshcore_typography_terminal(), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0x7F7598), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(s->field, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(s->field, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s->field, 1, 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0xB58CF0), 0);
    lv_obj_set_style_radius(s->field, 10, 0);
    lv_obj_set_style_pad_hor(s->field, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(s->field, c ? 5 : 10, 0);
    /* Sensitive: masked, eye inside on the right, no copy (meshcore_field.h). */
    if (!meshcore_field_setup(s->field, true))
        return false;
    s->editor_reveal = meshcore_field_eye(s->field);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_hidden(s->editor, true);
    return true;
}

static bool build_sheet(wifi_ui_t *s)
{
    bool c = s->compact;
    s->scrim = box(s->workspace, true);
    s->panel = s->scrim ? box(s->scrim, false) : NULL;
    lv_obj_t *head = s->panel ? row_of(s->panel, c) : NULL;
    lv_obj_t *title = head ? text(head, _("WI-FI"), meshcore_typography_controls(), 0xE2CCFF, false) : NULL;
    s->close = title ? button(s, head, c ? LV_SYMBOL_CLOSE : _("CLOSE"), false, close_clicked) : NULL;
    s->content = s->close ? box(s->panel, false) : NULL;
    if (s->content == NULL || lv_obj_add_event_cb(s->scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_floating(s->scrim, true);
    lv_obj_set_size(s->scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s->scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->scrim, 190, 0);
    lv_obj_set_size(s->panel, c ? lv_pct(96) : 760, lv_pct(c ? 92 : 90));
    lv_obj_center(s->panel);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 8 : 18, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 4 : 8, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_text_letter_space(title, 3, 0);
    lv_obj_set_width(s->content, lv_pct(100));
    lv_obj_set_flex_grow(s->content, 1);
    lv_obj_set_flex_flow(s->content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->content, c ? 4 : 8, 0);
    if (!meshcore_ui_scroller(s->content))
        return false;
    lv_obj_t *controls = row_of(s->content, c);
    s->sheet_switch = controls ? wifi_switch(s, controls, switch_changed) : NULL;
    s->scan = s->sheet_switch ? button(s, controls, _("SEARCH"), true, scan_clicked) : NULL;
    s->disconnect = s->scan ? button(s, controls, _("DISCONNECT"), false, disconnect_clicked) : NULL;
    s->status = s->disconnect ? text(s->content, "", small(s), 0xCBB8EA, true) : NULL;
    s->list = s->status ? box(s->content, false) : NULL;
    s->store_note = s->list ? text(s->content, "", small(s), 0x81758E, true) : NULL;
    if (s->store_note == NULL)
        return false;
    lv_obj_set_size(s->list, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->list, c ? 3 : 6, 0);
    lv_obj_set_hidden(s->scrim, true);
    return true;
}

static void workspace_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    wifi_ui_t *s = lv_event_get_user_data(e);
    lv_async_call_cancel(forget_async, s);
    if (s->live != NULL)
        lv_timer_delete(s->live);
    if (s->section != NULL)
        lv_obj_set_user_data(s->section, NULL);
    lv_free(s);
}

lv_obj_t *meshcore_wifi_settings_create(lv_obj_t *column, lv_obj_t *workspace)
{
    wifi_ui_t *s = column && workspace ? lv_zalloc(sizeof(*s)) : NULL;
    if (s == NULL)
        return NULL;
    if (lv_obj_add_event_cb(workspace, workspace_deleted, LV_EVENT_DELETE, s) == NULL) {
        lv_free(s);
        return NULL;
    }
    s->workspace = workspace;
    s->compact = meshcore_ui_compact(workspace);
    bool c = s->compact;
    s->section = meshcore_ui_panel(column);
    if (s->section == NULL)
        return NULL;
    lv_obj_set_user_data(s->section, s);
    lv_obj_set_size(s->section, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(s->section, c ? 4 : 10, 0);
    lv_obj_set_style_pad_row(s->section, c ? 1 : 4, 0);
    lv_obj_set_style_border_width(s->section, 1, 0);
    lv_obj_set_style_border_color(s->section, lv_color_hex(0x352344), 0);
    lv_obj_set_flex_flow(s->section, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *head = meshcore_ui_label(s->section, _("Wi-Fi"), meshcore_typography_brand(), 0xC4A1FF);
    lv_obj_t *row = head ? box(s->section, false) : NULL;
    s->section_switch = row ? wifi_switch(s, row, switch_changed) : NULL;
    s->summary = s->section_switch ? text(row, "", small(s), 0xCBB8EA, false) : NULL;
    s->networks_button = s->summary ? button(s, row, c ? LV_SYMBOL_WIFI : _("NETWORKS"), true, networks_clicked) : NULL;
    if (s->networks_button == NULL || !build_sheet(s) || !build_editor(s)) {
        LV_LOG_ERROR("Cannot assemble Options > Wi-Fi");
        if (s->scrim != NULL)
            lv_obj_delete(s->scrim);
        if (s->editor != NULL)
            lv_obj_delete(s->editor);
        s->scrim = s->editor = NULL;
        lv_obj_set_user_data(s->section, NULL);
        lv_obj_delete(s->section);
        s->section = NULL;
        return NULL;
    }
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, c ? 6 : 14, 0);
    lv_obj_set_width(s->summary, 0);
    lv_obj_set_flex_grow(s->summary, 1);
    lv_label_set_long_mode(s->summary, LV_LABEL_LONG_MODE_DOTS);
    refresh(s, false);
    return s->section;
}

void meshcore_wifi_settings_update(lv_obj_t *section)
{
    wifi_ui_t *s = state(section);
    if (s != NULL)
        refresh(s, false);
}

bool meshcore_wifi_settings_open(lv_obj_t *section)
{
    wifi_ui_t *s = state(section);
    if (s == NULL)
        return false;
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_move_foreground(s->scrim);
    meshcore_overlay_shown(s->scrim, &sheet_ops, s);
    if (wifi() != NULL)
        meshcore_wifi_scan(wifi()); /* fresh list on opening; ignored when off or already scanning */
    refresh(s, true);
    if (s->live == NULL)
        s->live = lv_timer_create(live_tick, 300, s);
    return true;
}

void meshcore_wifi_settings_dismiss(lv_obj_t *section)
{
    wifi_ui_t *s = state(section);
    if (s != NULL)
        close_sheet(s);
}

bool meshcore_wifi_settings_snapshot(lv_obj_t *section, meshcore_wifi_settings_snapshot_t *out)
{
    wifi_ui_t *s = state(section);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->open = !lv_obj_is_hidden(s->scrim);
    out->editor_open = !lv_obj_is_hidden(s->editor);
    snprintf(out->summary, sizeof(out->summary), "%s", lv_label_get_text(s->summary));
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(s->status));
    snprintf(out->editor_title, sizeof(out->editor_title), "%s", lv_label_get_text(s->editor_title));
    snprintf(out->editor_status, sizeof(out->editor_status), "%s", lv_label_get_text(s->editor_status));
    snprintf(out->store_note, sizeof(out->store_note), "%s", lv_label_get_text(s->store_note));
    out->rows = s->rows;
    out->known_rows = s->known_rows;
    out->networks_button = s->networks_button;
    out->section_switch = s->section_switch;
    out->sheet_switch = s->sheet_switch;
    out->close = s->close;
    out->scan = s->scan;
    out->disconnect = s->disconnect;
    for (unsigned int i = 0; i < s->rows && i < ROWS; ++i) {
        out->row[i] = s->row[i];
        out->forget[i] = s->forget[i];
        snprintf(out->row_ssid[i], sizeof(out->row_ssid[i]), "%s", s->ssid[i]);
        lv_obj_t *tag = lv_obj_get_child(s->row[i], (int32_t)lv_obj_get_child_count(s->row[i]) - (s->forget[i] ? 2 : 1));
        if (tag != NULL && lv_obj_check_type(tag, &lv_label_class))
            snprintf(out->row_text[i], sizeof(out->row_text[i]), "%s", lv_label_get_text(tag));
    }
    out->field = s->field;
    out->editor_reveal = s->editor_reveal;
    out->editor_connect = s->editor_connect;
    out->editor_cancel = s->editor_cancel;
    out->keyboard = s->keyboard;
    out->editor = s->editor_panel;
    out->sheet = s->panel;
    return true;
}
