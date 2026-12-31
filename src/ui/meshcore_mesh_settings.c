#include "meshcore_mesh_settings.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_radio_link.h"
#include "meshcore_ble_panel.h"
#include "app/meshcore_radio_presets.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_overlay.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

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
    /* link (0.9.26): automatic, Grove, USB; 0.9.36: Bluetooth and its panel */
    lv_obj_t *link[MESHCORE_RADIO_LINK_MODES], *link_status, *ble;
    /* radio */
    lv_obj_t *radio, *radio_status, *edit;
    lv_obj_t *scrim, *panel, *list, *presets[MESHCORE_MESH_PRESETS_MAX], *current, *power, *power_less, *power_more,
        *editor_status, *apply, *cancel;
    meshcore_radio_config_t edit_cfg;
    int choice; /* preset chosen, -1 none (the radio's own settings) */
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
    snprintf(out, size, "%lu%c%03lu", (unsigned long)(hz / 1000000U), meshcore_i18n_decimal(), (unsigned long)((hz % 1000000U + 500U) / 1000U));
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
    "Choose the MeshCore preset of your mesh: all nodes that hear each other have the same frequency, the same "      \
    "bandwidth, the same SF and the same CR. The power is up to you."

/* "869,618 MHz • 62,5 kHz • SF8 • CR 4/8" */
static void preset_line(const meshcore_radio_preset_t *p, char *out, size_t size)
{
    char f[24], bw[16];
    mhz(p->frequency_hz, f, sizeof(f));
    bandwidth_text(p->bandwidth_hz, bw, sizeof(bw));
    snprintf(out, size, "%s MHz • %s kHz • SF%u • CR 4/%u", f, bw, p->spreading_factor, p->coding_rate);
}

static void refresh_editor(mesh_t *s)
{
    char t[32];
    size_t n = meshcore_radio_preset_count();
    for (size_t i = 0; i < n && i < MESHCORE_MESH_PRESETS_MAX; ++i)
        if (s->presets[i] != NULL)
            lv_obj_set_state(s->presets[i], LV_STATE_CHECKED, s->choice == (int)i);
    if (s->current != NULL) /* the radio's own settings, when no preset has them */
        lv_obj_set_hidden(s->current, s->choice >= 0);
    snprintf(t, sizeof(t), "%d dBm", s->edit_cfg.has_tx_power ? s->edit_cfg.tx_power_dbm : 22);
    meshcore_form_set(s->power, t);
    lv_obj_set_state(s->power_less, LV_STATE_DISABLED, s->edit_cfg.tx_power_dbm <= -9);
    lv_obj_set_state(s->power_more, LV_STATE_DISABLED, s->edit_cfg.tx_power_dbm >= 22);
    bool confirming = meshcore_form_armed(s->confirm_at, CONFIRM_MS);
    if (!confirming)
        s->confirm_at = 0;
    meshcore_form_set_button(s->apply, s->waiting ? _("SENDING…") : confirming ? _("CONFIRM") : _("APPLY"));
    lv_obj_set_style_border_color(s->apply, lv_color_hex(confirming ? 0xFF8FB5 : 0xC99AFF), 0);
    lv_obj_set_state(s->apply, LV_STATE_DISABLED, s->waiting);
}

static void close_editor(mesh_t *s)
{
    if (s->scrim == NULL || lv_obj_is_hidden(s->scrim))
        return;
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
}

