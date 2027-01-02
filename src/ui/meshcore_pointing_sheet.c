#include "meshcore_pointing_sheet.h"
#include "app/meshcore_i18n.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_overlay.h"
#include "meshcore_theme.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>

#define TICK_MS 250U
#define BARS MESHCORE_POINTING_SAMPLES

static const uint32_t level_color[MESHCORE_POINTING_LEVELS] = {0xFF8FB5, 0xFFB36B, 0xF5D76E, 0x9BE7A0, 0x5FE3A1};

typedef struct {
    lv_obj_t *workspace, *scrim, *panel, *title, *close;
    lv_obj_t *up_value, *up_best, *down_value, *down_best, *rssi, *status;
    lv_obj_t *chart, *bar[BARS];
    lv_obj_t *beep_button, *beep_label, *again;
    lv_timer_t *timer;
    meshcore_model_t *model; /* borrowed */
    meshcore_pointing_t pointing;
    bool compact, beep;
    unsigned int beeps, drawn;
} sheet_t;

static sheet_t *state(lv_obj_t *sheet) { return sheet ? lv_obj_get_user_data(sheet) : NULL; }

static lv_obj_t *text(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    if (label == NULL)
        return NULL;
    lv_label_set_text(label, value);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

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

static lv_obj_t *button(sheet_t *s, lv_obj_t *parent, const char *label, lv_obj_t **word, lv_event_cb_t cb)
{
    bool c = s->compact;
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, meshcore_typography_controls(), 0xF0E8FF) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, c ? 34 : 46);
    lv_obj_set_style_pad_hor(b, c ? 8 : 18, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0x6F55A0), 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0xC99AFF), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1B1230), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2A1C44), LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_center(l);
    if (word != NULL)
        *word = l;
    return b;
}

/* Quarter dB to "9,5 dB", the sign a real minus. */
static void db_text(int q, char *out, size_t size)
{
    int a = (q < 0 ? -q : q) * 10 / 4;
    snprintf(out, size, "%s%d%c%d dB", q < 0 ? "−" : "", a / 10, meshcore_i18n_decimal(), a % 10);
}

static const char *failure_text(meshcore_trace_failure_t f)
{
    switch (f) {
    case MESHCORE_TRACE_FAIL_NO_ROUTE:
        return _("No route to this repeater yet: wait for its advert (or send yours), then it starts again.");
    case MESHCORE_TRACE_FAIL_NO_RADIO: return _("No radio module.");
    case MESHCORE_TRACE_FAIL_DIRECT: return _("Not a repeater: nothing to measure.");
    default: return _("No answer this time: turn back a little, or wait for the next measure.");
    }
}

