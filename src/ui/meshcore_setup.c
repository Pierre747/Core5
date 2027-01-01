#include "meshcore_setup.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_lang.h"
#include "app/meshcore_radio_link.h"
#include "app/meshcore_radio_presets.h"
#include "app/meshcore_trace.h"
#include "app/meshcore_wifi.h"
#include "meshcore_connectivity.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_ble_panel.h"
#include "meshcore_keyboard.h"
#include "meshcore_mesh_settings.h"
#include "meshcore_pinpad.h"
#include "meshcore_radio_sheet.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define TICK_MS 300U
#define RESTART_AFTER_MS 1500U
#define LANGS (MESHCORE_LANG_MAX + 1U) /* English, then the packs */
#define PRESETS 40U
#define WIFI_ROWS 16U

enum { PIN_OFF, PIN_NEW, PIN_CONFIRM, PIN_SAVED };

typedef struct {
    lv_obj_t *sheet, *title, *counter, *note, *body, *pages[MESHCORE_SETUP_STEPS], *back, *skip, *skip_all, *next;
    lv_timer_t *timer;
    meshcore_model_t *model;
    bool compact;
    meshcore_setup_step_t step;
    lv_obj_t *kb_target; /* the field the keyboard writes in, NULL when hidden */
    /* language and clock */
    lv_obj_t *lang_pick[LANGS], *clock[2];
    char lang_code[LANGS][MESHCORE_I18N_CODE_SIZE], lang_name[LANGS][MESHCORE_I18N_NAME_SIZE];
    unsigned int lang_count, lang_chosen;
    /* radio link (0.9.35) */
    lv_obj_t *link[MESHCORE_RADIO_LINK_MODES], *ble;
    char link_text[400];
    /* Wi-Fi (0.9.41) */
    lv_obj_t *wifi_state, *wifi_scan, *wifi_list, *wifi_row[WIFI_ROWS], *wifi_pass_row, *wifi_field, *wifi_connect;
    char wifi_ssid[WIFI_ROWS][MESHCORE_WIFI_SSID_SIZE];
    unsigned int wifi_rows;
    char wifi_asking[MESHCORE_WIFI_SSID_SIZE]; /* the secured network whose password is typed */
    uint32_t wifi_gen;
    bool wifi_seen;
    /* time zone (0.9.41) */
    lv_obj_t *zone_auto, *zone[MESHCORE_SETUP_ZONES];
    size_t zone_count;
    /* name and radio settings */
    lv_obj_t *field, *keyboard;
    bool name_filled;
    lv_obj_t *list, *preset[PRESETS];
    size_t preset_count;
    int preset_chosen; /* -1 none */
    bool preset_read;
    /* PIN */
    lv_obj_t *pin_set, *pad;
    int pin_step;
    char pin_first[MESHCORE_PIN_MAX + 1];
    /* Ready */
    lv_obj_t *line[MESHCORE_SETUP_SUMMARY], *line_label[MESHCORE_SETUP_SUMMARY];
    meshcore_setup_step_t line_step[MESHCORE_SETUP_SUMMARY];
    /* end */
    bool restarting;
    uint32_t finish_at;
    unsigned int counter_at, counter_of;
    char note_text[400]; /* 0.9.35: the radio line is longer */
} setup_t;

static setup_t *current;

bool meshcore_setup_needed(void) { return !meshcore_device_prefs()->setup_done; }

lv_obj_t *meshcore_setup_current(void) { return current != NULL ? current->sheet : NULL; }

static meshcore_wifi_t *wifi(void) { return meshcore_connectivity_wifi(); }

static bool wifi_online(void)
{
    meshcore_wifi_t *w = wifi();
    return w != NULL && meshcore_wifi_status(w)->link == MESHCORE_WIFI_LINK_CONNECTED;
}

static bool radio_ready(const setup_t *s)
{
    return s->model != NULL && meshcore_model_radio(s->model) != NULL && meshcore_model_self_name(s->model)[0] != '\0';
}

/* The time zone screen only without Wi-Fi: with it, the zone follows the
 * approximate position (meshcore_tzauto). */
static bool step_shown(meshcore_setup_step_t step) { return step != MESHCORE_SETUP_ZONE || !wifi_online(); }

static bool other_language(const setup_t *s) { return strcmp(s->lang_code[s->lang_chosen], meshcore_i18n_code()) != 0; }

static void set_note(setup_t *s, const char *text)
{
    snprintf(s->note_text, sizeof(s->note_text), "%s", text);
    meshcore_form_set(s->note, s->note_text);
}

/* The keyboard writes in target (NULL: hidden). */
static void show_keyboard(setup_t *s, lv_obj_t *target)
{
    if (s->keyboard == NULL)
        return;
    s->kb_target = target;
    meshcore_keyboard_show(s->keyboard, target != NULL);
    lv_keyboard_set_textarea(s->keyboard, target);
    meshcore_keyboard_set_target(s->keyboard, target);
    if (target != NULL) {
        meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_TEXT);
        lv_obj_move_foreground(s->keyboard);
    }
}

