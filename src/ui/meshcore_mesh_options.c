#include "meshcore_mesh_options.h"
#include "app/meshcore_i18n.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "app/meshcore_prefs.h"
#include <stdio.h>
#include <string.h>

#define NOTE 0x81758EU
#define STATE 0xCBB8EAU
#define WARN 0xFF8A8AU

void meshcore_mesh_options_advert_text(unsigned int minutes, char *out, size_t size)
{
    if (minutes == 0)
        snprintf(out, size, "%s", _("disabled"));
    else
        snprintf(out, size, _("every %u h"), minutes / 60U);
}

static const char *const position_notes[] = {
    N_("None: your adverts carry no position, the radio forgets the one it had."),
    N_("Approximate: rounded to 0.01° (about 1 km) on the Tab5, before it goes to the radio. It comes "
       "from the GPS or the fixed position (Position and map)."),
    N_("Exact: the one of the GPS or of the fixed position. Sent to the radio again after moving 50 m, "
       "at most every 10 minutes (the radio writes it to its flash memory)."),
};

static void set_prefs(const meshcore_prefs_t *p) { meshcore_device_set_prefs(p); }

static void advert_clicked(lv_event_t *e)
{
    meshcore_mesh_options_t *o = lv_event_get_user_data(e);
    meshcore_prefs_t p = *meshcore_device_prefs();
    p.advert_every_min = meshcore_prefs_advert_step(p.advert_every_min, lv_event_get_current_target(e) == o->advert_more ? 1 : -1);
    set_prefs(&p);
    meshcore_mesh_options_update(o);
}

static void position_clicked(lv_event_t *e)
{
    meshcore_mesh_options_t *o = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_prefs_t p = *meshcore_device_prefs();
    for (unsigned int i = 0; i < 3; ++i)
        if (o->position[i] == t)
            p.advert_position = (meshcore_advert_position_t)i;
    set_prefs(&p); /* sent within a second (meshcore_mesh_auto, from the navigation) */
    meshcore_mesh_options_update(o);
}

static void path_clicked(lv_event_t *e)
{
    meshcore_mesh_options_t *o = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (uint8_t i = 0; i < MESHCORE_PATH_HASH_MODES; ++i)
        if (o->path[i] == t)
            (void)meshcore_model_request_path_hash_mode(o->model, i);
    meshcore_mesh_options_update(o);
}

static void alert_changed(lv_event_t *e)
{
    meshcore_mesh_options_t *o = lv_event_get_user_data(e);
    meshcore_prefs_t p = *meshcore_device_prefs();
    p.new_contact_alert = lv_obj_has_state(o->alert, LV_STATE_CHECKED);
    set_prefs(&p);
}

static lv_obj_t *note(lv_obj_t *parent, const char *text, bool compact)
{
    return meshcore_form_text(parent, text, true, NOTE, true, compact);
}

bool meshcore_mesh_options_build(meshcore_mesh_options_t *o, lv_obj_t *profile, lv_obj_t *radio,
                                 lv_obj_t *notifications, bool c)
{
    if (o == NULL || profile == NULL || radio == NULL || notifications == NULL)
        return false;
    memset(o, 0, sizeof(*o));
    o->compact = c;
    /* Profil et annonces */
    lv_obj_t *sec = meshcore_form_section(profile, _("Adverts"), c);
    if (sec == NULL ||
        !meshcore_form_stepper(sec, _("Automatic advert"), c, advert_clicked, o, &o->advert_less, &o->advert_value,
                               &o->advert_more) ||
        note(sec, _("Sent to the whole mesh (flood), the first one two minutes after the radio starts. An advert "
                    "sent by hand pushes back the next one."),
             c) == NULL ||
        meshcore_form_text(sec, _("Position in adverts"), true, 0xCDBFE4, false, c) == NULL)
        return false;
    lv_obj_t *row = meshcore_form_row(sec, c);
    if (row == NULL || (o->position[0] = meshcore_form_button(row, _("HIDDEN"), false, c, position_clicked, o)) == NULL ||
        (o->position[1] = meshcore_form_button(row, c ? _("~1 KM") : _("APPROXIMATE"), false, c, position_clicked, o)) ==
            NULL ||
        (o->position[2] = meshcore_form_button(row, _("EXACT"), false, c, position_clicked, o)) == NULL ||
        (o->position_note = note(sec, "", c)) == NULL ||
        (o->position_state = meshcore_form_text(sec, "", true, STATE, true, c)) == NULL)
        return false;
    /* Radio LoRa */
    sec = meshcore_form_section(radio, _("Path identifiers"), c);
    row = sec ? meshcore_form_row(sec, c) : NULL;
    static const char *const sizes[] = {N_("1 BYTE"), N_("2 BYTES"), N_("3 BYTES")};
    for (unsigned int i = 0; row != NULL && i < MESHCORE_PATH_HASH_MODES; ++i)
        if ((o->path[i] = meshcore_form_button(row, sizes[i], false, c, path_clicked, o)) == NULL)
            return false;
    if (row == NULL ||
        (o->path_note = note(sec, _("Size of the identifier of each node in the path of your packets (CMD_SET_PATH_HASH_MODE). "
                                    "Longer: less confusion between repeaters; repeaters before version 1.14 only relay 1-byte "
                                    "identifiers."),
                             c)) == NULL ||
        (o->path_state = meshcore_form_text(sec, "", true, STATE, true, c)) == NULL)
        return false;
    sec = o->survey = meshcore_form_section(radio, _("Radio survey"), c);
    if (sec == NULL || (o->noise = meshcore_form_text(sec, "", false, 0xF0E8FF, true, c)) == NULL ||
        (o->signal = meshcore_form_text(sec, "", true, STATE, true, c)) == NULL ||
        (o->air = meshcore_form_text(sec, "", true, STATE, true, c)) == NULL ||
        (o->survey_state = note(sec, "", c)) == NULL)
        return false;
    /* Notifications */
    sec = meshcore_form_section(notifications, _("New contacts"), c);
    if (sec == NULL || (o->alert = meshcore_form_switch(sec, _("New contact alert"), c, alert_changed, o)) == NULL ||
        note(sec, _("A banner when the radio hears a node for the first time (repeater, companion, room, sensor). "
                    "Touching it opens the node. Nothing in Do not disturb."),
             c) == NULL)
        return false;
    meshcore_mesh_options_update(o);
    return true;
}

