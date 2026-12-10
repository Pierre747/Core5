#include "meshcore_mesh_settings.h"
#include "meshcore_field.h"
#include "meshcore_form.h"
#include "meshcore_keyboard.h"
#include "meshcore_overlay.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONFIRM_MS 4000U
#define DAY_MS 86400000U

static const uint32_t bandwidths[5] = {31250, 62500, 125000, 250000, 500000};
static const char *const bandwidth_names[5] = {"31,25", "62,5", "125", "250", "500"};
static const uint32_t ages[3] = {7U * DAY_MS, 30U * DAY_MS, 90U * DAY_MS};
static const uint8_t type_bits[4] = {MESHCORE_AUTOADD_CHAT, MESHCORE_AUTOADD_REPEATER, MESHCORE_AUTOADD_ROOM,
                                     MESHCORE_AUTOADD_SENSOR};

typedef struct {
    lv_obj_t *holder, *workspace;
    meshcore_model_t *model;
    bool compact;
    /* radio */
    lv_obj_t *radio, *radio_status, *edit;
    lv_obj_t *scrim, *panel, *field, *preset, *bandwidth[5], *sf, *sf_less, *sf_more, *cr, *cr_less, *cr_more, *power,
        *power_less, *power_more, *editor_status, *apply, *cancel, *keyboard;
    meshcore_radio_config_t edit_cfg;
    uint32_t confirm_at;
    bool waiting, failed;
    /* contacts */
    lv_obj_t *mode[3], *types_row, *types[4], *hops, *hops_less, *hops_more, *overwrite, *age[3], *purge_count, *purge,
        *purge_status;
    unsigned int age_choice;
    uint32_t purge_at;
    bool purging;
} mesh_t;

static mesh_t *state(lv_obj_t *holder) { return holder ? lv_obj_get_user_data(holder) : NULL; }

static void mhz(uint32_t hz, char *out, size_t size)
{
    snprintf(out, size, "%lu,%03lu", (unsigned long)(hz / 1000000U), (unsigned long)((hz % 1000000U + 500U) / 1000U));
}

static void bandwidth_text(uint32_t hz, char *out, size_t size)
{
    for (size_t i = 0; i < 5; ++i)
        if (bandwidths[i] == hz) {
            snprintf(out, size, "%s", bandwidth_names[i]);
            return;
        }
    snprintf(out, size, "%lu.%lu", (unsigned long)(hz / 1000U), (unsigned long)(hz % 1000U / 100U));
}

static void radio_line(const meshcore_radio_config_t *r, char *out, size_t size)
{
    char f[24], bw[16];
    mhz(r->frequency_hz, f, sizeof(f));
    bandwidth_text(r->bandwidth_hz, bw, sizeof(bw));
    if (r->has_tx_power)
        snprintf(out, size, "%s MHz • %s kHz • SF%u • CR 4/%u • %d dBm", f, bw, r->spreading_factor, r->coding_rate,
                 r->tx_power_dbm);
    else
        snprintf(out, size, "%s MHz • %s kHz • SF%u • CR 4/%u", f, bw, r->spreading_factor, r->coding_rate);
}

/* ---- Radio editor --------------------------------------------------------------------- */

static void editor_status(mesh_t *s, const char *text, bool failed)
{
    s->failed = failed;
    meshcore_form_set(s->editor_status, text);
    lv_obj_set_style_text_color(s->editor_status, lv_color_hex(failed ? 0xFF8FB5 : 0x8A82A0), 0);
}

#define RADIO_HELP                                                                                                   \
    "Tous les nœuds d’un réseau doivent avoir la même fréquence, la même bande, le même SF et le même CR, sinon "      \
    "ils ne s’entendent plus. Respecte la réglementation de ta région (863–870 MHz en Europe)."