static void close_overlay(void *user) { close_editor(user); }
static bool editor_unsaved(void *user)
{
    mesh_t *s = user;
    const meshcore_radio_config_t *r = s->model ? meshcore_model_radio(s->model) : NULL;
    if (r == NULL || s->waiting)
        return false;
    return s->edit_cfg.frequency_hz != r->frequency_hz || s->edit_cfg.bandwidth_hz != r->bandwidth_hz ||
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
    s->choice = meshcore_radio_preset_find(r);
    if (s->current != NULL) {
        char line[96];
        meshcore_radio_preset_t own = {"", r->frequency_hz, r->bandwidth_hz, r->spreading_factor, r->coding_rate};
        preset_line(&own, line, sizeof(line));
        char text[160];
        snprintf(text, sizeof(text), _("Current setting, not a preset: %s"), line);
        meshcore_form_set(s->current, text);
    }
    s->confirm_at = 0;
    s->waiting = false;
    editor_status(s, _(RADIO_HELP), false);
    refresh_editor(s);
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_move_foreground(s->scrim);
    meshcore_overlay_shown(s->scrim, &editor_ops, s);
    lv_obj_update_layout(s->scrim);
    if (s->choice >= 0 && s->choice < MESHCORE_MESH_PRESETS_MAX && s->presets[s->choice] != NULL)
        lv_obj_scroll_to_view(s->presets[s->choice], LV_ANIM_OFF); /* the one in use, in sight */
    else
        lv_obj_scroll_to_y(s->list, 0, LV_ANIM_OFF);
}

static void apply_radio(mesh_t *s)
{
    if (s->waiting || s->model == NULL)
        return;
    meshcore_radio_config_t r = s->edit_cfg;
    if (!meshcore_model_radio_valid(&r)) {
        editor_status(s, _("Settings refused: frequency 150 to 960 MHz, SF 5 to 12, CR 4/5 to 4/8, power −9 to 22 dBm."),
                      true);
        return;
    }
    if (!meshcore_form_armed(s->confirm_at, CONFIRM_MS)) { /* first touch (or too late): CONFIRMER for a few seconds */
        s->confirm_at = meshcore_form_arm();
        editor_status(s, _("Touch CONFIRM to send these settings to the radio module."), false);
        refresh_editor(s);
        return;
    }
    s->confirm_at = 0;
    if (!meshcore_model_request_radio(s->model, &r)) {
        editor_status(s, _("A settings change is already running, try again in a moment."), true);
        return;
    }
    s->waiting = true;
    editor_status(s, _("Sending to the radio module (CMD_SET_RADIO_PARAMS, CMD_SET_RADIO_TX_POWER)…"), false);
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
    } else if (s->waiting) {
        return;
    } else if (t == s->power_less && c->tx_power_dbm > -9) {
        --c->tx_power_dbm;
    } else if (t == s->power_more && c->tx_power_dbm < 22) {
        ++c->tx_power_dbm;
    } else {
        changed = false;
        size_t n = meshcore_radio_preset_count();
        for (size_t i = 0; i < n && i < MESHCORE_MESH_PRESETS_MAX; ++i)
            if (t == s->presets[i]) {
                meshcore_radio_preset_apply(meshcore_radio_preset(i), c);
                s->choice = (int)i;
                changed = true;
            }
    }
    if (changed) { /* new values: asked again, the help back */
        s->confirm_at = 0;
        editor_status(s, _(RADIO_HELP), false);
    }
    refresh_editor(s);
}

static void scrim_clicked(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) == s->scrim)
        meshcore_overlay_request_close(s->scrim);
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
    s->scrim = s->panel = s->list = s->current = NULL;
    memset(s->presets, 0, sizeof(s->presets));
}

/* One preset of the list: its name, its parameters under it. */
static lv_obj_t *preset_row(mesh_t *s, const meshcore_radio_preset_t *p)
{
    bool c = s->compact;
    lv_obj_t *row = lv_obj_create(s->list);
    if (row == NULL || lv_obj_add_event_cb(row, editor_clicked, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    meshcore_ui_surface(row);
    lv_obj_set_clickable(row, true);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(row, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(row, c ? 4 : 8, 0);
    lv_obj_set_style_pad_row(row, 2, 0);
    lv_obj_set_style_radius(row, 10, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0x3B2A55), 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0xC99AFF), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x170F24), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x2C1A4C), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
    char line[96];
    preset_line(p, line, sizeof(line));
    lv_obj_t *name = lv_label_create(row), *params = name ? lv_label_create(row) : NULL;
    if (params == NULL)
        return NULL;
    lv_label_set_text(name, p->name);
    lv_obj_set_style_text_font(name, meshcore_typography_navigation(c ? 320 : 1280), 0);
    lv_obj_set_style_text_color(name, lv_color_hex(0xF0E8FF), 0);
    lv_label_set_text(params, line);
    lv_obj_set_style_text_font(params, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0);
    lv_obj_set_style_text_color(params, lv_color_hex(0xB7A6D3), 0);
    return row;
}

