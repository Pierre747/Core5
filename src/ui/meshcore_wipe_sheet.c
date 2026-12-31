#include "meshcore_wipe_sheet.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_quick_replies.h"
#include "app/meshcore_seen.h"
#include "app/meshcore_trace.h"
#include "app/meshcore_wipe.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define TICK_MS 200U
#define RADIO_WAIT_MS 20000U /* 500 contacts at most, one command each */
#define RESTART_AFTER_MS 2000U
#define DANGER 0xFF5A6EU

typedef struct {
    lv_obj_t *sheet, *title, *text, *status, *buttons, *erase, *cancel, *close;
    lv_timer_t *timer;
    meshcore_wipe_sheet_step_t step;
    uint32_t step_at;
    bool files_ok, restarting;
    char status_text[200];
} sheet_t;

static meshcore_model_t *bound_model;
static sheet_t *current;
static meshcore_wipe_job_t job;
static bool job_ready;

void meshcore_wipe_sheet_bind_model(meshcore_model_t *model) { bound_model = model; }

lv_obj_t *meshcore_wipe_sheet_current(void) { return current != NULL ? current->sheet : NULL; }

static void set_status(sheet_t *s, const char *text)
{
    snprintf(s->status_text, sizeof(s->status_text), "%s", text);
    meshcore_form_set(s->status, s->status_text);
}

static void sheet_deleted(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->timer != NULL)
        lv_timer_delete(s->timer);
    if (current == s)
        current = NULL;
    lv_free(s);
}

static void close_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->step == MESHCORE_WIPE_SHEET_ASK || s->step == MESHCORE_WIPE_SHEET_DONE)
        lv_obj_delete_async(s->sheet); /* called from one of its buttons */
}

static bool radio_busy(void)
{
    meshcore_action_state_t st = meshcore_model_purge_state(bound_model);
    return st == MESHCORE_ACTION_QUEUED || st == MESHCORE_ACTION_RUNNING;
}

static void start_files(sheet_t *s)
{
    s->step = MESHCORE_WIPE_SHEET_FILES;
    s->step_at = lv_tick_get();
    set_status(s, _("Erasing the files…"));
    meshcore_seen_reset(); /* nodes heard: forgotten, and no longer written */
    meshcore_seen_set_storage(NULL);
    meshcore_model_clear_aliases(bound_model); /* 0.9.44: names given by the user (their file is removed too) */
    meshcore_quick_replies_forget();
    meshcore_model_clear_details(bound_model); /* 0.9.49: what was learned of the nodes (nodes.txt goes too) */
    const char *roots[MESHCORE_WIPE_ROOTS] = {meshcore_device_storage(), meshcore_device_wipe_prepare()};
    if (roots[1] != NULL && roots[0] != NULL && strcmp(roots[0], roots[1]) == 0)
        roots[1] = NULL;
    if (!job_ready)
        job_ready = meshcore_wipe_job_init(&job);
    if (!job_ready || !meshcore_wipe_job_start(&job, roots, MESHCORE_WIPE_ROOTS)) {
        meshcore_notice("wipe", "files: the wipe could not start");
        s->files_ok = false;
        s->step = MESHCORE_WIPE_SHEET_DONE;
    }
}

static void finish(sheet_t *s)
{
    s->step = MESHCORE_WIPE_SHEET_DONE;
    s->step_at = lv_tick_get();
    meshcore_notice("wipe", "done: %s", s->files_ok ? "everything erased" : "some files could not be erased");
    bool restart = meshcore_device_can_restart();
    char text[200];
    snprintf(text, sizeof(text), "%s %s", s->files_ok ? _("Erased.") : _("Erased, but some files could not be removed."),
             restart ? _("CORE5 restarts.") : "");
    set_status(s, text);
    lv_obj_set_hidden(s->close, restart);
}