static void wifi_refresh(setup_t *s)
{
    meshcore_wifi_t *w = wifi();
    bool asking = w != NULL && s->wifi_asking[0] != '\0';
    /* While a password is typed, the list steps aside: the field stays
     * above the keyboard (320 x 480 too). */
    lv_obj_set_hidden(s->wifi_scan, w == NULL);
    lv_obj_set_hidden(s->wifi_list, w == NULL || asking);
    lv_obj_set_hidden(s->wifi_pass_row, !asking);
    if (w == NULL) {
        meshcore_form_set(s->wifi_state, "");
        lv_obj_set_hidden(s->wifi_state, true);
        set_note(s, _("Wi-Fi is not available right now. You can join a network later in Options > Wi-Fi."));
        return;
    }
    const meshcore_wifi_status_t *st = meshcore_wifi_status(w);
    s->wifi_gen = st->generation;
    char line[160];
    meshcore_wifi_status_text(st, line, sizeof(line));
    lv_obj_set_hidden(s->wifi_state, false);
    meshcore_form_set(s->wifi_state, line);
    lv_obj_set_state(s->wifi_scan, LV_STATE_DISABLED, !asking && (st->scanning || !st->enabled));
    meshcore_form_set_button(s->wifi_scan, asking         ? _("OTHER NETWORKS")
                                           : st->scanning ? _("SEARCHING…")
                                                          : _("SEARCH AGAIN"));
    s->wifi_rows = 0;
    for (size_t k = 0; k < st->network_count && s->wifi_rows < WIFI_ROWS; ++k) {
        const meshcore_wifi_network_t *n = &st->networks[k];
        if (n->ssid[0] == '\0')
            continue;
        bool joined = st->link == MESHCORE_WIFI_LINK_CONNECTED && strcmp(st->ssid, n->ssid) == 0;
        unsigned int bars = meshcore_wifi_bars(n->rssi);
        char text[96];
        snprintf(text, sizeof(text), "%s  •  %u/4  •  %s%s%s", n->ssid, bars, n->secure ? _("secured") : _("open"),
                 n->known ? _(" • known") : "", joined ? _(" • connected") : "");
        unsigned int i = s->wifi_rows++;
        snprintf(s->wifi_ssid[i], sizeof(s->wifi_ssid[i]), "%s", n->ssid);
        meshcore_form_set_button(s->wifi_row[i], text);
        lv_obj_set_state(s->wifi_row[i], LV_STATE_CHECKED, joined);
        lv_obj_set_hidden(s->wifi_row[i], false);
    }
    for (unsigned int i = s->wifi_rows; i < WIFI_ROWS; ++i)
        lv_obj_set_hidden(s->wifi_row[i], true);
    if (st->link == MESHCORE_WIFI_LINK_CONNECTED)
        set_note(s, _("Connected: the time, the updates and the map come from the Internet. NEXT to go on."));
    else if (s->wifi_asking[0] != '\0')
        set_note(s, _("Type the password of the network, then CONNECT. It stays on this Tab5 only."));
    else if (st->scanning && s->wifi_rows == 0)
        set_note(s, _("Looking for Wi-Fi networks…"));
    else if (s->wifi_rows == 0)
        set_note(s, _("No network found. SEARCH AGAIN, or SKIP: Wi-Fi can wait (Options > Wi-Fi)."));
    else
        set_note(s, _("Optional: the time, the updates and the map tiles. Touch your network."));
}

static const char *zone_text(void)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    if (p->timezone_auto)
        return _("automatic (follows the position)");
    const meshcore_timezone_t *z = meshcore_prefs_timezone(p->timezone);
    return z != NULL ? _(z->label) : "UTC";
}

static void summary_refresh(setup_t *s)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    char text[MESHCORE_SETUP_SUMMARY][160];
    snprintf(text[0], sizeof(text[0]), _("Language: %s • clock %s"), s->lang_name[s->lang_chosen],
             p->clock_24h ? _("24 h") : _("12 h"));
    char chip[64];
    bool ready = false;
    meshcore_radio_sheet_chip_text(meshcore_radio_link_status(), chip, sizeof(chip), &ready);
    ready = ready || radio_ready(s);
    snprintf(text[1], sizeof(text[1]), _("Radio: %s%s"), chip, ready ? _(" • answers") : _(" • not answering yet"));
    meshcore_wifi_t *w = wifi();
    const meshcore_wifi_status_t *st = w != NULL ? meshcore_wifi_status(w) : NULL;
    if (st != NULL && st->link == MESHCORE_WIFI_LINK_CONNECTED)
        snprintf(text[2], sizeof(text[2]), _("Wi-Fi: connected to %s"), st->ssid);
    else
        snprintf(text[2], sizeof(text[2]), "%s", _("Wi-Fi: not connected (Options > Wi-Fi)"));
    snprintf(text[3], sizeof(text[3]), _("Time zone: %s"), zone_text());
    if (radio_ready(s)) {
        const char *name = s->field != NULL && lv_textarea_get_text(s->field)[0] != '\0' ? lv_textarea_get_text(s->field)
                                                                                         : meshcore_model_self_name(s->model);
        int chosen = s->preset_chosen >= 0 ? s->preset_chosen : meshcore_radio_preset_find(meshcore_model_radio(s->model));
        snprintf(text[4], sizeof(text[4]), _("Node: %s • %s"), name,
                 chosen >= 0 ? meshcore_radio_preset((size_t)chosen)->name : _("custom radio settings"));
    } else {
        snprintf(text[4], sizeof(text[4]), "%s", _("Node: waiting for the radio (Options > Profile and adverts)"));
    }
    snprintf(text[5], sizeof(text[5]), "%s",
             meshcore_device_pin_set() ? _("PIN code: set, asked at startup") : _("PIN code: none"));
    static const meshcore_setup_step_t steps[MESHCORE_SETUP_SUMMARY] = {
        MESHCORE_SETUP_LANGUAGE, MESHCORE_SETUP_LINK, MESHCORE_SETUP_WIFI,
        MESHCORE_SETUP_ZONE,     MESHCORE_SETUP_NAME, MESHCORE_SETUP_PIN};
    for (unsigned int i = 0; i < MESHCORE_SETUP_SUMMARY; ++i) {
        s->line_step[i] = steps[i];
        if (steps[i] == MESHCORE_SETUP_ZONE && !step_shown(MESHCORE_SETUP_ZONE))
            s->line_step[i] = MESHCORE_SETUP_WIFI; /* the zone comes with the Wi-Fi */
        char shown[176];
        /* The arrow where the font has it (not the small one of 320 x 480). */
        snprintf(shown, sizeof(shown), s->compact ? "%.159s" : "%.159s  " LV_SYMBOL_RIGHT, text[i]);
        if (strcmp(lv_label_get_text(s->line_label[i]), shown) != 0)
            lv_label_set_text(s->line_label[i], shown);
    }
}

