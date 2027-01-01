#include "meshcore_quick_replies_view.h"
#include "app/meshcore_i18n.h"
#include "meshcore_form.h"
#include "meshcore_text_prompt.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define CONFIRM_MS 4000U

typedef struct {
    lv_obj_t *section, *list, *add, *examples, *workspace;
    lv_obj_t *text[MESHCORE_QUICK_REPLIES_MAX], *up[MESHCORE_QUICK_REPLIES_MAX], *remove[MESHCORE_QUICK_REPLIES_MAX];
    lv_timer_t *rebuild; /* one-shot, only while pending: rows are rebuilt outside their buttons' events */
    uint32_t generation, examples_at;
    unsigned int rows;
    int editing; /* index being changed, -1: a new one */
    bool compact, prompting;
} view_t;

static view_t *state(lv_obj_t *view) { return view != NULL ? lv_obj_get_user_data(view) : NULL; }

static void rebuild_now(lv_timer_t *t);

static void later(view_t *v)
{
    if (v->rebuild != NULL)
        return;
    v->rebuild = lv_timer_create(rebuild_now, 0, v);
    if (v->rebuild != NULL)
        lv_timer_set_repeat_count(v->rebuild, 1); /* deleted by LVGL once run */
}

static void prompt_done(meshcore_text_prompt_answer_t answer, const char *text, void *user_data)
{
    view_t *v = user_data;
    if (!v->prompting)
        return;
    v->prompting = false;
    if (answer != MESHCORE_TEXT_PROMPT_SAVED || text[0] == '\0')
        return;
    if (v->editing < 0)
        (void)meshcore_quick_replies_add(text);
    else
        (void)meshcore_quick_replies_set((size_t)v->editing, text);
    later(v);
}

static void prompt(view_t *v, int index)
{
    const char *now = index >= 0 ? meshcore_quick_replies_at((size_t)index) : NULL;
    meshcore_text_prompt_t p = {
        .title = index >= 0 ? _("QUICK REPLY") : _("NEW QUICK REPLY"),
        .note = _("Offered by the button beside the message field. You can still change it before sending."),
        .text = now,
        .placeholder = _("Hello everyone"),
        .max_bytes = MESHCORE_QUICK_REPLY_BYTES,
    };
    v->editing = index;
    v->prompting = true;
    if (meshcore_text_prompt_open(v->workspace, v->compact, &p, prompt_done, v) == NULL)
        v->prompting = false;
}

static int index_of(lv_obj_t *const *objects, lv_obj_t *target)
{
    for (int i = 0; i < (int)MESHCORE_QUICK_REPLIES_MAX; ++i)
        if (objects[i] == target)
            return i;
    return -1;
}

static void text_clicked(lv_event_t *e)
{
    view_t *v = lv_event_get_user_data(e);
    int i = index_of(v->text, lv_event_get_current_target(e));
    if (i >= 0)
        prompt(v, i);
}

static void up_clicked(lv_event_t *e)
{
    view_t *v = lv_event_get_user_data(e);
    int i = index_of(v->up, lv_event_get_current_target(e));
    if (i > 0 && meshcore_quick_replies_move((size_t)i, true))
        later(v);
}

static void remove_clicked(lv_event_t *e)
{
    view_t *v = lv_event_get_user_data(e);
    int i = index_of(v->remove, lv_event_get_current_target(e));
    if (i >= 0 && meshcore_quick_replies_remove((size_t)i))
        later(v);
}

static void add_clicked(lv_event_t *e) { prompt(lv_event_get_user_data(e), -1); }

static void examples_clicked(lv_event_t *e)
{
    view_t *v = lv_event_get_user_data(e);
    if (!meshcore_form_armed(v->examples_at, CONFIRM_MS)) {
        v->examples_at = meshcore_form_arm();
        meshcore_form_set_button(v->examples, _("CONFIRM"));
        return;
    }
    v->examples_at = 0;
    meshcore_quick_replies_reset();
    later(v);
}