void meshcore_mesh_options_bind_model(meshcore_mesh_options_t *o, meshcore_model_t *model)
{
    if (o == NULL)
        return;
    o->model = model;
    o->survey_asked = false;
    meshcore_mesh_options_update(o);
}

static bool busy(meshcore_action_state_t st) { return st == MESHCORE_ACTION_QUEUED || st == MESHCORE_ACTION_RUNNING; }

/* "44,50° N, 0,17° E" (French decimal comma). */
static void degrees(int32_t e6, bool lat, char *out, size_t size)
{
    char hemi = lat ? (e6 < 0 ? 'S' : 'N') : (e6 < 0 ? 'O' : 'E');
    uint32_t a = (uint32_t)(e6 < 0 ? -(int64_t)e6 : e6);
    snprintf(out, size, "%lu%c%04lu° %c", (unsigned long)(a / 1000000U), meshcore_i18n_decimal(), (unsigned long)(a % 1000000U / 100U), hemi);
}

static void update_position(meshcore_mesh_options_t *o, bool online)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    unsigned int chosen = (unsigned int)p->advert_position < 3 ? (unsigned int)p->advert_position : 0;
    meshcore_form_choose(o->position, 3, chosen);
    meshcore_form_set(o->position_note, position_notes[chosen]);
    const meshcore_advert_location_t *l = o->model ? meshcore_model_advert_location(o->model) : NULL;
    meshcore_action_state_t st = o->model ? meshcore_model_advert_location_state(o->model) : MESHCORE_ACTION_IDLE;
    char text[160], a[24], b[24];
    if (!online || l == NULL)
        snprintf(text, sizeof(text), "%s", _("No radio: the setting will be sent when it connects."));
    else if (busy(st))
        snprintf(text, sizeof(text), "%s", _("Sending to the radio…"));
    else if (st == MESHCORE_ACTION_FAILED)
        snprintf(text, sizeof(text), "%s", _("The radio refused the position: new try in a moment."));
    else if (!l->share && chosen != 0)
        snprintf(text, sizeof(text), "%s", _("No known position (neither GPS nor fixed): nothing is sent."));
    else if (!l->share)
        snprintf(text, sizeof(text), "%s", _("The radio advertises no position."));
    else {
        degrees(l->latitude_e6, true, a, sizeof(a));
        degrees(l->longitude_e6, false, b, sizeof(b));
        snprintf(text, sizeof(text), _("In your adverts: %s, %s."), a, b);
    }
    meshcore_form_set(o->position_state, text);
}