/* What a step shows, with the radio or without. */
static void refresh(setup_t *s)
{
    unsigned int at = 0, of = 0;
    for (unsigned int i = 0; i < MESHCORE_SETUP_READY; ++i)
        if (step_shown((meshcore_setup_step_t)i)) {
            ++of;
            if (i <= (unsigned int)s->step)
                at = of;
        }
    s->counter_at = s->step == MESHCORE_SETUP_READY ? 0 : at;
    s->counter_of = of;
    char counter[48];
    if (s->step == MESHCORE_SETUP_READY)
        snprintf(counter, sizeof(counter), "%s", _("Summary"));
    else
        snprintf(counter, sizeof(counter), _("Step %u of %u"), at, of);
    meshcore_form_set(s->counter, counter);
    for (unsigned int i = 0; i < MESHCORE_SETUP_STEPS; ++i)
        lv_obj_set_hidden(s->pages[i], i != (unsigned int)s->step);
    bool last = s->step == MESHCORE_SETUP_READY;
    lv_obj_set_hidden(s->back, s->step == MESHCORE_SETUP_LANGUAGE);
    lv_obj_set_hidden(s->skip, last);
    lv_obj_set_hidden(s->skip_all, last);
    meshcore_form_set_button(s->next, last ? _("START") : _("NEXT"));
    bool ready = radio_ready(s);
    switch (s->step) {
    case MESHCORE_SETUP_LANGUAGE:
        meshcore_form_set(s->title, _("Language and clock"));
        meshcore_form_choose(s->lang_pick, s->lang_count, s->lang_chosen);
        meshcore_form_choose(s->clock, 2, meshcore_device_prefs()->clock_24h ? 0 : 1);
        set_note(s, s->lang_count > 1 ? _("The language applies when CORE5 restarts, at the end.")
                                       : _("Other languages: Options > Keyboard and language, once on Wi-Fi."));
        break;
    case MESHCORE_SETUP_LINK: {
        meshcore_form_set(s->title, _("Your MeshCore radio"));
        unsigned int mode = meshcore_device_prefs()->radio_link;
        for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
            lv_obj_set_state(s->link[i], LV_STATE_CHECKED, i == mode);
        lv_obj_set_hidden(s->ble, mode != MESHCORE_RADIO_LINK_BLUETOOTH);
        char text[400];
        meshcore_mesh_settings_link_text(text, sizeof(text));
        snprintf(s->link_text, sizeof(s->link_text), "%s", text);
        set_note(s, text);
        break;
    }
    case MESHCORE_SETUP_WIFI:
        meshcore_form_set(s->title, _("Wi-Fi"));
        wifi_refresh(s);
        break;
    case MESHCORE_SETUP_ZONE: {
        meshcore_form_set(s->title, _("Time zone"));
        const meshcore_prefs_t *p = meshcore_device_prefs();
        lv_obj_set_state(s->zone_auto, LV_STATE_CHECKED, p->timezone_auto);
        for (size_t i = 0; i < s->zone_count; ++i)
            lv_obj_set_state(s->zone[i], LV_STATE_CHECKED, !p->timezone_auto && i == p->timezone);
        set_note(s, _("Without Wi-Fi, the time comes from the mesh or the GPS: the zone gives the local time. "
                      "AUTOMATIC follows the position of the Tab5."));
        break;
    }
    case MESHCORE_SETUP_NAME:
        meshcore_form_set(s->title, _("Your node"));
        if (ready && !s->name_filled) {
            lv_textarea_set_text(s->field, meshcore_model_self_name(s->model));
            s->name_filled = true;
        }
        if (ready && !s->preset_read) {
            s->preset_chosen = meshcore_radio_preset_find(meshcore_model_radio(s->model));
            s->preset_read = true;
        }
        lv_obj_set_state(s->field, LV_STATE_DISABLED, !ready);
        for (size_t i = 0; i < s->preset_count; ++i) {
            lv_obj_set_state(s->preset[i], LV_STATE_CHECKED, (int)i == s->preset_chosen);
            lv_obj_set_state(s->preset[i], LV_STATE_DISABLED, !ready);
        }
        set_note(s, ready ? _("The name is seen by the other nodes (31 bytes at most). Every node of your mesh uses the "
                              "same radio settings: in France, EU/UK (Narrow).")
                          : _("Waiting for the radio module… You can also do it later in Options > Profile and adverts "
                              "and Options > LoRa radio."));
        break;
    case MESHCORE_SETUP_PIN:
        meshcore_form_set(s->title, _("PIN code (optional)"));
        lv_obj_set_hidden(s->pad, s->pin_step != PIN_NEW && s->pin_step != PIN_CONFIRM);
        lv_obj_set_hidden(s->pin_set, s->pin_step != PIN_OFF);
        if (s->pin_step == PIN_SAVED)
            set_note(s, _("Code saved: asked at startup and to unlock."));
        else if (s->pin_step == PIN_OFF)
            set_note(s, _("4 to 6 digits, asked at startup and to unlock. You can also set it later in Options > Screen and lock."));
        break;
    case MESHCORE_SETUP_READY:
        meshcore_form_set(s->title, _("Ready"));
        summary_refresh(s);
        if (other_language(s)) {
            char text[160];
            snprintf(text, sizeof(text), _("START restarts CORE5 in %s. Touch a line to change it."),
                     s->lang_name[s->lang_chosen]);
            set_note(s, text);
        } else {
            set_note(s, _("Touch a line to change it. Everything stays in Options."));
        }
        break;
    default:
        break;
    }
}

static void sheet_deleted(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    if (s->timer != NULL)
        lv_timer_delete(s->timer);
    memset(s->pin_first, 0, sizeof(s->pin_first));
    if (current == s)
        current = NULL;
    lv_free(s);
}

