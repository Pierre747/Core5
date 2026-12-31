#include "meshcore_text_prompt.h"
#include "app/meshcore_i18n.h"
#include "meshcore_field.h"
#include "meshcore_keyboard.h"
#include "meshcore_overlay.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    lv_obj_t *scrim, *panel, *title, *field, *note, *save, *cancel, *extra, *keyboard;
    meshcore_text_prompt_done_t done;
    void *user_data;
    size_t max_bytes;
    bool compact, allow_empty, answered;
    char initial[MESHCORE_TEXT_PROMPT_MAX + 1];
} prompt_t;

static lv_obj_t *current; /* the prompt shown (its scrim) */

static prompt_t *state(lv_obj_t *scrim) { return scrim ? lv_obj_get_user_data(scrim) : NULL; }

static lv_obj_t *box(lv_obj_t *parent, bool clickable)
{
    lv_obj_t *obj = lv_obj_create(parent);
    if (obj == NULL)
        return NULL;
    meshcore_ui_surface(obj);
    lv_obj_set_clickable(obj, clickable);
    lv_obj_set_scroll_on_focus(obj, false);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, value != NULL ? value : "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, bool primary, bool compact)
{
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? label(b, text, meshcore_typography_controls(), primary ? 0xFFFFFF : 0xE0CDFC) : NULL;
    if (l == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, compact ? 36 : 46);
    lv_obj_set_style_pad_hor(b, compact ? 8 : 20, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0x9A6BE8 : 0x4A3A66), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x5B31A8 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x7A48D0 : 0x3B2368), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_obj_center(l);
    return b;
}

/* Spaces off both ends; whole UTF-8 characters within max bytes. */
static void trimmed(const char *in, size_t max, char *out)
{
    while (*in == ' ')
        ++in;
    size_t n = strlen(in);
    while (n > 0 && in[n - 1] == ' ')
        --n;
    if (n > max) {
        n = max;
        while (n > 0 && ((unsigned char)in[n] & 0xC0U) == 0x80U) /* not inside a character */
            --n;
    }
    memcpy(out, in, n);
    out[n] = '\0';
}

static void place(prompt_t *s)
{
    bool typing = meshcore_keyboard_shown(s->keyboard);
    if (typing && !meshcore_keyboard_docked(s->keyboard)) { /* compact: inside the scrim, at its bottom */
        lv_obj_set_width(s->keyboard, lv_pct(100));
        lv_obj_align(s->keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    }
    lv_obj_align(s->panel, typing ? LV_ALIGN_TOP_MID : LV_ALIGN_CENTER, 0, typing ? (s->compact ? 4 : 12) : 0);
}

static void show_keyboard(prompt_t *s, bool shown)
{
    if (shown) {
        meshcore_keyboard_show(s->keyboard, true);
        lv_keyboard_set_textarea(s->keyboard, s->field);
        meshcore_keyboard_set_target(s->keyboard, s->field);
        meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_TEXT);
        lv_obj_move_foreground(s->keyboard);
    } else {
        meshcore_keyboard_show(s->keyboard, false);
        lv_keyboard_set_textarea(s->keyboard, NULL);
        meshcore_keyboard_set_target(s->keyboard, NULL);
        lv_obj_remove_state(s->field, LV_STATE_FOCUSED);
    }
    place(s);
}

static void refresh(prompt_t *s)
{
    char text[MESHCORE_TEXT_PROMPT_MAX + 1];
    trimmed(lv_textarea_get_text(s->field), s->max_bytes, text);
    lv_obj_set_state(s->save, LV_STATE_DISABLED, !s->allow_empty && text[0] == '\0');
}

/* Answers once: done first (it may open another prompt), then the prompt
 * goes, deleted outside the event that answered. */
static void answer(prompt_t *s, meshcore_text_prompt_answer_t kind)
{
    if (s == NULL || s->answered)
        return;
    char text[MESHCORE_TEXT_PROMPT_MAX + 1] = "";
    if (kind == MESHCORE_TEXT_PROMPT_SAVED) {
        trimmed(lv_textarea_get_text(s->field), s->max_bytes, text);
        if (!s->allow_empty && text[0] == '\0')
            return;
    }
    s->answered = true;
    if (current == s->scrim)
        current = NULL;
    show_keyboard(s, false);
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
    if (s->done != NULL)
        s->done(kind, text, s->user_data);
    lv_obj_delete_async(s->scrim);
}

static void save_clicked(lv_event_t *e) { answer(lv_event_get_user_data(e), MESHCORE_TEXT_PROMPT_SAVED); }
static void cancel_clicked(lv_event_t *e) { answer(lv_event_get_user_data(e), MESHCORE_TEXT_PROMPT_CANCELLED); }
static void extra_clicked(lv_event_t *e) { answer(lv_event_get_user_data(e), MESHCORE_TEXT_PROMPT_EXTRA); }

static void scrim_clicked(lv_event_t *e)
{
    prompt_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) == s->scrim)
        meshcore_overlay_request_close(s->scrim);
}

static void field_event(lv_event_t *e)
{
    prompt_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        show_keyboard(s, true);
    } else if (code == LV_EVENT_INSERT) { /* refuse what would not fit */
        const char *added = lv_event_get_param(e);
        if (added != NULL && strlen(lv_textarea_get_text(s->field)) + strlen(added) > s->max_bytes)
            lv_textarea_set_insert_replace(s->field, "");
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        refresh(s);
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    (void)keyboard;
    prompt_t *s = user_data;
    if (action == MESHCORE_KEYBOARD_HIDE)
        show_keyboard(s, false);
    else
        answer(s, MESHCORE_TEXT_PROMPT_SAVED);
}