static void refresh_editor(mesh_t *s)
{
    char t[32];
    for (unsigned int i = 0; i < 5; ++i)
        lv_obj_set_state(s->bandwidth[i], LV_STATE_CHECKED, s->edit_cfg.bandwidth_hz == bandwidths[i]);
    snprintf(t, sizeof(t), "SF%u", s->edit_cfg.spreading_factor);
    meshcore_form_set(s->sf, t);
    snprintf(t, sizeof(t), "4/%u", s->edit_cfg.coding_rate);
    meshcore_form_set(s->cr, t);
    snprintf(t, sizeof(t), "%d dBm", s->edit_cfg.has_tx_power ? s->edit_cfg.tx_power_dbm : 22);
    meshcore_form_set(s->power, t);
    lv_obj_set_state(s->sf_less, LV_STATE_DISABLED, s->edit_cfg.spreading_factor <= 5);
    lv_obj_set_state(s->sf_more, LV_STATE_DISABLED, s->edit_cfg.spreading_factor >= 12);
    lv_obj_set_state(s->cr_less, LV_STATE_DISABLED, s->edit_cfg.coding_rate <= 5);
    lv_obj_set_state(s->cr_more, LV_STATE_DISABLED, s->edit_cfg.coding_rate >= 8);
    lv_obj_set_state(s->power_less, LV_STATE_DISABLED, s->edit_cfg.tx_power_dbm <= -9);
    lv_obj_set_state(s->power_more, LV_STATE_DISABLED, s->edit_cfg.tx_power_dbm >= 22);
    bool confirming = meshcore_form_armed(s->confirm_at, CONFIRM_MS);
    if (!confirming)
        s->confirm_at = 0;
    meshcore_form_set_button(s->apply, s->waiting ? "ENVOI…" : confirming ? "CONFIRMER" : "APPLIQUER");
    lv_obj_set_style_border_color(s->apply, lv_color_hex(confirming ? 0xFF8FB5 : 0xC99AFF), 0);
    lv_obj_set_state(s->apply, LV_STATE_DISABLED, s->waiting);
}

static void place(mesh_t *s)
{
    lv_obj_t *body = meshcore_workspace_body(s->workspace);
    lv_obj_update_layout(s->scrim);
    lv_area_t b, w;
    lv_obj_get_coords(body, &b);
    lv_obj_get_coords(s->scrim, &w);
    bool typing = !lv_obj_is_hidden(s->keyboard);
    if (typing) {
        if (!meshcore_keyboard_docked(s->keyboard)) { /* docked: across the screen's bottom already */
            lv_obj_set_width(s->keyboard, lv_area_get_width(&b));
            lv_obj_set_align(s->keyboard, LV_ALIGN_TOP_LEFT);
            lv_obj_set_pos(s->keyboard, b.x1 - w.x1, b.y2 - w.y1 + 1 - lv_obj_get_height(s->keyboard));
        }
    }
    lv_obj_align(s->panel, typing ? LV_ALIGN_TOP_MID : LV_ALIGN_CENTER, 0, typing ? (s->compact ? 2 : 8) : 0);
}

static void show_keyboard(mesh_t *s, bool shown)
{
    meshcore_keyboard_show(s->keyboard, shown);
    lv_keyboard_set_textarea(s->keyboard, shown ? s->field : NULL);
    meshcore_keyboard_set_target(s->keyboard, shown ? s->field : NULL);
    if (shown) {
        meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_TEXT);
        lv_obj_move_foreground(s->keyboard);
    }
    place(s);
}

static void close_editor(mesh_t *s)
{
    if (s->scrim == NULL || lv_obj_is_hidden(s->scrim))
        return;
    show_keyboard(s, false);
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
}

static void close_overlay(void *user) { close_editor(user); }
static bool editor_unsaved(void *user)
{
    mesh_t *s = user;
    const meshcore_radio_config_t *r = s->model ? meshcore_model_radio(s->model) : NULL;
    char f[24];
    if (r == NULL || s->waiting)
        return false;
    mhz(r->frequency_hz, f, sizeof(f));
    return strcmp(lv_textarea_get_text(s->field), f) != 0 || s->edit_cfg.bandwidth_hz != r->bandwidth_hz ||
           s->edit_cfg.spreading_factor != r->spreading_factor || s->edit_cfg.coding_rate != r->coding_rate ||
           s->edit_cfg.tx_power_dbm != (r->has_tx_power ? r->tx_power_dbm : 22);
}
static const meshcore_overlay_ops_t editor_ops = {close_overlay, editor_unsaved};