static void finish(setup_t *s)
{
    meshcore_prefs_t p = *meshcore_device_prefs();
    const char *code = s->lang_code[s->lang_chosen];
    bool other = other_language(s);
    snprintf(p.language, sizeof(p.language), "%s", code);
    p.setup_done = true;
    meshcore_device_set_prefs(&p);
    meshcore_notice("ui", "set-up assistant done (language %s)", code);
    show_keyboard(s, NULL);
    if (s->wifi_field != NULL)
        lv_textarea_set_text(s->wifi_field, ""); /* no password left in memory */
    if (other && meshcore_device_can_restart()) {
        s->restarting = true;
        s->finish_at = lv_tick_get();
        lv_obj_set_hidden(s->back, true);
        lv_obj_set_hidden(s->skip, true);
        lv_obj_set_hidden(s->skip_all, true);
        lv_obj_set_hidden(s->next, true);
        char text[96];
        snprintf(text, sizeof(text), _("CORE5 restarts in %s…"), s->lang_name[s->lang_chosen]);
        set_note(s, text);
        return;
    }
    lv_obj_delete_async(s->sheet); /* called from one of its buttons */
}

/* The step's choice, sent when leaving it by NEXT; false: stay (a bad name). */
static bool leave(setup_t *s)
{
    if (s->step != MESHCORE_SETUP_NAME || !radio_ready(s))
        return true;
    const char *typed = lv_textarea_get_text(s->field);
    char name[MESHCORE_MODEL_NAME_SIZE];
    while (*typed == ' ')
        ++typed;
    size_t n = strlen(typed);
    while (n > 0 && typed[n - 1] == ' ')
        --n;
    if (n == 0 || n >= sizeof(name)) {
        set_note(s, _("Give the node a name (31 bytes at most)."));
        return false;
    }
    memcpy(name, typed, n);
    name[n] = '\0';
    if (strcmp(name, meshcore_model_self_name(s->model)) != 0) {
        if (!meshcore_model_name_valid(name)) {
            set_note(s, _("Invalid name: characters not supported."));
            return false;
        }
        if (!meshcore_model_request_name(s->model, name))
            meshcore_notice("ui", "set-up: name not sent (a change already runs)");
    }
    if (s->preset_chosen >= 0) {
        const meshcore_radio_config_t *now = meshcore_model_radio(s->model);
        if (meshcore_radio_preset_find(now) != s->preset_chosen) {
            meshcore_radio_config_t want = *now;
            meshcore_radio_preset_apply(meshcore_radio_preset((size_t)s->preset_chosen), &want);
            if (!meshcore_model_request_radio(s->model, &want))
                meshcore_notice("ui", "set-up: radio settings not sent");
        }
    }
    return true;
}

static void entered(setup_t *s)
{
    if (s->step != MESHCORE_SETUP_WIFI)
        return;
    meshcore_wifi_t *w = wifi();
    if (w == NULL)
        return;
    if (!meshcore_wifi_status(w)->enabled)
        meshcore_wifi_enable(w, true);
    meshcore_wifi_scan(w); /* a fresh list; ignored while one runs */
}

static void go_to(setup_t *s, meshcore_setup_step_t step)
{
    show_keyboard(s, NULL);
    s->step = step;
    entered(s);
    refresh(s);
}

static void go(setup_t *s, int dir)
{
    int step = (int)s->step;
    do
        step += dir;
    while (step > 0 && step < (int)MESHCORE_SETUP_READY && !step_shown((meshcore_setup_step_t)step));
    if (step < 0)
        step = 0;
    if (step >= (int)MESHCORE_SETUP_STEPS) {
        finish(s);
        return;
    }
    go_to(s, (meshcore_setup_step_t)step);
}

static void nav_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    if (s->restarting)
        return;
    if (t == s->back) {
        go(s, -1);
    } else if (t == s->skip_all) { /* the whole assistant, nothing more sent */
        meshcore_notice("ui", "set-up: skipped from step %u", (unsigned)s->step + 1U);
        finish(s);
    } else if (t == s->skip) { /* this screen, nothing sent */
        go(s, 1);
    } else if (leave(s)) {
        go(s, 1);
    }
}

static void lang_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < s->lang_count; ++i)
        if (t == s->lang_pick[i])
            s->lang_chosen = i;
    refresh(s);
}

/* 0.9.41: kept at once, as in Options > Date and time. */
static void clock_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    bool h24 = lv_event_get_current_target(e) == s->clock[0];
    meshcore_prefs_t p = *meshcore_device_prefs();
    if (p.clock_24h != h24) {
        p.clock_24h = h24;
        meshcore_device_set_prefs(&p);
    }
    refresh(s);
}

/* 0.9.35: the port of the radio, kept in prefs.txt at once (the firmware
 * follows it), as in Options > LoRa radio. */
static void link_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i) {
        if (t != s->link[i])
            continue;
        meshcore_prefs_t p = *meshcore_device_prefs();
        if (p.radio_link != i) {
            p.radio_link = i;
            meshcore_device_set_prefs(&p);
            meshcore_notice("ui", "set-up: radio link %s", meshcore_radio_link_mode_name((meshcore_radio_link_mode_t)i));
            if (i == MESHCORE_RADIO_LINK_BLUETOOTH)
                meshcore_ble_panel_activate(s->ble); /* 0.9.37: the search starts with the mode */
        }
    }
    refresh(s);
}

static void wifi_scan_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    meshcore_wifi_t *w = wifi();
    if (s->wifi_asking[0] != '\0') { /* OTHER NETWORKS: back to the list */
        s->wifi_asking[0] = '\0';
        lv_textarea_set_text(s->wifi_field, "");
        show_keyboard(s, NULL);
    } else if (w != NULL) {
        meshcore_wifi_scan(w);
    }
    refresh(s);
}