static bool build_editor(mesh_t *s)
{
    bool c = s->compact;
    s->choice = -1;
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
    lv_obj_set_size(s->panel, c ? lv_pct(96) : 760, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(s->panel, lv_pct(96), 0);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 8 : 18, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 3 : 8, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    lv_obj_t *title = meshcore_form_text(s->panel, _("LORA RADIO • MESHCORE PRESETS"), false, 0xE2CCFF, false, c);
    s->current = title ? meshcore_form_text(s->panel, "", true, 0xFFB98F, true, c) : NULL;
    s->list = s->current ? lv_obj_create(s->panel) : NULL;
    if (s->list == NULL || !meshcore_ui_scroller(s->list))
        return false;
    lv_obj_set_style_text_letter_space(title, 2, 0);
    meshcore_ui_surface(s->list);
    lv_obj_set_scrollable(s->list, true);
    lv_obj_set_scroll_dir(s->list, LV_DIR_VER);
    lv_obj_set_size(s->list, lv_pct(100), c ? 200 : 330);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->list, c ? 3 : 6, 0);
    lv_obj_set_style_pad_right(s->list, c ? 8 : 14, 0); /* room for the rail */
    size_t n = meshcore_radio_preset_count();
    for (size_t i = 0; i < n && i < MESHCORE_MESH_PRESETS_MAX; ++i)
        if ((s->presets[i] = preset_row(s, meshcore_radio_preset(i))) == NULL)
            return false;
    lv_obj_t *buttons;
    if (!meshcore_form_stepper(s->panel, _("Transmit power"), c, editor_clicked, s, &s->power_less, &s->power,
                               &s->power_more) ||
        (s->editor_status = meshcore_form_text(s->panel, "", true, 0x8A82A0, true, c)) == NULL ||
        (buttons = meshcore_form_row(s->panel, c)) == NULL ||
        (s->cancel = meshcore_form_button(buttons, _("CANCEL"), false, c, editor_clicked, s)) == NULL ||
        (s->apply = meshcore_form_button(buttons, _("APPLY"), true, c, editor_clicked, s)) == NULL)
        return false;
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(s->panel);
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
                meshcore_form_set(s->purge_status, _("Deleting (CMD_REMOVE_CONTACT)…"));
            } else {
                meshcore_form_set(s->purge_status, _("Nothing to delete, or a deletion is already running."));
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

/* 0.9.26: the port of the radio module, kept in prefs.txt. */
static void link_clicked(lv_event_t *e)
{
    mesh_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; s != NULL && i < MESHCORE_RADIO_LINK_MODES; ++i) {
        if (t != s->link[i])
            continue;
        meshcore_prefs_t p = *meshcore_device_prefs();
        bool changed = p.radio_link != i;
        if (changed) {
            p.radio_link = i;
            meshcore_device_set_prefs(&p);
        }
        meshcore_mesh_settings_update(s->holder);
        if (changed && i == MESHCORE_RADIO_LINK_BLUETOOTH)
            meshcore_ble_panel_activate(s->ble); /* 0.9.37: the search starts with the mode */
        return;
    }
}

static void battery_line(char *line, size_t size);