static void open_editor(mesh_t *s)
{
    const meshcore_radio_config_t *r = s->model ? meshcore_model_radio(s->model) : NULL;
    if (r == NULL)
        return;
    s->edit_cfg = *r;
    if (!s->edit_cfg.has_tx_power) {
        s->edit_cfg.has_tx_power = true;
        s->edit_cfg.tx_power_dbm = 22;
    }
    char f[24];
    mhz(r->frequency_hz, f, sizeof(f));
    lv_textarea_set_text(s->field, f);
    s->confirm_at = 0;
    s->waiting = false;
    editor_status(s, RADIO_HELP, false);
    refresh_editor(s);
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_move_foreground(s->scrim);
    meshcore_overlay_shown(s->scrim, &editor_ops, s);
    show_keyboard(s, false);
}

/* "869.618", "869,618" (MHz) -> Hz; false when it is not a number. */
static bool parse_mhz(const char *text, uint32_t *hz)
{
    char buf[24];
    size_t n = 0;
    for (; *text != '\0' && n + 1 < sizeof(buf); ++text) {
        if (*text == ' ')
            continue;
        if (*text == ',')
            buf[n++] = '.';
        else if ((*text >= '0' && *text <= '9') || *text == '.')
            buf[n++] = *text;
        else
            return false;
    }
    buf[n] = '\0';
    if (n == 0 || *text != '\0')
        return false;
    char *end = NULL;
    double v = strtod(buf, &end);
    if (end != buf + n || !(v > 0) || v > 2000)
        return false;
    *hz = (uint32_t)lround(v * 1000.0) * 1000U;
    return true;
}

static void apply_radio(mesh_t *s)
{
    if (s->waiting || s->model == NULL)
        return;
    meshcore_radio_config_t r = s->edit_cfg;
    if (!parse_mhz(lv_textarea_get_text(s->field), &r.frequency_hz)) {
        editor_status(s, "Fréquence illisible : en MHz, par exemple 869,618.", true);
        return;
    }
    if (!meshcore_model_radio_valid(&r)) {
        editor_status(s, "Réglages refusés : fréquence de 150 à 960 MHz, SF 5 à 12, CR 4/5 à 4/8, puissance −9 à 22 dBm.",
                      true);
        return;
    }
    if (!meshcore_form_armed(s->confirm_at, CONFIRM_MS)) { /* first touch (or too late): CONFIRMER for a few seconds */
        s->confirm_at = meshcore_form_arm();
        editor_status(s, "Touche CONFIRMER pour envoyer ces réglages au module radio.", false);
        refresh_editor(s);
        return;
    }
    s->confirm_at = 0;
    s->edit_cfg = r;
    if (!meshcore_model_request_radio(s->model, &r)) {
        editor_status(s, "Un changement de réglages est déjà en cours, réessaie dans un instant.", true);
        return;
    }
    s->waiting = true;
    show_keyboard(s, false);
    editor_status(s, "Envoi au module radio (CMD_SET_RADIO_PARAMS, CMD_SET_RADIO_TX_POWER)…", false);
    refresh_editor(s);
}

static void editor_clicked(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_radio_config_t *c = &s->edit_cfg;
    bool changed = true;
    if (t == s->apply) {
        apply_radio(s);
        return;
    } else if (t == s->cancel) {
        close_editor(s);
        return;
    } else if (t == s->preset) { /* EU/UK narrow, the common MeshCore setting in Europe */
        lv_textarea_set_text(s->field, "869,618");
        c->bandwidth_hz = 62500;
        c->spreading_factor = 8;
        c->coding_rate = 8;
    } else if (t == s->sf_less && c->spreading_factor > 5) {
        --c->spreading_factor;
    } else if (t == s->sf_more && c->spreading_factor < 12) {
        ++c->spreading_factor;
    } else if (t == s->cr_less && c->coding_rate > 5) {
        --c->coding_rate;
    } else if (t == s->cr_more && c->coding_rate < 8) {
        ++c->coding_rate;
    } else if (t == s->power_less && c->tx_power_dbm > -9) {
        --c->tx_power_dbm;
    } else if (t == s->power_more && c->tx_power_dbm < 22) {
        ++c->tx_power_dbm;
    } else {
        changed = false;
        for (unsigned int i = 0; i < 5; ++i)
            if (t == s->bandwidth[i]) {
                c->bandwidth_hz = bandwidths[i];
                changed = true;
            }
    }
    if (changed) { /* new values: asked again, the help back */
        s->confirm_at = 0;
        editor_status(s, RADIO_HELP, false);
    }
    refresh_editor(s);
}