static void update_path(meshcore_mesh_options_t *o, bool online)
{
    uint8_t mode = 0;
    bool known = o->model != NULL && meshcore_model_path_hash_mode(o->model, &mode);
    meshcore_action_state_t st = o->model ? meshcore_model_path_hash_state(o->model) : MESHCORE_ACTION_IDLE;
    for (unsigned int i = 0; i < MESHCORE_PATH_HASH_MODES; ++i) {
        lv_obj_set_state(o->path[i], LV_STATE_CHECKED, known && i == mode);
        lv_obj_set_state(o->path[i], LV_STATE_DISABLED, !online || !known || busy(st));
    }
    const char *text = !online ? _("No radio.")
                       : busy(st) ? _("Sending to the radio…")
                       : st == MESHCORE_ACTION_FAILED ? _("Refused by the radio (firmware before 1.14?).")
                       : !known ? _("The radio does not give this setting (firmware before 1.14).")
                                : "";
    meshcore_form_set(o->path_state, text);
    lv_obj_set_hidden(o->path_state, text[0] == '\0');
}

/* "10 min 10 s", "2 h 05 min". */
static void duration(uint32_t s, char *out, size_t size)
{
    if (s < 60)
        snprintf(out, size, "%lu s", (unsigned long)s);
    else if (s < 3600)
        snprintf(out, size, "%lu min %02lu s", (unsigned long)(s / 60U), (unsigned long)(s % 60U));
    else
        snprintf(out, size, "%lu h %02lu min", (unsigned long)(s / 3600U), (unsigned long)(s / 60U % 60U));
}

static void update_survey(meshcore_mesh_options_t *o, bool online)
{
    const meshcore_radio_stats_t *st = o->model ? meshcore_model_radio_stats(o->model) : NULL;
    meshcore_action_state_t state = o->model ? meshcore_model_radio_stats_state(o->model) : MESHCORE_ACTION_IDLE;
    char text[128], a[24], b[24];
    if (st == NULL) {
        meshcore_form_set(o->noise, online ? _("Noise floor: reading…") : _("Noise floor: no radio."));
        meshcore_form_set(o->signal, "");
        meshcore_form_set(o->air, "");
    } else {
        snprintf(text, sizeof(text), _("Noise floor: %d dBm"), (int)st->noise_floor_dbm);
        meshcore_form_set(o->noise, text);
        int q = st->last_snr_quarter_db, whole = q / 4, quarter = (q < 0 ? -q : q) % 4;
        snprintf(text, sizeof(text), _("Last packet received: RSSI %d dBm, SNR %s%d%c%02d dB"), (int)st->last_rssi_dbm,
                 q < 0 && whole == 0 ? "-" : "", whole, meshcore_i18n_decimal(), quarter * 25);
        meshcore_form_set(o->signal, text);
        duration(st->tx_air_s, a, sizeof(a));
        duration(st->rx_air_s, b, sizeof(b));
        snprintf(text, sizeof(text), _("Airtime since the radio started: transmit %s, receive %s"), a, b);
        meshcore_form_set(o->air, text);
    }
    meshcore_form_set(o->survey_state,
                      state == MESHCORE_ACTION_FAILED
                          ? _("The radio does not give its survey (firmware before protocol 8).")
                          : _("Read every 5 seconds while this page is open (CMD_GET_STATS). A noise floor above −100 dBm "
                              "hurts reception."));
}

void meshcore_mesh_options_update(meshcore_mesh_options_t *o)
{
    if (o == NULL || o->alert == NULL)
        return;
    bool online = o->model != NULL && meshcore_model_link(o->model) == MESHCORE_LINK_CONNECTED;
    const meshcore_prefs_t *p = meshcore_device_prefs();
    char text[48];
    meshcore_mesh_options_advert_text(p->advert_every_min, text, sizeof(text));
    meshcore_form_set(o->advert_value, text);
    lv_obj_set_state(o->advert_less, LV_STATE_DISABLED, p->advert_every_min == 0);
    lv_obj_set_state(o->advert_more, LV_STATE_DISABLED, p->advert_every_min >= 1440);
    update_position(o, online);
    update_path(o, online);
    update_survey(o, online);
    lv_obj_set_state(o->alert, LV_STATE_CHECKED, p->new_contact_alert);
}

void meshcore_mesh_options_tick(meshcore_mesh_options_t *o, uint32_t now_ms)
{
    if (o == NULL || o->model == NULL || o->survey == NULL || !lv_obj_is_visible(o->survey) ||
        meshcore_model_link(o->model) != MESHCORE_LINK_CONNECTED)
        return;
    /* Refused (older firmware, link lost): tried again after a minute. */
    uint32_t wait = meshcore_model_radio_stats_state(o->model) == MESHCORE_ACTION_FAILED ? 60000U
                                                                                      : MESHCORE_MESH_OPTIONS_SURVEY_MS;
    if (o->survey_asked && now_ms - o->survey_asked_ms < wait)
        return;
    if (meshcore_model_request_radio_stats(o->model)) {
        o->survey_asked = true;
        o->survey_asked_ms = now_ms;
    }
}