static void wifi_row_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_wifi_t *w = wifi();
    if (w == NULL)
        return;
    const meshcore_wifi_status_t *st = meshcore_wifi_status(w);
    for (unsigned int i = 0; i < s->wifi_rows; ++i) {
        if (t != s->wifi_row[i])
            continue;
        for (size_t k = 0; k < st->network_count; ++k) {
            const meshcore_wifi_network_t *n = &st->networks[k];
            if (strcmp(n->ssid, s->wifi_ssid[i]) != 0)
                continue;
            if (st->link == MESHCORE_WIFI_LINK_CONNECTED && strcmp(st->ssid, n->ssid) == 0)
                return; /* already there */
            if (n->secure && !n->known) {
                snprintf(s->wifi_asking, sizeof(s->wifi_asking), "%s", n->ssid);
                lv_textarea_set_text(s->wifi_field, "");
                char hint[96];
                snprintf(hint, sizeof(hint), _("password of %s"), n->ssid);
                lv_textarea_set_placeholder_text(s->wifi_field, hint);
                refresh(s);
                show_keyboard(s, s->wifi_field);
            } else {
                s->wifi_asking[0] = '\0';
                meshcore_wifi_connect(w, n->ssid, NULL);
                refresh(s);
            }
            return;
        }
    }
}

static void wifi_join(setup_t *s)
{
    meshcore_wifi_t *w = wifi();
    if (w == NULL || s->wifi_asking[0] == '\0')
        return;
    const char *password = lv_textarea_get_text(s->wifi_field);
    size_t n = strlen(password);
    if (n > 0 && (n < 8 || n >= MESHCORE_WIFI_PASSWORD_SIZE)) {
        set_note(s, _("A Wi-Fi password has 8 to 63 characters."));
        return;
    }
    show_keyboard(s, NULL);
    if (!meshcore_wifi_connect(w, s->wifi_asking, password))
        meshcore_notice("ui", "set-up: Wi-Fi join refused");
    lv_textarea_set_text(s->wifi_field, "");
    s->wifi_asking[0] = '\0';
    refresh(s);
}

static void wifi_connect_clicked(lv_event_t *e) { wifi_join(lv_event_get_user_data(e)); }

static void wifi_field_event(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
        show_keyboard(s, s->wifi_field);
}

static void zone_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_prefs_t p = *meshcore_device_prefs();
    if (t == s->zone_auto) {
        p.timezone_auto = true;
    } else {
        for (size_t i = 0; i < s->zone_count; ++i)
            if (t == s->zone[i]) {
                p.timezone_auto = false;
                p.timezone = (unsigned int)i;
            }
    }
    meshcore_device_set_prefs(&p);
    refresh(s);
}

static void preset_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (size_t i = 0; i < s->preset_count; ++i)
        if (t == s->preset[i])
            s->preset_chosen = (int)i;
    refresh(s);
}

static void field_event(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && !lv_obj_has_state(s->field, LV_STATE_DISABLED)) {
        show_keyboard(s, s->field);
    } else if (code == LV_EVENT_INSERT) { /* the radio keeps 31 bytes of name */
        const char *added = lv_event_get_param(e);
        if (added != NULL && strlen(lv_textarea_get_text(s->field)) + strlen(added) > MESHCORE_MODEL_NAME_SIZE - 1U)
            lv_textarea_set_insert_replace(s->field, "");
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    (void)keyboard;
    setup_t *s = user_data;
    lv_obj_t *target = s->kb_target;
    show_keyboard(s, NULL);
    if (action != MESHCORE_KEYBOARD_ENTER)
        return;
    if (target == s->wifi_field)
        wifi_join(s);
    else if (leave(s))
        go(s, 1);
}

static void line_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < MESHCORE_SETUP_SUMMARY; ++i)
        if (t == s->line[i] && !s->restarting) {
            go_to(s, s->line_step[i]);
            return;
        }
}

static void pin_set_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    s->pin_step = PIN_NEW;
    meshcore_pinpad_set_title(s->pad, _("NEW CODE"));
    meshcore_pinpad_set_message(s->pad, "", false);
    meshcore_pinpad_clear(s->pad);
    set_note(s, "");
    refresh(s);
}

static void pin_entered(lv_obj_t *pad, const char *pin, void *user_data)
{
    setup_t *s = user_data;
    if (s->pin_step == PIN_NEW) {
        snprintf(s->pin_first, sizeof(s->pin_first), "%s", pin);
        s->pin_step = PIN_CONFIRM;
        meshcore_pinpad_set_title(pad, _("CONFIRM THE CODE"));
        meshcore_pinpad_set_message(pad, "", false);
        return;
    }
    if (s->pin_step != PIN_CONFIRM)
        return;
    bool same = strcmp(pin, s->pin_first) == 0;
    memset(s->pin_first, 0, sizeof(s->pin_first));
    if (!same) {
        s->pin_step = PIN_NEW;
        meshcore_pinpad_set_title(pad, _("NEW CODE"));
        meshcore_pinpad_set_message(pad, _("The two codes differ: try again"), true);
        return;
    }
    if (meshcore_device_pin_change(pin)) {
        s->pin_step = PIN_SAVED;
    } else {
        s->pin_step = PIN_OFF;
        set_note(s, _("The code could not be saved to the microSD."));
    }
    refresh(s);
}

static void tick(lv_timer_t *timer)
{
    setup_t *s = lv_timer_get_user_data(timer);
    if (s->restarting) {
        if (lv_tick_elaps(s->finish_at) >= RESTART_AFTER_MS) {
            s->restarting = false; /* once */
            meshcore_device_restart("set-up assistant, new language");
        }
        return;
    }
    switch (s->step) {
    case MESHCORE_SETUP_NAME: {
        bool was = lv_obj_has_state(s->field, LV_STATE_DISABLED);
        if (was == radio_ready(s)) /* the radio came (or went) meanwhile */
            refresh(s);
        break;
    }
    case MESHCORE_SETUP_LINK: { /* what answers, live */
        char text[400];
        meshcore_mesh_settings_link_text(text, sizeof(text));
        if (strcmp(text, s->link_text) != 0)
            refresh(s);
        break;
    }
    case MESHCORE_SETUP_WIFI: {
        meshcore_wifi_t *w = wifi();
        bool seen = w != NULL;
        if (seen != s->wifi_seen || (w != NULL && meshcore_wifi_status(w)->generation != s->wifi_gen)) {
            s->wifi_seen = seen;
            refresh(s);
        }
        break;
    }
    case MESHCORE_SETUP_READY:
        summary_refresh(s); /* the radio or the Wi-Fi may answer meanwhile */
        break;
    default:
        break;
    }
}