static void link_line(char *line, size_t size)
{
    const meshcore_radio_link_status_t *st = meshcore_radio_link_status();
    if (st->available && st->usb_problem != MESHCORE_USB_FINE) { /* 0.9.31 */
        meshcore_radio_link_problem_text(st->usb_problem, st->usb_ids, line, size);
        size_t used = strlen(line);
        /* 0.9.35: said only when a radio answers there (most users have
         * no Unit C6L). */
        if (st->port == MESHCORE_RADIO_PORT_GROVE && st->ready && used + 2 < size)
            snprintf(line + used, size - used, " %s", _("Meanwhile, the radio of the Grove port is used."));
    } else if (st->available && st->port == MESHCORE_RADIO_PORT_BLE && st->grove_also) /* 0.9.36 */
        snprintf(line, size,
                 _("Two radios: %s by Bluetooth is used; the radio on the Grove port stays on but is no longer "
                   "followed (its messages do not show here). Unplug it."),
                 st->device[0] ? st->device : _("the Bluetooth radio"));
    else if (st->available && st->port == MESHCORE_RADIO_PORT_USB && st->grove_also) /* 0.9.28 */
        snprintf(line, size,
                 _("Two radios plugged in: %s by USB is used; the radio on the Grove port stays on but is no longer "
                   "followed (its messages do not show here). Unplug it."),
                 st->device[0] ? st->device : _("the USB radio"));
    else if (!st->available)
        snprintf(line, size, "%s", _("On the Tab5: a MeshCore companion on the USB-A port (USB firmware) or over "
                                     "Bluetooth (Bluetooth firmware), or a Unit C6L on the Grove port."));
    else if (st->port == MESHCORE_RADIO_PORT_NONE && st->mode == MESHCORE_RADIO_LINK_BLUETOOTH) /* 0.9.36 */
        snprintf(line, size, "%s", _("Bluetooth only: pair a MeshCore companion (Bluetooth firmware) below."));
    else if (st->port == MESHCORE_RADIO_PORT_NONE)
        snprintf(line, size, "%s", _("USB only: plug a MeshCore companion (USB firmware) into the USB-A port."));
    else if (st->port == MESHCORE_RADIO_PORT_BLE && st->ready)
        snprintf(line, size, _("Connected by Bluetooth: %s."), st->device[0] ? st->device : "MeshCore");
    else if (st->port == MESHCORE_RADIO_PORT_BLE)
        snprintf(line, size, "%s", _("Bluetooth companion connected: waiting for its answer."));
    else if (st->port == MESHCORE_RADIO_PORT_USB && st->ready)
        snprintf(line, size, _("Connected by USB: %s."), st->device[0] ? st->device : "MeshCore");
    else if (st->port == MESHCORE_RADIO_PORT_USB)
        snprintf(line, size, "%s", _("USB device found: waiting for its answer. It needs the MeshCore companion firmware "
                                     "for USB."));
    else if (st->ready)
        snprintf(line, size, _("Connected on the Grove port: %s."), st->device[0] ? st->device : "MeshCore");
    else if (st->mode == MESHCORE_RADIO_LINK_GROVE)
        snprintf(line, size, "%s", _("Grove port: no answer yet. Plug a Unit C6L into it, with its MeshCore firmware."));
    else /* 0.9.35: automatic and nothing answers: most users have no Unit C6L */
        snprintf(line, size, "%s", _("No MeshCore radio yet: plug a MeshCore companion with its USB firmware into the "
                                     "USB-A port, pair one over Bluetooth, or plug a Unit C6L into the Grove port."));
}

void meshcore_mesh_settings_link_text(char *line, size_t size)
{
    if (line != NULL && size > 0) {
        link_line(line, size);
        battery_line(line, size);
    }
}