static void field_event(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && !s->waiting)
        show_keyboard(s, true);
    else if (code == LV_EVENT_VALUE_CHANGED) {
        s->confirm_at = 0;
        if (s->failed)
            editor_status(s, RADIO_HELP, false);
        refresh_editor(s);
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user)
{
    (void)keyboard;
    mesh_t *s = user;
    if (action == MESHCORE_KEYBOARD_ENTER)
        apply_radio(s);
    else
        show_keyboard(s, false);
}

static void scrim_clicked(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) == s->scrim)
        meshcore_overlay_request_close(s->scrim);
}

static bool editor_stepper(mesh_t *s, lv_obj_t *parent, const char *label, lv_obj_t **less, lv_obj_t **value, lv_obj_t **more)
{
    return meshcore_form_stepper(parent, label, s->compact, editor_clicked, s, less, value, more);
}

/* The editor lives on the workspace: whichever goes first, holder or
 * editor, the other one is told. */
static void scrim_deleted(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    if (meshcore_overlay_is_open(s->scrim))
        meshcore_overlay_hidden(s->scrim);
    s->scrim = s->panel = s->keyboard = s->field = NULL;
}

static bool build_editor(mesh_t *s)
{
    bool c = s->compact;
    s->scrim = lv_obj_create(s->workspace);
    s->panel = s->scrim ? lv_obj_create(s->scrim) : NULL;
    if (s->panel == NULL || lv_obj_add_event_cb(s->scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(s->scrim, scrim_deleted, LV_EVENT_DELETE, s) == NULL)
        return false;
    meshcore_ui_surface(s->scrim);
    meshcore_ui_surface(s->panel);
    lv_obj_set_clickable(s->scrim, true);
    lv_obj_set_floating(s->scrim, true);
    lv_obj_set_size(s->scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s->scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->scrim, 190, 0);
    lv_obj_set_size(s->panel, c ? lv_pct(96) : 720, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 8 : 18, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 3 : 8, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    lv_obj_t *title = meshcore_form_text(s->panel, "RADIO LORA", false, 0xE2CCFF, false, c), *row, *bw;
    if (title == NULL || (row = meshcore_form_row(s->panel, c)) == NULL ||
        meshcore_form_text(row, "Fréquence (MHz)", true, 0xE6DCF7, false, c) == NULL ||
        (s->field = lv_textarea_create(row)) == NULL ||
        (s->preset = meshcore_form_button(row, "EU/UK ÉTROIT", false, c, editor_clicked, s)) == NULL ||
        (bw = meshcore_form_row(s->panel, c)) == NULL || meshcore_form_text(bw, "Bande (kHz)", true, 0xE6DCF7, false, c) == NULL)
        return false;
    lv_obj_set_style_text_letter_space(title, 2, 0);
    for (unsigned int i = 0; i < 5; ++i)
        if ((s->bandwidth[i] = meshcore_form_button(bw, bandwidth_names[i], false, c, editor_clicked, s)) == NULL)
            return false;
    lv_obj_t *buttons;
    if (!editor_stepper(s, s->panel, "Facteur d’étalement", &s->sf_less, &s->sf, &s->sf_more) ||
        !editor_stepper(s, s->panel, "Taux de codage", &s->cr_less, &s->cr, &s->cr_more) ||
        !editor_stepper(s, s->panel, "Puissance d’émission", &s->power_less, &s->power, &s->power_more) ||
        (s->editor_status = meshcore_form_text(s->panel, "", true, 0x8A82A0, true, c)) == NULL ||
        (buttons = meshcore_form_row(s->panel, c)) == NULL ||
        (s->cancel = meshcore_form_button(buttons, "ANNULER", false, c, editor_clicked, s)) == NULL ||
        (s->apply = meshcore_form_button(buttons, "APPLIQUER", true, c, editor_clicked, s)) == NULL ||
        (s->keyboard = meshcore_keyboard_create(s->scrim, c, keyboard_action, s)) == NULL ||
        lv_obj_add_event_cb(s->field, field_event, LV_EVENT_ALL, s) == NULL)
        return false;
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_textarea_set_one_line(s->field, true);
    lv_textarea_set_max_length(s->field, 12);
    lv_textarea_set_accepted_chars(s->field, "0123456789.,");
    lv_obj_set_size(s->field, c ? 110 : 180, c ? 30 : 42);
    lv_obj_set_scroll_on_focus(s->field, false);
    lv_obj_set_style_text_font(s->field, c ? meshcore_typography_mono() : meshcore_typography_terminal(), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_bg_color(s->field, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(s->field, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s->field, 1, 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0xB58CF0), 0);
    lv_obj_set_style_radius(s->field, 10, 0);
    lv_obj_set_style_pad_hor(s->field, c ? 6 : 12, 0);
    lv_obj_set_style_pad_ver(s->field, c ? 4 : 8, 0);
    if (!meshcore_field_setup(s->field, false))
        return false;
    meshcore_keyboard_show(s->keyboard, false);
    lv_obj_set_hidden(s->scrim, true);
    return true;
}

/* ---- Contacts ----------------------------------------------------------------------------- */

static unsigned int mode_of(const meshcore_autoadd_t *a)
{
    if (!a->manual)
        return 0;
    return (a->config & MESHCORE_AUTOADD_ALL_TYPES) == 0 ? 2U : 1U;
}

static void contacts_clicked(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    if (s->model == NULL)
        return;
    meshcore_autoadd_t a = *meshcore_model_autoadd(s->model);
    bool changed = false;
    if (t == s->mode[0]) {
        a.manual = false;
        changed = true;
    } else if (t == s->mode[1]) {
        a.manual = true;
        if ((a.config & MESHCORE_AUTOADD_ALL_TYPES) == 0)
            a.config |= MESHCORE_AUTOADD_ALL_TYPES;
        changed = true;
    } else if (t == s->mode[2]) {
        a.manual = true;
        a.config &= (uint8_t)~MESHCORE_AUTOADD_ALL_TYPES;
        changed = true;
    } else if (t == s->hops_less && a.max_hops > 0) {
        --a.max_hops;
        changed = true;
    } else if (t == s->hops_more && a.max_hops < 64) {
        ++a.max_hops;
        changed = true;
    }
    for (unsigned int i = 0; i < 4; ++i)
        if (t == s->types[i]) {
            a.config ^= type_bits[i];
            changed = true;
        }
    for (unsigned int i = 0; i < 3; ++i)
        if (t == s->age[i]) {
            s->age_choice = i;
            s->purge_at = 0;
        }
    if (t == s->purge) {
        uint32_t model_now = 0;
        meshcore_model_now(s->model, &model_now);
        if (!meshcore_form_armed(s->purge_at, CONFIRM_MS)) {
            s->purge_at = meshcore_form_arm();
        } else {
            s->purge_at = 0;
            if (meshcore_model_request_purge(s->model, ages[s->age_choice], model_now)) {
                s->purging = true;
                meshcore_form_set(s->purge_status, "Suppression en cours (CMD_REMOVE_CONTACT)…");
            } else {
                meshcore_form_set(s->purge_status, "Rien à supprimer, ou une suppression est déjà en cours.");
            }
        }
    }
    if (changed && !meshcore_model_set_autoadd(s->model, &a))
        LV_LOG_WARN("Options: auto-add setting refused");
    meshcore_mesh_settings_update(s->holder);
}

static void overwrite_changed(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    if (s->model == NULL)
        return;
    meshcore_autoadd_t a = *meshcore_model_autoadd(s->model);
    if (lv_obj_has_state(s->overwrite, LV_STATE_CHECKED))
        a.config |= MESHCORE_AUTOADD_OVERWRITE_OLDEST;
    else
        a.config &= (uint8_t)~MESHCORE_AUTOADD_OVERWRITE_OLDEST;
    meshcore_model_set_autoadd(s->model, &a);
    meshcore_mesh_settings_update(s->holder);
}

static void edit_clicked(lv_event_t *e) { open_editor(lv_event_get_user_data(e)); }

static void holder_deleted(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != obj)
        return;
    mesh_t *s = lv_obj_get_user_data(obj);
    if (s == NULL)
        return;
    if (s->scrim != NULL)
        lv_obj_delete(s->scrim); /* its DELETE handler clears s->scrim */
    lv_obj_set_user_data(obj, NULL);
    lv_free(s);
}

lv_obj_t *meshcore_mesh_settings_create(lv_obj_t *column, lv_obj_t *workspace, bool compact)
{
    mesh_t *s = column && workspace ? lv_zalloc(sizeof(*s)) : NULL;
    if (s == NULL)
        return NULL;
    s->holder = lv_obj_create(column);
    if (s->holder == NULL || lv_obj_add_event_cb(s->holder, holder_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        if (s->holder != NULL)
            lv_obj_delete(s->holder);
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(s->holder, s);
    s->workspace = workspace;
    s->compact = compact;
    s->age_choice = 1;
    bool c = compact;
    meshcore_ui_surface(s->holder);
    lv_obj_set_size(s->holder, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->holder, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->holder, c ? 3 : 10, 0);
    lv_obj_t *sec, *row;
    bool ok = (sec = meshcore_form_section(s->holder, "Radio LoRa (MeshCore)", c)) != NULL &&
              (row = meshcore_form_row(sec, c)) != NULL &&
              (s->radio = meshcore_form_text(row, "", false, 0xF0E8FF, true, c)) != NULL &&
              (s->edit = meshcore_form_button(row, c ? LV_SYMBOL_EDIT : "MODIFIER", true, c, edit_clicked, s)) != NULL &&
              (s->radio_status = meshcore_form_text(sec, "", true, 0x81758E, true, c)) != NULL;
    if (ok) { /* the summary wraps beside its button: long in compact */
        lv_obj_set_width(s->radio, 1);
        lv_obj_set_flex_grow(s->radio, 1);
    }
    ok = ok && (sec = meshcore_form_section(s->holder, "Contacts", c)) != NULL &&
         meshcore_form_text(sec, "Ajout automatique des nœuds entendus", true, 0xE6DCF7, false, c) != NULL &&
         (row = meshcore_form_row(sec, c)) != NULL &&
         (s->mode[0] = meshcore_form_button(row, "TOUS", false, c, contacts_clicked, s)) != NULL &&
         (s->mode[1] = meshcore_form_button(row, "CHOISIS", false, c, contacts_clicked, s)) != NULL &&
         (s->mode[2] = meshcore_form_button(row, "AUCUN", false, c, contacts_clicked, s)) != NULL &&
         (s->types_row = meshcore_form_row(sec, c)) != NULL;
    static const char *const type_names[4] = {"CLIENTS", "RÉPÉTEURS", "ROOMS", "CAPTEURS"};
    for (unsigned int i = 0; ok && i < 4; ++i)
        ok = (s->types[i] = meshcore_form_button(s->types_row, type_names[i], false, c, contacts_clicked, s)) != NULL;
    ok = ok && meshcore_form_stepper(sec, "Sauts au plus", c, contacts_clicked, s, &s->hops_less, &s->hops, &s->hops_more) &&
         (s->overwrite = meshcore_form_switch(sec, "Liste pleine : remplacer le plus ancien (sauf favoris)", c,
                                              overwrite_changed, s)) != NULL &&
         meshcore_form_text(sec, "Réglage gardé par le module radio (CMD_SET_OTHER_PARAMS, CMD_SET_AUTOADD_CONFIG).", true,
                            0x81758E, true, c) != NULL &&
         meshcore_form_text(sec, "Supprimer les contacts inactifs depuis", true, 0xE6DCF7, false, c) != NULL &&
         (row = meshcore_form_row(sec, c)) != NULL;
    static const char *const age_names[3] = {"7 JOURS", "30 JOURS", "90 JOURS"};
    for (unsigned int i = 0; ok && i < 3; ++i)
        ok = (s->age[i] = meshcore_form_button(row, age_names[i], false, c, contacts_clicked, s)) != NULL;
    ok = ok && (s->purge = meshcore_form_button(row, "SUPPRIMER", false, c, contacts_clicked, s)) != NULL &&
         (s->purge_count = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) != NULL &&
         (s->purge_status = meshcore_form_text(sec, "", true, 0x81758E, true, c)) != NULL && build_editor(s);
    if (!ok) {
        LV_LOG_ERROR("Options: cannot build the radio and contacts sections");
        lv_obj_delete(s->holder); /* frees s */
        return NULL;
    }
    meshcore_mesh_settings_update(s->holder);
    return s->holder;
}

void meshcore_mesh_settings_bind_model(lv_obj_t *mesh, meshcore_model_t *model)
{
    mesh_t *s = state(mesh);
    if (s == NULL)
        return;
    close_editor(s);
    s->model = model;
    s->waiting = s->purging = false;
    meshcore_mesh_settings_update(mesh);
}

void meshcore_mesh_settings_update(lv_obj_t *mesh)
{
    mesh_t *s = state(mesh);
    if (s == NULL)
        return;
    const meshcore_radio_config_t *r = s->model ? meshcore_model_radio(s->model) : NULL;
    char line[200];
    if (r != NULL)
        radio_line(r, line, sizeof(line));
    else
        snprintf(line, sizeof(line), "—");
    meshcore_form_set(s->radio, line);
    lv_obj_set_state(s->edit, LV_STATE_DISABLED, r == NULL);
    if (s->waiting && s->model != NULL && s->scrim != NULL) {
        meshcore_action_state_t st = meshcore_model_radio_state(s->model);
        if (st == MESHCORE_ACTION_IDLE) {
            s->waiting = false;
            close_editor(s);
            meshcore_form_set(s->radio_status, "Réglages radio appliqués par le module.");
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->waiting = false;
            editor_status(s, "Échec : le module radio n’a pas appliqué ces réglages. Vérifie la connexion.", true);
        }
        refresh_editor(s);
    }
    if (r == NULL)
        meshcore_form_set(s->radio_status, "Aucun module radio : réglages indisponibles.");
    else if (strcmp(lv_label_get_text(s->radio_status), "Réglages radio appliqués par le module.") != 0)
        meshcore_form_set(s->radio_status, "Fréquence, bande, facteur d’étalement, taux de codage et puissance du module "
                                           "radio (CMD_SET_RADIO_PARAMS).");
    bool has = s->model != NULL && r != NULL;
    const meshcore_autoadd_t *a = s->model ? meshcore_model_autoadd(s->model) : NULL;
    unsigned int mode = a ? mode_of(a) : 0;
    for (unsigned int i = 0; i < 3; ++i) {
        lv_obj_set_state(s->mode[i], LV_STATE_CHECKED, a != NULL && i == mode);
        lv_obj_set_state(s->mode[i], LV_STATE_DISABLED, !has);
        lv_obj_set_state(s->age[i], LV_STATE_CHECKED, i == s->age_choice);
        lv_obj_set_state(s->age[i], LV_STATE_DISABLED, !has);
    }
    lv_obj_set_hidden(s->types_row, a == NULL || mode != 1);
    for (unsigned int i = 0; i < 4; ++i)
        lv_obj_set_state(s->types[i], LV_STATE_CHECKED, a != NULL && (a->config & type_bits[i]) != 0);
    if (a != NULL && a->max_hops > 0)
        snprintf(line, sizeof(line), "%u", a->max_hops);
    else
        snprintf(line, sizeof(line), "sans limite");
    meshcore_form_set(s->hops, line);
    lv_obj_set_state(s->hops_less, LV_STATE_DISABLED, !has || a->max_hops == 0);
    lv_obj_set_state(s->hops_more, LV_STATE_DISABLED, !has || a->max_hops >= 64);
    lv_obj_set_state(s->overwrite, LV_STATE_CHECKED, a != NULL && (a->config & MESHCORE_AUTOADD_OVERWRITE_OLDEST) != 0);
    lv_obj_set_state(s->overwrite, LV_STATE_DISABLED, !has);
    /* Purge. */
    uint32_t model_now = 0;
    bool timed = s->model != NULL && meshcore_model_now(s->model, &model_now);
    size_t count = timed ? meshcore_model_purge_count(s->model, ages[s->age_choice], model_now) : 0;
    snprintf(line, sizeof(line), count == 0 ? "Aucun contact inactif depuis ce délai (ceux d’une conversation restent)."
                                            : "%u contact%s inactif%s depuis ce délai, sans conversation.",
             (unsigned int)count, count > 1 ? "s" : "", count > 1 ? "s" : "");
    meshcore_form_set(s->purge_count, line);
    bool confirming = meshcore_form_armed(s->purge_at, CONFIRM_MS);
    if (!confirming)
        s->purge_at = 0;
    meshcore_form_set_button(s->purge, confirming ? "CONFIRMER" : "SUPPRIMER");
    lv_obj_set_style_border_color(s->purge, lv_color_hex(confirming ? 0xFF8FB5 : 0x7B5BB0), 0);
    lv_obj_set_state(s->purge, LV_STATE_DISABLED, !has || count == 0 || s->purging);
    if (s->purging && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_purge_state(s->model);
        if (st == MESHCORE_ACTION_IDLE || st == MESHCORE_ACTION_FAILED) {
            s->purging = false;
            meshcore_form_set(s->purge_status, st == MESHCORE_ACTION_IDLE ? "Contacts inactifs supprimés du module radio."
                                                                          : "Échec : le module radio n’a rien supprimé.");
        }
    }
}

void meshcore_mesh_settings_dismiss(lv_obj_t *mesh)
{
    mesh_t *s = state(mesh);
    if (s != NULL)
        close_editor(s);
}

bool meshcore_mesh_settings_snapshot(lv_obj_t *mesh, meshcore_mesh_settings_snapshot_t *out)
{
    mesh_t *s = state(mesh);
    if (s == NULL || out == NULL || s->scrim == NULL) /* the editor went with the workspace */
        return false;
    memset(out, 0, sizeof(*out));
    snprintf(out->radio, sizeof(out->radio), "%s", lv_label_get_text(s->radio));
    snprintf(out->radio_status, sizeof(out->radio_status), "%s", lv_label_get_text(s->radio_status));
    snprintf(out->purge_count, sizeof(out->purge_count), "%s", lv_label_get_text(s->purge_count));
    snprintf(out->purge_status, sizeof(out->purge_status), "%s", lv_label_get_text(s->purge_status));
    snprintf(out->hops, sizeof(out->hops), "%s", lv_label_get_text(s->hops));
    out->edit = s->edit;
    memcpy(out->mode, s->mode, sizeof(out->mode));
    memcpy(out->types, s->types, sizeof(out->types));
    out->hops_less = s->hops_less;
    out->hops_more = s->hops_more;
    out->overwrite = s->overwrite;
    memcpy(out->age, s->age, sizeof(out->age));
    out->purge = s->purge;
    out->editor_open = s->scrim != NULL && !lv_obj_is_hidden(s->scrim);
    out->waiting = s->waiting;
    out->editor = s->panel;
    out->field = s->field;
    out->preset = s->preset;
    memcpy(out->bandwidth, s->bandwidth, sizeof(out->bandwidth));
    out->sf_less = s->sf_less;
    out->sf_more = s->sf_more;
    out->cr_less = s->cr_less;
    out->cr_more = s->cr_more;
    out->power_less = s->power_less;
    out->power_more = s->power_more;
    out->apply = s->apply;
    out->cancel = s->cancel;
    out->keyboard = s->keyboard;
    char bw[16];
    bandwidth_text(s->edit_cfg.bandwidth_hz, bw, sizeof(bw));
    snprintf(out->edited, sizeof(out->edited), "%s|%s|SF%u|4/%u|%d", lv_textarea_get_text(s->field), bw,
             s->edit_cfg.spreading_factor, s->edit_cfg.coding_rate, s->edit_cfg.tx_power_dbm);
    snprintf(out->editor_status, sizeof(out->editor_status), "%s", lv_label_get_text(s->editor_status));
    return true;
}