static void deleted(lv_event_t *e)
{
    lv_obj_t *scrim = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != scrim)
        return;
    prompt_t *s = lv_obj_get_user_data(scrim);
    lv_obj_set_user_data(scrim, NULL);
    if (current == scrim)
        current = NULL;
    lv_free(s);
}

static void close_overlay(void *user) { answer(state(user), MESHCORE_TEXT_PROMPT_CANCELLED); }
static bool unsaved(void *user)
{
    prompt_t *s = state(user);
    return s != NULL && !s->answered && strcmp(lv_textarea_get_text(s->field), s->initial) != 0;
}
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, unsaved};

lv_obj_t *meshcore_text_prompt_open(lv_obj_t *parent, bool compact, const meshcore_text_prompt_t *p,
                                    meshcore_text_prompt_done_t done, void *user_data)
{
    if (parent == NULL || p == NULL || p->max_bytes == 0 || p->max_bytes > MESHCORE_TEXT_PROMPT_MAX)
        return NULL;
    meshcore_text_prompt_cancel();
    prompt_t *s = lv_zalloc(sizeof(*s));
    lv_obj_t *scrim = s ? box(parent, true) : NULL;
    if (scrim == NULL) {
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(scrim, s);
    if (lv_obj_add_event_cb(scrim, deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(scrim, NULL);
        lv_free(s);
        lv_obj_delete(scrim);
        return NULL;
    }
    s->scrim = scrim;
    s->compact = compact;
    s->done = done;
    s->user_data = user_data;
    s->max_bytes = p->max_bytes;
    s->allow_empty = p->allow_empty;
    trimmed(p->text != NULL ? p->text : "", p->max_bytes, s->initial);
    bool c = compact;
    lv_obj_set_floating(scrim, true);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(scrim, 0, 0);
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 165, 0);
    if (lv_obj_add_event_cb(scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;

    s->panel = box(scrim, true);
    if (s->panel == NULL)
        goto fail;
    lv_obj_set_size(s->panel, c ? lv_pct(96) : 620, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 10 : 20, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 6 : 12, 0);
    lv_obj_set_style_radius(s->panel, 14, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, 250, 0);
    meshcore_ui_shadow(s->panel, 30, 0);
    lv_obj_set_style_shadow_color(s->panel, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(s->panel, 160, 0);

    s->title = label(s->panel, p->title, meshcore_typography_controls(), 0xE2CCFF);
    s->field = s->title ? lv_textarea_create(s->panel) : NULL;
    if (s->field == NULL)
        goto fail;
    lv_label_set_long_mode(s->title, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->title, lv_pct(100));
    lv_obj_set_style_text_letter_space(s->title, c ? 0 : 2, 0);
    lv_textarea_set_one_line(s->field, true);
    lv_obj_set_size(s->field, lv_pct(100), c ? 34 : 46);
    lv_obj_set_scroll_on_focus(s->field, false);
    lv_obj_set_style_text_font(s->field, meshcore_typography_body(), 0); /* emoji too */
    lv_obj_set_style_text_color(s->field, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0x7F7598), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(s->field, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(s->field, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(s->field, 1, 0);
    lv_obj_set_style_radius(s->field, 10, 0);
    lv_obj_set_style_pad_hor(s->field, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(s->field, c ? 4 : 8, 0);
    meshcore_ui_text_cursor(s->field);
    if (!meshcore_field_setup(s->field, false) || lv_obj_add_event_cb(s->field, field_event, LV_EVENT_ALL, s) == NULL)
        goto fail;
    lv_textarea_set_text(s->field, s->initial);
    if (p->placeholder != NULL)
        lv_textarea_set_placeholder_text(s->field, p->placeholder);

    s->note = label(s->panel, p->note, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9D96B3);
    lv_obj_t *row = s->note ? box(s->panel, false) : NULL;
    if (row == NULL)
        goto fail;
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->note, lv_pct(100));
    lv_obj_set_hidden(s->note, p->note == NULL || p->note[0] == '\0');
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, c ? 6 : 10, 0);
    lv_obj_set_style_pad_row(row, 6, 0);
    if (p->extra != NULL) {
        s->extra = button(row, p->extra, false, c);
        if (s->extra == NULL || lv_obj_add_event_cb(s->extra, extra_clicked, LV_EVENT_CLICKED, s) == NULL)
            goto fail;
    }
    s->cancel = button(row, _("CANCEL"), false, c);
    s->save = s->cancel ? button(row, p->save != NULL ? p->save : _("SAVE"), true, c) : NULL;
    if (s->save == NULL || lv_obj_add_event_cb(s->cancel, cancel_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(s->save, save_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;

    s->keyboard = meshcore_keyboard_create(scrim, c, keyboard_action, s);
    if (s->keyboard == NULL)
        goto fail;
    lv_obj_set_floating(s->keyboard, true);
    refresh(s);
    current = scrim;
    lv_obj_move_foreground(scrim);
    meshcore_overlay_shown(scrim, &overlay_ops, scrim);
    show_keyboard(s, true); /* ready to type */
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the text prompt");
    lv_obj_delete(scrim); /* frees s */
    return NULL;
}

lv_obj_t *meshcore_text_prompt_current(void) { return current; }

void meshcore_text_prompt_cancel(void)
{
    if (current != NULL)
        answer(state(current), MESHCORE_TEXT_PROMPT_CANCELLED);
}

bool meshcore_text_prompt_snapshot(meshcore_text_prompt_snapshot_t *out)
{
    prompt_t *s = state(current);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->field = s->field;
    out->save = s->save;
    out->cancel = s->cancel;
    out->extra = s->extra;
    out->keyboard = meshcore_keyboard_shown(s->keyboard);
    snprintf(out->title, sizeof(out->title), "%s", lv_label_get_text(s->title));
    return true;
}