/* 0.9.40: the radio's battery, after the connection line. */
static void battery_line(char *line, size_t size)
{
    const meshcore_radio_link_status_t *st = meshcore_radio_link_status();
    char level[48];
    meshcore_radio_link_battery_text(st->available && st->ready ? st->battery_mv : 0, level, sizeof(level));
    size_t used = strlen(line);
    if (level[0] != '\0' && used + 2 < size)
        snprintf(line + used, size - used, _(" Radio battery: %s."), level);
}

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
    static const char *const link_names[MESHCORE_RADIO_LINK_MODES] = {N_("AUTOMATIC"), N_("GROVE"), N_("USB"),
                                                                      N_("BLUETOOTH")};
    bool ok = (sec = meshcore_form_section(s->holder, _("Radio module"), c)) != NULL &&
              meshcore_form_text(sec, _("Connection"), true, 0xE6DCF7, false, c) != NULL &&
              (row = meshcore_form_row(sec, c)) != NULL;
    for (unsigned int i = 0; ok && i < MESHCORE_RADIO_LINK_MODES; ++i)
        ok = (s->link[i] = meshcore_form_button(row, _(link_names[i]), false, c, link_clicked, s)) != NULL;
    ok = ok && (s->link_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) != NULL &&
         meshcore_form_text(sec, _("Automatic: USB when a companion is plugged in there, else the Bluetooth companion "
                                   "paired, else the Grove port."),
                            true, 0x81758E, true, c) != NULL &&
         (s->ble = meshcore_ble_panel_create(sec, c)) != NULL;
    ok = ok && (sec = meshcore_form_section(s->holder, _("LoRa radio (MeshCore)"), c)) != NULL &&
              (row = meshcore_form_row(sec, c)) != NULL &&
              (s->radio = meshcore_form_text(row, "", false, 0xF0E8FF, true, c)) != NULL &&
              (s->edit = meshcore_form_button(row, c ? LV_SYMBOL_EDIT : _("EDIT"), true, c, edit_clicked, s)) != NULL &&
              (s->radio_status = meshcore_form_text(sec, "", true, 0x81758E, true, c)) != NULL;
    if (ok) { /* the summary wraps beside its button: long in compact */
        lv_obj_set_width(s->radio, 1);
        lv_obj_set_flex_grow(s->radio, 1);
    }
    ok = ok && (sec = meshcore_form_section(s->holder, _("Contacts"), c)) != NULL &&
         meshcore_form_text(sec, _("Automatic adding of the nodes heard"), true, 0xE6DCF7, false, c) != NULL &&
         (row = meshcore_form_row(sec, c)) != NULL &&
         (s->mode[0] = meshcore_form_button(row, _("ALL"), false, c, contacts_clicked, s)) != NULL &&
         (s->mode[1] = meshcore_form_button(row, _("CHOSEN"), false, c, contacts_clicked, s)) != NULL &&
         (s->mode[2] = meshcore_form_button(row, _("NONE"), false, c, contacts_clicked, s)) != NULL &&
         (s->types_row = meshcore_form_row(sec, c)) != NULL;
    static const char *const type_names[4] = {N_("CLIENTS"), N_("REPEATERS"), N_("ROOMS"), N_("SENSORS")};
    for (unsigned int i = 0; ok && i < 4; ++i)
        ok = (s->types[i] = meshcore_form_button(s->types_row, _(type_names[i]), false, c, contacts_clicked, s)) != NULL;
    ok = ok && meshcore_form_stepper(sec, _("Hops at most"), c, contacts_clicked, s, &s->hops_less, &s->hops, &s->hops_more) &&
         (s->overwrite = meshcore_form_switch(sec, _("List full: replace the oldest (favorites excepted)"), c,
                                              overwrite_changed, s)) != NULL &&
         meshcore_form_text(sec, _("Setting kept by the radio module (CMD_SET_OTHER_PARAMS, CMD_SET_AUTOADD_CONFIG)."), true,
                            0x81758E, true, c) != NULL &&
         meshcore_form_text(sec, _("Delete contacts inactive for"), true, 0xE6DCF7, false, c) != NULL &&
         (row = meshcore_form_row(sec, c)) != NULL;
    static const char *const age_names[3] = {N_("7 DAYS"), N_("30 DAYS"), N_("90 DAYS")};
    for (unsigned int i = 0; ok && i < 3; ++i)
        ok = (s->age[i] = meshcore_form_button(row, _(age_names[i]), false, c, contacts_clicked, s)) != NULL;
    ok = ok && (s->purge = meshcore_form_button(row, _("DELETE"), false, c, contacts_clicked, s)) != NULL &&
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
    char line[400];
    unsigned int link = meshcore_device_prefs()->radio_link;
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
        lv_obj_set_state(s->link[i], LV_STATE_CHECKED, i == link);
    link_line(line, sizeof(line));
    battery_line(line, sizeof(line));
    meshcore_form_set(s->link_status, line);
    /* 0.9.36: the Bluetooth panel in BLUETOOTH, and in automatic once a
     * companion is paired (to see it, forget it). */
    lv_obj_set_hidden(s->ble, !(link == MESHCORE_RADIO_LINK_BLUETOOTH ||
                                (link == MESHCORE_RADIO_LINK_AUTO && meshcore_device_prefs()->ble_address[0] != '\0')));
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
            meshcore_form_set(s->radio_status, _("Radio settings applied by the module."));
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->waiting = false;
            editor_status(s, _("Failed: the radio module did not apply these settings. Check the connection."), true);
        }
        refresh_editor(s);
    }
    if (r == NULL)
        meshcore_form_set(s->radio_status, _("No radio module: settings unavailable."));
    else if (strcmp(lv_label_get_text(s->radio_status), _("Radio settings applied by the module.")) != 0)
        meshcore_form_set(s->radio_status, _("Frequency, bandwidth, spreading factor, coding rate and power of the radio module "
                                             "(CMD_SET_RADIO_PARAMS)."));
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
        snprintf(line, sizeof(line), "%s", _("no limit"));
    meshcore_form_set(s->hops, line);
    lv_obj_set_state(s->hops_less, LV_STATE_DISABLED, !has || a->max_hops == 0);
    lv_obj_set_state(s->hops_more, LV_STATE_DISABLED, !has || a->max_hops >= 64);
    lv_obj_set_state(s->overwrite, LV_STATE_CHECKED, a != NULL && (a->config & MESHCORE_AUTOADD_OVERWRITE_OLDEST) != 0);
    lv_obj_set_state(s->overwrite, LV_STATE_DISABLED, !has);
    /* Purge. */
    uint32_t model_now = 0;
    bool timed = s->model != NULL && meshcore_model_now(s->model, &model_now);
    size_t count = timed ? meshcore_model_purge_count(s->model, ages[s->age_choice], model_now) : 0;
    snprintf(line, sizeof(line), count == 0 ? _("No contact inactive for that long (those with a conversation stay).")
                                            : count > 1 ? _("%u contacts inactive for that long, without a conversation.")
                                                      : _("%u contact inactive for that long, without a conversation."),
             (unsigned int)count);
    meshcore_form_set(s->purge_count, line);
    bool confirming = meshcore_form_armed(s->purge_at, CONFIRM_MS);
    if (!confirming)
        s->purge_at = 0;
    meshcore_form_set_button(s->purge, confirming ? _("CONFIRM") : _("DELETE"));
    lv_obj_set_style_border_color(s->purge, lv_color_hex(confirming ? 0xFF8FB5 : 0x7B5BB0), 0);
    lv_obj_set_state(s->purge, LV_STATE_DISABLED, !has || count == 0 || s->purging);
    if (s->purging && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_purge_state(s->model);
        if (st == MESHCORE_ACTION_IDLE || st == MESHCORE_ACTION_FAILED) {
            s->purging = false;
            meshcore_form_set(s->purge_status, st == MESHCORE_ACTION_IDLE ? _("Inactive contacts deleted from the radio module.")
                                                                          : _("Failed: the radio module deleted nothing."));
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
    snprintf(out->link_status, sizeof(out->link_status), "%s", lv_label_get_text(s->link_status));
    memcpy(out->link, s->link, sizeof(out->link));
    out->ble = s->ble;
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
    out->list = s->list;
    out->current = s->current;
    out->preset_count = meshcore_radio_preset_count();
    memcpy(out->presets, s->presets, sizeof(out->presets));
    out->choice = s->choice;
    out->power_less = s->power_less;
    out->power_more = s->power_more;
    out->apply = s->apply;
    out->cancel = s->cancel;
    char f[24], bw[16];
    mhz(s->edit_cfg.frequency_hz, f, sizeof(f));
    bandwidth_text(s->edit_cfg.bandwidth_hz, bw, sizeof(bw));
    snprintf(out->edited, sizeof(out->edited), "%s|%s|SF%u|4/%u|%d", f, bw, s->edit_cfg.spreading_factor,
             s->edit_cfg.coding_rate, s->edit_cfg.tx_power_dbm);
    snprintf(out->editor_status, sizeof(out->editor_status), "%s", lv_label_get_text(s->editor_status));
    return true;
}
