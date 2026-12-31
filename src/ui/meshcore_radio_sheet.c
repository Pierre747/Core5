#include "meshcore_radio_sheet.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_prefs.h"
#include "app/meshcore_trace.h"
#include "meshcore_ble_panel.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_mesh_settings.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define TICK_MS 500U

typedef struct {
    lv_obj_t *sheet, *body, *title, *line, *row, *ble, *close;
    lv_obj_t *modes[MESHCORE_RADIO_LINK_MODES];
    lv_timer_t *timer;
    char text[400];
} sheet_t;

static sheet_t *current;

static const struct {
    meshcore_radio_link_mode_t mode;
    const char *label;
} order[MESHCORE_RADIO_LINK_MODES] = {{MESHCORE_RADIO_LINK_AUTO, N_("AUTOMATIC")},
                                     {MESHCORE_RADIO_LINK_USB, N_("USB COMPANION")},
                                     {MESHCORE_RADIO_LINK_BLUETOOTH, N_("BLUETOOTH COMPANION")},
                                     {MESHCORE_RADIO_LINK_GROVE, N_("UNIT C6L (GROVE)")}};

void meshcore_radio_sheet_chip_text(const meshcore_radio_link_status_t *link, char *out, size_t size, bool *ready)
{
    if (ready != NULL)
        *ready = false;
    if (out == NULL || size == 0)
        return;
    if (link == NULL || !link->available) {
        snprintf(out, size, "%s", _("RADIO"));
        return;
    }
    const char *mode = link->mode == MESHCORE_RADIO_LINK_USB         ? "USB"
                       : link->mode == MESHCORE_RADIO_LINK_BLUETOOTH ? "BLUETOOTH"
                       : link->mode == MESHCORE_RADIO_LINK_GROVE     ? "GROVE"
                                                                     : _("AUTO");
    if (link->mode == MESHCORE_RADIO_LINK_AUTO && link->ready) /* automatic: where it answers */
        mode = link->port == MESHCORE_RADIO_PORT_USB ? "AUTO · USB"
               : link->port == MESHCORE_RADIO_PORT_BLE ? "AUTO · BLUETOOTH"
                                                       : "AUTO · GROVE";
    snprintf(out, size, _("RADIO · %s"), mode);
    if (ready != NULL)
        *ready = link->ready;
}

static void refresh(sheet_t *s)
{
    unsigned int mode = meshcore_device_prefs()->radio_link;
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
        if (s->modes[i] != NULL)
            lv_obj_set_state(s->modes[i], LV_STATE_CHECKED, i == mode);
    lv_obj_set_hidden(s->ble, mode != MESHCORE_RADIO_LINK_BLUETOOTH);
    char text[sizeof(s->text)];
    meshcore_mesh_settings_link_text(text, sizeof(text));
    if (strcmp(text, s->text) != 0) {
        snprintf(s->text, sizeof(s->text), "%s", text);
        meshcore_form_set(s->line, s->text);
    }
}

static void tick(lv_timer_t *t) { refresh(lv_timer_get_user_data(t)); }

static void mode_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i) {
        if (t != s->modes[i])
            continue;
        meshcore_prefs_t p = *meshcore_device_prefs();
        if (p.radio_link != i) {
            p.radio_link = i;
            meshcore_device_set_prefs(&p);
            meshcore_notice("ui", "radio sheet: radio link %s", meshcore_radio_link_mode_name((meshcore_radio_link_mode_t)i));
            if (i == MESHCORE_RADIO_LINK_BLUETOOTH)
                meshcore_ble_panel_activate(s->ble); /* nothing paired: the search starts */
        }
    }
    refresh(s);
}

static void close_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_obj_delete_async(s->sheet);
}

static void sheet_deleted(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    if (s->timer != NULL)
        lv_timer_delete(s->timer);
    if (current == s)
        current = NULL;
    lv_free(s);
}

lv_obj_t *meshcore_radio_sheet_open(bool compact)
{
    lv_obj_t *top = lv_layer_top();
    if (current != NULL || top == NULL)
        return NULL;
    sheet_t *s = lv_zalloc(sizeof(*s));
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
    bool c = compact;
    lv_obj_t *sheet = s->sheet;
    meshcore_ui_surface(sheet);
    lv_obj_set_size(sheet, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(sheet, lv_color_hex(0x07050C), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_clickable(sheet, true); /* nothing under it takes the touches */
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(sheet, c ? 10 : 36, 0);
    lv_obj_set_style_pad_row(sheet, c ? 6 : 14, 0);
    s->title = meshcore_form_text(sheet, _("Your MeshCore radio"), false, 0xC4A1FF, false, c);
    s->body = s->title != NULL ? lv_obj_create(sheet) : NULL;
    bool ok = s->body != NULL;
    if (ok) {
        meshcore_ui_surface(s->body);
        lv_obj_set_width(s->body, lv_pct(100));
        lv_obj_set_flex_grow(s->body, 1);
        lv_obj_set_flex_flow(s->body, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(s->body, c ? 6 : 12, 0);
        meshcore_ui_scroller(s->body);
        ok = (s->line = meshcore_form_text(s->body, "", true, 0xCBB8EA, true, c)) != NULL &&
             (s->row = meshcore_form_row(s->body, c)) != NULL;
    }
    for (unsigned int k = 0; ok && k < MESHCORE_RADIO_LINK_MODES; ++k)
        ok = (s->modes[order[k].mode] = meshcore_form_button(s->row, _(order[k].label), false, c, mode_clicked, s)) != NULL;
    ok = ok && (s->ble = meshcore_ble_panel_create(s->body, c)) != NULL &&
         (s->close = meshcore_form_button(sheet, _("CLOSE"), true, c, close_clicked, s)) != NULL &&
         (s->timer = lv_timer_create(tick, TICK_MS, s)) != NULL;
    if (!ok) {
        lv_obj_delete(sheet); /* frees s */
        return NULL;
    }
    lv_obj_set_flex_flow(s->row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_text_font(s->title, meshcore_typography_section(), 0);
    refresh(s);
    return sheet;
}

lv_obj_t *meshcore_radio_sheet_current(void) { return current != NULL ? current->sheet : NULL; }

bool meshcore_radio_sheet_snapshot(meshcore_radio_sheet_snapshot_t *out)
{
    if (out == NULL || current == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
        out->modes[i] = current->modes[i];
    out->ble = current->ble;
    out->close = current->close;
    snprintf(out->line, sizeof(out->line), "%s", current->text);
    return true;
}