static void draw(sheet_t *s)
{
    const meshcore_pointing_t *p = &s->pointing;
    const meshcore_pointing_sample_t *last = meshcore_pointing_last(p);
    char a[32], b[32], line[160];
    /* The last answer, coloured by its own direction's level. */
    const meshcore_pointing_sample_t *ok = NULL;
    for (unsigned int i = p->count; i-- > 0 && ok == NULL;)
        if (p->samples[i].ok)
            ok = &p->samples[i];
    if (ok != NULL) {
        db_text(ok->up_q, a, sizeof(a));
        db_text(ok->down_q, b, sizeof(b));
    } else {
        snprintf(a, sizeof(a), "— dB");
        snprintf(b, sizeof(b), "— dB");
    }
    meshcore_form_set(s->up_value, a);
    meshcore_form_set(s->down_value, b);
    lv_obj_set_style_text_color(
        s->up_value, lv_color_hex(ok ? level_color[meshcore_pointing_level(ok->up_q, ok->up_q)] : 0x9D96B3), 0);
    lv_obj_set_style_text_color(
        s->down_value, lv_color_hex(ok ? level_color[meshcore_pointing_level(ok->down_q, ok->down_q)] : 0x9D96B3), 0);
    if (p->has_best) {
        db_text(p->best_up_q, a, sizeof(a));
        db_text(p->best_down_q, b, sizeof(b));
        snprintf(line, sizeof(line), _("best %s"), a);
        meshcore_form_set(s->up_best, line);
        snprintf(line, sizeof(line), _("best %s"), b);
        meshcore_form_set(s->down_best, line);
    } else {
        meshcore_form_set(s->up_best, "");
        meshcore_form_set(s->down_best, "");
    }
    lv_obj_set_hidden(s->up_best, !p->has_best);
    lv_obj_set_hidden(s->down_best, !p->has_best);
    if (ok != NULL && ok->has_rssi)
        snprintf(a, sizeof(a), "%d dBm", (int)ok->rssi_dbm);
    else
        snprintf(a, sizeof(a), "—");
    snprintf(line, sizeof(line), _("Signal of the answer: %s • measures: %u sent, %u answered"), a, p->sent,
             p->answered);
    meshcore_form_set(s->rssi, line);
    /* Status: measuring, or why the last one failed. */
    bool linked = s->model != NULL && meshcore_model_link(s->model) == MESHCORE_LINK_CONNECTED;
    const char *status = !linked                  ? _("No radio module.")
                         : last != NULL && !last->ok ? failure_text(last->failure)
                         : p->waiting             ? _("Measuring…")
                                                  : _("Next measure in a moment: turn the antenna a little.");
    meshcore_form_set(s->status, status);
    lv_obj_set_style_text_color(s->status, lv_color_hex(last != NULL && !last->ok ? 0xFF8FB5 : 0xC9A8FF), 0);
    /* The bars: the weaker direction of each measure, oldest at left. */
    if (s->drawn != p->sent + p->count * 1000U) {
        s->drawn = p->sent + p->count * 1000U;
        int32_t h = lv_obj_get_content_height(s->chart);
        if (h < 10)
            h = s->compact ? 50 : 80;
        for (unsigned int i = 0; i < BARS; ++i) {
            bool shown = i < p->count;
            lv_obj_set_hidden(s->bar[i], !shown);
            if (!shown)
                continue;
            const meshcore_pointing_sample_t *x = &p->samples[i];
            int q = x->up_q < x->down_q ? x->up_q : x->down_q;
            /* −20 dB .. +15 dB across the height; a failed measure is a low grey stub. */
            int32_t bh = x->ok ? (int32_t)((q + 80) * h / 140) : 4;
            if (bh < 4)
                bh = 4;
            if (bh > h)
                bh = h;
            lv_obj_set_height(s->bar[i], bh);
            lv_obj_set_style_bg_color(s->bar[i],
                                      lv_color_hex(x->ok ? level_color[meshcore_pointing_level(x->up_q, x->down_q)]
                                                         : 0x4A4060),
                                      0);
        }
    }
    meshcore_form_set(s->beep_label, s->beep ? _(LV_SYMBOL_OK "  BEEP") : _("BEEP"));
    lv_obj_set_state(s->beep_button, LV_STATE_CHECKED, s->beep);
}

void meshcore_pointing_sheet_update(lv_obj_t *sheet, uint32_t now_ms)
{
    sheet_t *s = state(sheet);
    if (s == NULL || lv_obj_is_hidden(sheet) || s->model == NULL)
        return;
    if (meshcore_pointing_step(&s->pointing, s->model, now_ms)) {
        const meshcore_pointing_sample_t *last = meshcore_pointing_last(&s->pointing);
        if (s->beep && last != NULL && last->ok) {
            ++s->beeps;
            (void)meshcore_device_play(
                (meshcore_sound_t)(MESHCORE_SOUND_POINT_0 + meshcore_pointing_level(last->up_q, last->down_q)), true);
        }
    }
    draw(s);
}

static void tick(lv_timer_t *t) { meshcore_pointing_sheet_update(lv_timer_get_user_data(t), lv_tick_get()); }

static void close_clicked(lv_event_t *e) { meshcore_pointing_sheet_close(((sheet_t *)lv_event_get_user_data(e))->scrim); }

static void beep_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    s->beep = !s->beep;
    draw(s);
}

static void again_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    bool waiting = s->pointing.waiting;
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    memcpy(key, s->pointing.key, sizeof(key));
    meshcore_pointing_start(&s->pointing, key, lv_tick_get());
    s->pointing.waiting = waiting; /* one on its way still ends here */
    s->drawn = UINT32_MAX;
    draw(s);
}

static void scrim_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        meshcore_overlay_request_close(lv_event_get_current_target(e));
}

static void sheet_deleted(lv_event_t *e)
{
    lv_obj_t *scrim = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != scrim)
        return;
    sheet_t *s = lv_obj_get_user_data(scrim);
    lv_obj_set_user_data(scrim, NULL);
    if (s != NULL) {
        if (s->timer != NULL)
            lv_timer_delete(s->timer);
        lv_free(s);
    }
}