static void build(view_t *v)
{
    lv_obj_clean(v->list);
    memset(v->text, 0, sizeof(v->text));
    memset(v->up, 0, sizeof(v->up));
    memset(v->remove, 0, sizeof(v->remove));
    v->rows = 0;
    bool c = v->compact;
    for (size_t i = 0; i < meshcore_quick_replies_count(); ++i) {
        lv_obj_t *row = lv_obj_create(v->list);
        if (row == NULL)
            break;
        meshcore_ui_surface(row);
        lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, c ? 4 : 8, 0);
        lv_obj_t *t = lv_obj_create(row);
        lv_obj_t *l = t != NULL ? lv_label_create(t) : NULL;
        lv_obj_t *up = l != NULL ? meshcore_form_button(row, LV_SYMBOL_UP, false, c, up_clicked, v) : NULL;
        lv_obj_t *rm = up != NULL ? meshcore_form_button(row, LV_SYMBOL_TRASH, false, c, remove_clicked, v) : NULL;
        if (rm == NULL || lv_obj_add_event_cb(t, text_clicked, LV_EVENT_CLICKED, v) == NULL)
            break;
        meshcore_ui_surface(t);
        lv_obj_set_clickable(t, true);
        lv_obj_set_height(t, c ? 28 : 40);
        lv_obj_set_width(t, 0);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_style_pad_hor(t, c ? 6 : 12, 0);
        lv_obj_set_style_radius(t, 9, 0);
        lv_obj_set_style_border_width(t, 1, 0);
        lv_obj_set_style_border_color(t, lv_color_hex(0x4A3A66), 0);
        lv_obj_set_style_bg_color(t, lv_color_hex(0x140E22), 0);
        lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(t, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
        lv_label_set_text(l, meshcore_quick_replies_at(i));
        lv_obj_set_style_text_font(l, c ? meshcore_typography_micro() : meshcore_typography_body(), 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0xEFE6FF), 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(l, lv_pct(100));
        lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, 0)));
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_state(up, LV_STATE_DISABLED, i == 0);
        v->text[i] = t;
        v->up[i] = up;
        v->remove[i] = rm;
        ++v->rows;
    }
    lv_obj_set_state(v->add, LV_STATE_DISABLED, meshcore_quick_replies_count() >= MESHCORE_QUICK_REPLIES_MAX);
    lv_obj_set_state(v->examples, LV_STATE_DISABLED, !meshcore_quick_replies_custom());
    meshcore_form_set_button(v->examples, _("EXAMPLES"));
    v->examples_at = 0;
    v->generation = meshcore_quick_replies_generation();
}

static void rebuild_now(lv_timer_t *t)
{
    view_t *v = lv_timer_get_user_data(t);
    v->rebuild = NULL;
    build(v);
}

static void deleted(lv_event_t *e)
{
    lv_obj_t *section = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != section)
        return;
    view_t *v = lv_obj_get_user_data(section);
    lv_obj_set_user_data(section, NULL);
    if (v == NULL)
        return;
    if (v->prompting)
        meshcore_text_prompt_cancel(); /* its answer would come to a freed view */
    if (v->rebuild != NULL)
        lv_timer_delete(v->rebuild);
    lv_free(v);
}

lv_obj_t *meshcore_quick_replies_view_create(lv_obj_t *column, lv_obj_t *workspace, bool compact)
{
    view_t *v = lv_zalloc(sizeof(*v));
    lv_obj_t *section = v != NULL ? meshcore_form_section(column, _("Quick replies"), compact) : NULL;
    if (section == NULL) {
        lv_free(v);
        return NULL;
    }
    lv_obj_set_user_data(section, v);
    if (lv_obj_add_event_cb(section, deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(section, NULL);
        lv_free(v);
        lv_obj_delete(section);
        return NULL;
    }
    v->section = section;
    v->workspace = workspace != NULL ? workspace : lv_obj_get_screen(column);
    v->compact = compact;
    lv_obj_t *note = meshcore_form_text(section,
                                              _("Up to 10 sentences, offered by the button beside the message field. "
                                                "Touch one to change it. Kept with or without a microSD."),
                                        true, 0x81758E, true, compact);
    v->list = note != NULL ? lv_obj_create(section) : NULL;
    lv_obj_t *buttons = v->list != NULL ? meshcore_form_row(section, compact) : NULL;
    v->add = buttons != NULL ? meshcore_form_button(buttons, _("ADD"), true, compact, add_clicked, v) : NULL;
    v->examples = v->add != NULL ? meshcore_form_button(buttons, _("EXAMPLES"), false, compact, examples_clicked, v) : NULL;
    if (v->examples == NULL) {
        LV_LOG_ERROR("Cannot build the quick replies");
        lv_obj_delete(section); /* frees v */
        return NULL;
    }
    meshcore_ui_surface(v->list);
    lv_obj_set_size(v->list, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(v->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(v->list, compact ? 3 : 6, 0);
    build(v);
    return section;
}

void meshcore_quick_replies_view_update(lv_obj_t *view)
{
    view_t *v = state(view);
    if (v == NULL)
        return;
    if (v->generation != meshcore_quick_replies_generation())
        later(v);
    if (v->examples_at != 0 && !meshcore_form_armed(v->examples_at, CONFIRM_MS)) {
        v->examples_at = 0;
        meshcore_form_set_button(v->examples, _("EXAMPLES"));
    }
}

bool meshcore_quick_replies_view_snapshot(lv_obj_t *view, meshcore_quick_replies_view_snapshot_t *out)
{
    view_t *v = state(view);
    if (v == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->rows = v->rows;
    memcpy(out->text, v->text, sizeof(out->text));
    memcpy(out->up, v->up, sizeof(out->up));
    memcpy(out->remove, v->remove, sizeof(out->remove));
    out->add = v->add;
    out->examples = v->examples;
    return true;
}