static void tick(lv_timer_t *timer)
{
    sheet_t *s = lv_timer_get_user_data(timer);
    switch (s->step) {
    case MESHCORE_WIPE_SHEET_RADIO:
        if (radio_busy() && lv_tick_elaps(s->step_at) < RADIO_WAIT_MS)
            return;
        meshcore_notice("wipe", "radio: %s", radio_busy() ? "no answer in time, going on"
                        : meshcore_model_purge_state(bound_model) == MESHCORE_ACTION_FAILED ? "some contacts not removed"
                                                                                             : "contacts removed");
        start_files(s);
        if (s->step == MESHCORE_WIPE_SHEET_DONE)
            finish(s);
        break;
    case MESHCORE_WIPE_SHEET_FILES: {
        bool ok = false;
        if (meshcore_wipe_job_state(&job, &ok) != MESHCORE_WIPE_DONE)
            return;
        s->files_ok = ok;
        finish(s);
        break;
    }
    case MESHCORE_WIPE_SHEET_DONE:
        if (!s->restarting && meshcore_device_can_restart() && lv_tick_elaps(s->step_at) >= RESTART_AFTER_MS) {
            s->restarting = true;
            meshcore_device_restart("emergency wipe done");
        }
        break;
    default:
        break;
    }
}

static void erase_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->step != MESHCORE_WIPE_SHEET_ASK)
        return;
    meshcore_notice("wipe", "emergency wipe asked");
    lv_obj_set_hidden(s->buttons, true);
    meshcore_form_set(s->title, _("ERASING"));
    s->step_at = lv_tick_get();
    if (bound_model != NULL && meshcore_model_request_wipe(bound_model)) {
        s->step = MESHCORE_WIPE_SHEET_RADIO;
        set_status(s, _("Removing the contacts and repeaters from the radio module…"));
    } else {
        start_files(s);
        if (s->step == MESHCORE_WIPE_SHEET_DONE)
            finish(s);
    }
}

lv_obj_t *meshcore_wipe_sheet_open(bool compact)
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
    lv_obj_set_style_bg_color(sheet, lv_color_hex(0x0A0306), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_clickable(sheet, true); /* nothing under it takes the touches */
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(sheet, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(sheet, c ? 12 : 40, 0);
    lv_obj_set_style_pad_row(sheet, c ? 8 : 18, 0);
    s->title = meshcore_form_text(sheet, _("ERASE EVERYTHING?"), false, DANGER, false, c);
    s->text = meshcore_form_text(sheet,
                                 _("Messages and history, the contacts and repeaters of the radio module, the positions heard, the Wi-Fi "
                                   "passwords, the map keys, the backups, the logs and the map cache. The settings, the PIN code, "
                                   "the language packs and the permanent maps stay. It cannot be undone."),
                                 false, 0xE6DCF7, true, c);
    s->status = meshcore_form_text(sheet, "", false, 0xFFB3BE, true, c);
    s->buttons = meshcore_form_row(sheet, c);
    if (s->title == NULL || s->text == NULL || s->status == NULL || s->buttons == NULL ||
        (s->cancel = meshcore_form_button(s->buttons, _("CANCEL"), false, c, close_clicked, s)) == NULL ||
        (s->erase = meshcore_form_button(s->buttons, _("ERASE"), true, c, erase_clicked, s)) == NULL ||
        (s->close = meshcore_form_button(sheet, _("CLOSE"), false, c, close_clicked, s)) == NULL ||
        (s->timer = lv_timer_create(tick, TICK_MS, s)) == NULL) {
        lv_obj_delete(sheet); /* frees s */
        return NULL;
    }
    lv_obj_set_width(s->text, lv_pct(c ? 100 : 70));
    lv_obj_set_style_text_align(s->text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_align(s->status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(s->buttons, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(s->buttons, c ? 8 : 24, 0);
    lv_obj_set_width(s->status, lv_pct(c ? 100 : 70));
    lv_obj_set_style_text_font(s->title, meshcore_typography_section(), 0);
    lv_obj_set_style_border_color(s->erase, lv_color_hex(DANGER), 0);
    lv_obj_set_style_bg_color(s->erase, lv_color_hex(0x5A1422), 0);
    lv_obj_set_style_bg_color(s->erase, lv_color_hex(0x8A1E33), LV_STATE_PRESSED);
    lv_obj_set_hidden(s->close, true);
    s->step = MESHCORE_WIPE_SHEET_ASK;
    return sheet;
}

bool meshcore_wipe_sheet_snapshot(meshcore_wipe_sheet_snapshot_t *out)
{
    if (out == NULL || current == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->step = current->step;
    out->erase = current->erase;
    out->cancel = current->cancel;
    out->close = current->close;
    out->files_ok = current->files_ok;
    snprintf(out->status, sizeof(out->status), "%s", current->status_text);
    return true;
}