/* One of the two big numbers, with its caption and best. */
static lv_obj_t *reading(sheet_t *s, lv_obj_t *parent, const char *caption, lv_obj_t **value, lv_obj_t **best)
{
    bool c = s->compact;
    lv_obj_t *card = box(parent, false);
    lv_obj_t *cap = card ? text(card, caption, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9D8CBD)
                         : NULL;
    *value = cap ? text(card, "— dB", meshcore_typography_hero(c), 0x9D96B3) : NULL;
    *best = *value ? text(card, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0xCBB8EA) : NULL;
    if (*best == NULL)
        return NULL;
    lv_obj_set_flex_grow(card, 1);
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(card, c ? 6 : 14, 0);
    lv_obj_set_style_pad_row(card, c ? 2 : 6, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0x3A2E55), 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x0B0814), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_text_letter_space(cap, c ? 0 : 2, 0);
    return card;
}

lv_obj_t *meshcore_pointing_sheet_create(lv_obj_t *workspace, bool compact)
{
    if (workspace == NULL)
        return NULL;
    sheet_t *s = lv_zalloc(sizeof(*s));
    lv_obj_t *scrim = s ? box(workspace, true) : NULL;
    if (scrim == NULL) {
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(scrim, s);
    if (lv_obj_add_event_cb(scrim, sheet_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(scrim, NULL);
        lv_free(s);
        lv_obj_delete(scrim);
        return NULL;
    }
    s->workspace = workspace;
    s->scrim = scrim;
    s->compact = compact;
    s->beep = true;
    bool c = compact;
    const lv_font_t *small = c ? meshcore_typography_micro() : meshcore_typography_mono();
    lv_obj_set_floating(scrim, true);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 190, 0);
    s->panel = box(scrim, true);
    if (s->panel == NULL || lv_obj_add_event_cb(scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;
    lv_obj_set_width(s->panel, c ? lv_pct(96) : 820);
    lv_obj_set_height(s->panel, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(s->panel, lv_pct(96), 0);
    lv_obj_center(s->panel);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 10 : 20, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 6 : 12, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    meshcore_ui_shadow(s->panel, 40, 0);
    lv_obj_set_style_shadow_color(s->panel, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->panel, 70, 0);
    meshcore_ui_scroller(s->panel);

    lv_obj_t *head = box(s->panel, false);
    s->title = head ? text(head, "", meshcore_typography_controls(), 0xE2CCFF) : NULL;
    s->close = s->title ? button(s, head, LV_SYMBOL_CLOSE, NULL, close_clicked) : NULL;
    lv_obj_t *note = s->close ? text(s->panel,
                                     _("Turn the antenna slowly, a little at a time, and wait for the next measure "
                                       "(every 3 to 5 s). The higher the beep, the better the link."),
                                     small, 0x9D96B3)
                              : NULL;
    lv_obj_t *cards = note ? box(s->panel, false) : NULL;
    if (cards == NULL || reading(s, cards, _("IT HEARS YOU"), &s->up_value, &s->up_best) == NULL ||
        reading(s, cards, _("YOU HEAR IT"), &s->down_value, &s->down_best) == NULL)
        goto fail;
    lv_obj_set_size(head, lv_pct(100), LV_SIZE_CONTENT);
    lv_label_set_long_mode(s->title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(s->title, lv_pct(85));
    lv_obj_set_style_text_letter_space(s->title, c ? 0 : 2, 0);
    lv_obj_align(s->title, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_align(s->close, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_label_set_long_mode(note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(note, lv_pct(100));
    lv_obj_set_size(cards, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(cards, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(cards, c ? 6 : 14, 0);

    s->rssi = text(s->panel, "", small, 0xCBB8EA);
    s->chart = s->rssi ? box(s->panel, false) : NULL;
    if (s->chart == NULL)
        goto fail;
    lv_label_set_long_mode(s->rssi, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->rssi, lv_pct(100));
    lv_obj_set_size(s->chart, lv_pct(100), c ? 60 : 96);
    lv_obj_set_flex_flow(s->chart, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s->chart, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_all(s->chart, c ? 4 : 8, 0);
    lv_obj_set_style_pad_column(s->chart, c ? 1 : 3, 0);
    lv_obj_set_style_radius(s->chart, 8, 0);
    lv_obj_set_style_border_width(s->chart, 1, 0);
    lv_obj_set_style_border_color(s->chart, lv_color_hex(0x3A2E55), 0);
    lv_obj_set_style_bg_color(s->chart, lv_color_hex(0x07050D), 0);
    lv_obj_set_style_bg_opa(s->chart, LV_OPA_COVER, 0);
    lv_obj_set_scrollbar_mode(s->chart, LV_SCROLLBAR_MODE_OFF);
    for (unsigned int i = 0; i < BARS; ++i) {
        s->bar[i] = box(s->chart, false);
        if (s->bar[i] == NULL)
            goto fail;
        lv_obj_set_size(s->bar[i], c ? 5 : 16, 4);
        lv_obj_set_style_radius(s->bar[i], 2, 0);
        lv_obj_set_style_bg_opa(s->bar[i], LV_OPA_COVER, 0);
        lv_obj_set_hidden(s->bar[i], true);
    }
    lv_obj_t *row = box(s->panel, false);
    s->beep_button = row ? button(s, row, _("BEEP"), &s->beep_label, beep_clicked) : NULL;
    s->again = s->beep_button ? button(s, row, _("START AGAIN"), NULL, again_clicked) : NULL;
    s->status = s->again ? text(s->panel, "", small, 0xC9A8FF) : NULL;
    if (s->status == NULL)
        goto fail;
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(row, c ? 6 : 10, 0);
    lv_obj_set_style_pad_row(row, c ? 6 : 10, 0);
    lv_label_set_long_mode(s->status, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->status, lv_pct(100));
    lv_obj_set_hidden(scrim, true);
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the antenna pointing sheet");
    lv_obj_delete(scrim); /* frees s */
    return NULL;
}

void meshcore_pointing_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    meshcore_pointing_sheet_close(sheet);
    s->model = model;
}

static void close_overlay(void *user) { meshcore_pointing_sheet_close(user); }
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, NULL};

bool meshcore_pointing_sheet_open(lv_obj_t *sheet, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    sheet_t *s = state(sheet);
    const meshcore_node_t *n = s && key && s->model ? meshcore_model_find_node(s->model, key) : NULL;
    if (n == NULL || n->type != MESHCORE_NODE_REPEATER)
        return false;
    if (s->timer == NULL && (s->timer = lv_timer_create(tick, TICK_MS, sheet)) == NULL)
        return false;
    lv_timer_resume(s->timer);
    const char *alias = meshcore_model_alias(s->model, n->key);
    char title[96];
    snprintf(title, sizeof(title), "%s · %s", _("POINT THE ANTENNA"),
             alias ? alias : n->name[0] != '\0' ? n->name : "?");
    meshcore_form_set(s->title, title);
    meshcore_pointing_start(&s->pointing, key, lv_tick_get());
    s->beeps = 0;
    s->drawn = UINT32_MAX;
    lv_obj_set_hidden(sheet, false);
    lv_obj_move_foreground(sheet);
    meshcore_overlay_shown(sheet, &overlay_ops, sheet);
    meshcore_pointing_sheet_update(sheet, lv_tick_get());
    return true;
}

void meshcore_pointing_sheet_close(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    meshcore_pointing_stop(&s->pointing); /* one on its way ends in the model; nothing more asked */
    if (s->timer != NULL)
        lv_timer_pause(s->timer);
    lv_obj_set_hidden(sheet, true);
    meshcore_overlay_hidden(sheet);
}

bool meshcore_pointing_sheet_snapshot(lv_obj_t *sheet, meshcore_pointing_sheet_snapshot_t *out)
{
    sheet_t *s = state(sheet);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->shown = !lv_obj_is_hidden(sheet);
    out->beep = s->beep;
    snprintf(out->title, sizeof(out->title), "%s", lv_label_get_text(s->title));
    snprintf(out->up, sizeof(out->up), "%s", lv_label_get_text(s->up_value));
    snprintf(out->down, sizeof(out->down), "%s", lv_label_get_text(s->down_value));
    snprintf(out->best, sizeof(out->best), "%s | %s", lv_label_get_text(s->up_best), lv_label_get_text(s->down_best));
    snprintf(out->rssi, sizeof(out->rssi), "%s", lv_label_get_text(s->rssi));
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(s->status));
    for (unsigned int i = 0; i < BARS; ++i)
        out->bars += !lv_obj_is_hidden(s->bar[i]);
    out->beeps = s->beeps;
    out->close = s->close;
    out->beep_button = s->beep_button;
    out->again = s->again;
    out->pointing = &s->pointing;
    return true;
}