static lv_obj_t *page(setup_t *s, meshcore_setup_step_t step)
{
    lv_obj_t *p = s->pages[step] = lv_obj_create(s->body);
    if (p == NULL)
        return NULL;
    meshcore_ui_surface(p);
    lv_obj_set_size(p, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(p, s->compact ? 6 : 12, 0);
    lv_obj_set_clickable(p, false);
    return p;
}

/* A scrolling box of chips (Wi-Fi networks, zones, presets). */
static lv_obj_t *chip_box(setup_t *s, lv_obj_t *parent, int32_t height, bool column)
{
    lv_obj_t *box = lv_obj_create(parent);
    if (box == NULL)
        return NULL;
    meshcore_ui_surface(box);
    lv_obj_set_size(box, lv_pct(100), height);
    lv_obj_set_flex_flow(box, column ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(box, s->compact ? 4 : 8, 0);
    lv_obj_set_style_pad_column(box, s->compact ? 4 : 8, 0);
    lv_obj_set_scrollable(box, true);
    return meshcore_ui_scroller(box) ? box : NULL;
}

static lv_obj_t *text_field(setup_t *s, lv_obj_t *parent, lv_event_cb_t cb)
{
    lv_obj_t *f = lv_textarea_create(parent);
    if (f == NULL || lv_obj_add_event_cb(f, cb, LV_EVENT_ALL, s) == NULL)
        return NULL;
    bool c = s->compact;
    lv_textarea_set_one_line(f, true);
    lv_obj_set_size(f, lv_pct(100), c ? 34 : 46);
    lv_obj_set_style_text_font(f, meshcore_typography_navigation(c ? 320 : 1280), 0);
    lv_obj_set_style_text_color(f, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_bg_color(f, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(f, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(f, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(f, 1, 0);
    lv_obj_set_style_radius(f, 10, 0);
    lv_obj_set_style_pad_hor(f, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(f, c ? 5 : 10, 0);
    lv_obj_set_scroll_on_focus(f, false);
    meshcore_ui_text_cursor(f);
    return f;
}

static bool build_language(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_LANGUAGE);
    lv_obj_t *row = p != NULL ? meshcore_form_row(p, s->compact) : NULL;
    if (row == NULL)
        return false;
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    snprintf(s->lang_code[0], sizeof(s->lang_code[0]), "en");
    snprintf(s->lang_name[0], sizeof(s->lang_name[0]), "English");
    s->lang_count = 1;
    meshcore_lang_entry_t found[MESHCORE_LANG_MAX];
    size_t n = meshcore_lang_list(meshcore_device_storage(), found, MESHCORE_LANG_MAX);
    for (size_t i = 0; i < n && s->lang_count < LANGS; ++i) {
        /* 0.9.26: the built-in packs too, from the very first start. */
        if (!(found[i].on_card || found[i].built_in) || strcmp(found[i].code, "en") == 0)
            continue;
        snprintf(s->lang_code[s->lang_count], sizeof(s->lang_code[0]), "%.8s", found[i].code);
        snprintf(s->lang_name[s->lang_count], sizeof(s->lang_name[0]), "%.31s", found[i].name);
        ++s->lang_count;
    }
    for (unsigned int i = 0; i < s->lang_count; ++i) {
        if ((s->lang_pick[i] = meshcore_form_button(row, s->lang_name[i], false, s->compact, lang_clicked, s)) == NULL)
            return false;
        if (strcmp(s->lang_code[i], meshcore_device_prefs()->language) == 0)
            s->lang_chosen = i;
    }
    /* 0.9.41: the clock, next to the language. */
    lv_obj_t *what = meshcore_form_text(p, _("Clock"), false, 0xCBB8EA, false, s->compact);
    lv_obj_t *clock = what != NULL ? meshcore_form_row(p, s->compact) : NULL;
    return clock != NULL &&
           (s->clock[0] = meshcore_form_button(clock, _("24 H (14:30)"), false, s->compact, clock_clicked, s)) != NULL &&
           (s->clock[1] = meshcore_form_button(clock, _("12 H (2:30 PM)"), false, s->compact, clock_clicked, s)) != NULL;
}

static bool build_link(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_LINK);
    lv_obj_t *what = p != NULL ? meshcore_form_text(p, _("CORE5 talks to a MeshCore radio: a companion (RAK, Heltec, "
                                                         "LilyGO, Seeed…) on the USB-A port or over Bluetooth, or a "
                                                         "Unit C6L on the Grove port. AUTOMATIC finds it by USB or "
                                                         "Grove; Bluetooth is paired here."),
                                                    false, 0xCBB8EA, true, s->compact)
                               : NULL;
    lv_obj_t *row = what != NULL ? meshcore_form_row(p, s->compact) : NULL;
    if (row == NULL)
        return false;
    lv_obj_set_width(what, lv_pct(100));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    /* Shown in the order most users need them. */
    static const struct {
        meshcore_radio_link_mode_t mode;
        const char *label;
    } order[MESHCORE_RADIO_LINK_MODES] = {{MESHCORE_RADIO_LINK_AUTO, N_("AUTOMATIC")},
                                          {MESHCORE_RADIO_LINK_USB, N_("USB COMPANION")},
                                          {MESHCORE_RADIO_LINK_BLUETOOTH, N_("BLUETOOTH COMPANION")},
                                          {MESHCORE_RADIO_LINK_GROVE, N_("UNIT C6L (GROVE)")}};
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
        if ((s->link[order[i].mode] = meshcore_form_button(row, _(order[i].label), false, s->compact, link_clicked, s)) ==
            NULL)
            return false;
    return (s->ble = meshcore_ble_panel_create(p, s->compact)) != NULL;
}

static bool build_wifi(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_WIFI);
    bool c = s->compact;
    if (p == NULL || (s->wifi_state = meshcore_form_text(p, "", false, 0xCBB8EA, true, c)) == NULL ||
        (s->wifi_scan = meshcore_form_button(p, _("SEARCH AGAIN"), false, c, wifi_scan_clicked, s)) == NULL ||
        (s->wifi_list = chip_box(s, p, c ? 150 : 250, true)) == NULL)
        return false;
    lv_obj_set_width(s->wifi_state, lv_pct(100));
    for (unsigned int i = 0; i < WIFI_ROWS; ++i) {
        if ((s->wifi_row[i] = meshcore_form_button(s->wifi_list, "", false, c, wifi_row_clicked, s)) == NULL)
            return false;
        lv_obj_set_width(s->wifi_row[i], lv_pct(100));
        lv_obj_set_hidden(s->wifi_row[i], true);
    }
    /* The password of a secured network not remembered. */
    s->wifi_pass_row = meshcore_form_row(p, c);
    if (s->wifi_pass_row == NULL || (s->wifi_field = text_field(s, s->wifi_pass_row, wifi_field_event)) == NULL ||
        (s->wifi_connect = meshcore_form_button(s->wifi_pass_row, _("CONNECT"), true, c, wifi_connect_clicked, s)) == NULL)
        return false;
    lv_obj_set_width(s->wifi_pass_row, lv_pct(100));
    lv_obj_set_flex_grow(s->wifi_field, 1);
    lv_obj_set_width(s->wifi_field, 0);
    lv_textarea_set_password_mode(s->wifi_field, true);
    lv_textarea_set_password_show_time(s->wifi_field, 0);
    lv_textarea_set_max_length(s->wifi_field, MESHCORE_WIFI_PASSWORD_SIZE - 1U);
    lv_obj_set_hidden(s->wifi_pass_row, true);
    return true;
}

static bool build_zone(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_ZONE);
    lv_obj_t *box = p != NULL ? chip_box(s, p, s->compact ? 200 : 320, false) : NULL;
    if (box == NULL ||
        (s->zone_auto = meshcore_form_button(box, _("AUTOMATIC (POSITION)"), false, s->compact, zone_clicked, s)) == NULL)
        return false;
    s->zone_count = meshcore_prefs_timezone_count();
    if (s->zone_count > MESHCORE_SETUP_ZONES)
        s->zone_count = MESHCORE_SETUP_ZONES;
    for (size_t i = 0; i < s->zone_count; ++i)
        if ((s->zone[i] = meshcore_form_button(box, _(meshcore_prefs_timezone(i)->label), false, s->compact, zone_clicked,
                                               s)) == NULL)
            return false;
    return true;
}

static bool build_name(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_NAME);
    if (p == NULL || (s->field = text_field(s, p, field_event)) == NULL)
        return false;
    lv_textarea_set_placeholder_text(s->field, "T5 Marmande");
    lv_obj_t *what = meshcore_form_text(p, _("Radio settings of your region"), false, 0xCBB8EA, false, s->compact);
    if (what == NULL || (s->list = chip_box(s, p, s->compact ? 120 : 220, false)) == NULL)
        return false;
    s->preset_chosen = -1;
    s->preset_count = meshcore_radio_preset_count();
    if (s->preset_count > PRESETS)
        s->preset_count = PRESETS;
    for (size_t i = 0; i < s->preset_count; ++i)
        if ((s->preset[i] = meshcore_form_button(s->list, meshcore_radio_preset(i)->name, false, s->compact, preset_clicked, s)) == NULL)
            return false;
    return true;
}

static bool build_pin(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_PIN);
    if (p == NULL)
        return false;
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return (s->pin_set = meshcore_form_button(p, _("SET A PIN CODE"), false, s->compact, pin_set_clicked, s)) != NULL &&
           (s->pad = meshcore_pinpad_create(p, s->compact, pin_entered, s)) != NULL;
}

/* Ready: one touchable line per screen. */
static bool build_ready(setup_t *s)
{
    lv_obj_t *p = page(s, MESHCORE_SETUP_READY);
    if (p == NULL)
        return false;
    bool c = s->compact;
    for (unsigned int i = 0; i < MESHCORE_SETUP_SUMMARY; ++i) {
        lv_obj_t *b = lv_obj_create(p);
        lv_obj_t *l = b != NULL ? lv_label_create(b) : NULL;
        if (l == NULL || lv_obj_add_event_cb(b, line_clicked, LV_EVENT_CLICKED, s) == NULL)
            return false;
        meshcore_ui_surface(b);
        lv_obj_set_clickable(b, true);
        lv_obj_set_size(b, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_hor(b, c ? 8 : 16, 0);
        lv_obj_set_style_pad_ver(b, c ? 5 : 10, 0);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(0x3A2A55), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x160F24), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
        lv_label_set_text(l, "");
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(l, lv_pct(100));
        lv_obj_set_style_text_font(l, c ? meshcore_typography_mono() : meshcore_typography_controls(), 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0xECE4FB), 0);
        s->line[i] = b;
        s->line_label[i] = l;
    }
    return true;
}

lv_obj_t *meshcore_setup_open(meshcore_model_t *model, bool compact)
{
    lv_obj_t *top = lv_layer_top();
    if (current != NULL || top == NULL)
        return NULL;
    setup_t *s = lv_zalloc(sizeof(*s));
    if (s == NULL)
        return NULL;
    s->sheet = lv_obj_create(top);
    if (s->sheet == NULL || lv_obj_add_event_cb(s->sheet, sheet_deleted, LV_EVENT_DELETE, s) == NULL) {
        if (s->sheet != NULL)
            lv_obj_delete(s->sheet);
        lv_free(s);
        return NULL;
    }
    current = s;
    s->model = model;
    s->compact = compact;
    bool c = compact;
    lv_obj_t *sheet = s->sheet;
    meshcore_ui_surface(sheet);
    lv_obj_set_size(sheet, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(sheet, lv_color_hex(0x07040D), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_clickable(sheet, true);
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(sheet, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(sheet, c ? 10 : 120, 0);
    lv_obj_set_style_pad_ver(sheet, c ? 10 : 28, 0);
    lv_obj_set_style_pad_row(sheet, c ? 6 : 12, 0);
    lv_obj_t *welcome = meshcore_form_text(sheet, _("WELCOME TO CORE5"), false, 0xC99AFF, false, c);
    s->counter = meshcore_form_text(sheet, "", false, 0x81758E, false, c);
    s->title = meshcore_form_text(sheet, "", false, 0xF0E8FF, true, c);
    s->body = lv_obj_create(sheet);
    if (welcome == NULL || s->counter == NULL || s->title == NULL || s->body == NULL) {
        lv_obj_delete(sheet);
        return NULL;
    }
    lv_obj_set_style_text_font(welcome, meshcore_typography_section(), 0);
    lv_obj_set_style_text_letter_space(welcome, 2, 0);
    meshcore_ui_surface(s->body);
    lv_obj_set_width(s->body, lv_pct(100));
    lv_obj_set_flex_grow(s->body, 1);
    lv_obj_set_flex_flow(s->body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_clickable(s->body, false);
    /* 0.9.36: a step taller than the screen (the Bluetooth PIN keypad at
     * 320 x 480) scrolls, with the CORE5 rail. */
    lv_obj_set_scrollable(s->body, true);
    if (!meshcore_ui_scroller(s->body)) {
        lv_obj_delete(sheet);
        return NULL;
    }
    lv_obj_t *nav = NULL, *spacer = NULL;
    if (!build_language(s) || !build_link(s) || !build_wifi(s) || !build_zone(s) || !build_name(s) || !build_pin(s) ||
        !build_ready(s) || (s->note = meshcore_form_text(sheet, "", false, 0x9C90B4, true, c)) == NULL ||
        (nav = meshcore_form_row(sheet, c)) == NULL ||
        (s->skip_all = meshcore_form_button(nav, _("SKIP ALL"), false, c, nav_clicked, s)) == NULL ||
        (spacer = lv_obj_create(nav)) == NULL ||
        (s->back = meshcore_form_button(nav, _("BACK"), false, c, nav_clicked, s)) == NULL ||
        (s->skip = meshcore_form_button(nav, _("SKIP"), false, c, nav_clicked, s)) == NULL ||
        (s->next = meshcore_form_button(nav, _("NEXT"), true, c, nav_clicked, s)) == NULL ||
        (s->keyboard = meshcore_keyboard_create(sheet, c, keyboard_action, s)) == NULL ||
        (s->timer = lv_timer_create(tick, TICK_MS, s)) == NULL) {
        lv_obj_delete(sheet); /* frees s */
        return NULL;
    }
    meshcore_ui_surface(spacer);
    lv_obj_set_size(spacer, 1, 1);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_set_clickable(spacer, false);
    lv_obj_set_width(s->note, lv_pct(100));
    lv_obj_set_width(nav, lv_pct(100));
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(nav, c ? 4 : 10, 0);
    meshcore_keyboard_show(s->keyboard, false);
    s->wifi_seen = wifi() != NULL;
    s->step = MESHCORE_SETUP_LANGUAGE;
    refresh(s);
    meshcore_notice("ui", "set-up assistant shown");
    return sheet;
}

bool meshcore_setup_snapshot(meshcore_setup_snapshot_t *out)
{
    if (out == NULL || current == NULL)
        return false;
    setup_t *s = current;
    memset(out, 0, sizeof(*out));
    out->step = s->step;
    out->back = s->back;
    out->next = s->next;
    out->skip = s->skip;
    out->skip_all = s->skip_all;
    for (unsigned int i = 0; i < s->lang_count && i < sizeof(out->languages) / sizeof(out->languages[0]); ++i)
        out->languages[i] = s->lang_pick[i];
    out->clock[0] = s->clock[0];
    out->clock[1] = s->clock[1];
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES && i < 4; ++i)
        out->links[i] = s->link[i];
    out->ble = s->ble;
    out->wifi_available = wifi() != NULL;
    out->wifi_online = wifi_online();
    out->wifi_scan = s->wifi_scan;
    for (unsigned int i = 0; i < s->wifi_rows && i < 16; ++i) {
        out->wifi_rows[i] = s->wifi_row[i];
        snprintf(out->wifi_row_text[i], sizeof(out->wifi_row_text[i]), "%s",
                 lv_label_get_text(lv_obj_get_child(s->wifi_row[i], 0)));
    }
    out->wifi_password = lv_obj_is_hidden(s->wifi_pass_row) ? NULL : s->wifi_field;
    out->wifi_connect = lv_obj_is_hidden(s->wifi_pass_row) ? NULL : s->wifi_connect;
    out->zone_auto = s->zone_auto;
    for (size_t i = 0; i < s->zone_count; ++i)
        out->zones[i] = s->zone[i];
    out->name_field = s->field;
    out->keyboard = s->keyboard;
    out->presets = s->list;
    out->pin_set = s->pin_set;
    out->pin_pad = s->pad;
    for (unsigned int i = 0; i < MESHCORE_SETUP_SUMMARY; ++i) {
        out->summary[i] = s->line[i];
        snprintf(out->summary_text[i], sizeof(out->summary_text[i]), "%s", lv_label_get_text(s->line_label[i]));
        out->summary_step[i] = s->line_step[i];
    }
    out->counter_at = s->counter_at;
    out->counter_of = s->counter_of;
    out->radio_ready = radio_ready(s);
    out->restarting = s->restarting;
    snprintf(out->note, sizeof(out->note), "%s", s->note_text);
    return true;
}

lv_obj_t *meshcore_setup_preset(size_t index)
{
    return current != NULL && index < current->preset_count ? current->preset[index] : NULL;
}
