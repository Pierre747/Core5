#include "meshcore_battery_view.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_battery_log.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define REFRESH_MS 30000U
#define GAP_S (15 * 60) /* readings further apart: the line breaks */
#define LINE_COLOUR 0xB98CFF
#define CABLE_COLOUR 0x2E5A3A
#define GRID_COLOUR 0x3A2D52

typedef struct {
    lv_obj_t *section, *curve, *now, *left;
    lv_timer_t *timer;
    unsigned int points;
    bool compact;
} view_t;

static view_t *state(lv_obj_t *view) { return view != NULL ? lv_obj_get_user_data(view) : NULL; }

static void hline(lv_layer_t *layer, int32_t x1, int32_t x2, int32_t y)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1;
    d.p1.y = y;
    d.p2.x = x2;
    d.p2.y = y;
    d.color = lv_color_hex(GRID_COLOUR);
    d.width = 1;
    d.dash_width = 4;
    d.dash_gap = 4;
    lv_draw_line(layer, &d);
}

/* The last 24 h: x from now - 24 h (left) to now (right), y from 0 %
 * (bottom) to 100 % (top). */
static void draw_curve(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    view_t *v = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (v == NULL || layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_content_coords(obj, &a);
    int32_t w = lv_area_get_width(&a) - 1, h = lv_area_get_height(&a) - 1;
    if (w < 10 || h < 10)
        return;
    for (int q = 0; q <= 4; ++q) /* 0, 25, 50, 75, 100 % */
        hline(layer, a.x1, a.x2, a.y1 + h * q / 4);
    const meshcore_battery_log_t *log = meshcore_device_battery_log();
    int64_t now = meshcore_device_now();
    size_t n = meshcore_battery_log_count(log);
    v->points = 0;
    if (now == 0 || n == 0)
        return;
    int64_t from = now - MESHCORE_BATTERY_LOG_SPAN_S;
    const meshcore_battery_sample_t *prev = NULL;
    lv_point_t pp = {0, 0};
    for (size_t i = 0; i < n; ++i) {
        const meshcore_battery_sample_t *s = meshcore_battery_log_at(log, i);
        if (s->epoch < from || s->epoch > now)
            continue;
        lv_point_t p = {a.x1 + (int32_t)((s->epoch - from) * w / MESHCORE_BATTERY_LOG_SPAN_S),
                        a.y1 + h - (int32_t)s->level * h / 100};
        if (prev != NULL && s->epoch - prev->epoch <= GAP_S) {
            if (prev->external) { /* on the cable: a band down to 0 % */
                lv_draw_rect_dsc_t r;
                lv_draw_rect_dsc_init(&r);
                r.bg_color = lv_color_hex(CABLE_COLOUR);
                r.bg_opa = LV_OPA_60;
                lv_area_t band = {pp.x, a.y1, p.x > pp.x ? p.x - 1 : p.x, a.y2}; /* no overlap: no stripes */
                lv_draw_rect(layer, &r, &band);
            }
            lv_draw_line_dsc_t d;
            lv_draw_line_dsc_init(&d);
            d.p1.x = pp.x;
            d.p1.y = pp.y;
            d.p2.x = p.x;
            d.p2.y = p.y;
            d.color = lv_color_hex(LINE_COLOUR);
            d.width = v->compact ? 2 : 3;
            d.round_start = d.round_end = 1;
            lv_draw_line(layer, &d);
        }
        prev = s;
        pp = p;
        ++v->points;
    }
}

void meshcore_battery_view_refresh(lv_obj_t *view)
{
    view_t *v = state(view);
    if (v == NULL)
        return;
    const meshcore_battery_log_t *log = meshcore_device_battery_log();
    size_t n = meshcore_battery_log_count(log);
    const meshcore_battery_sample_t *last = n > 0 ? meshcore_battery_log_at(log, n - 1) : NULL;
    int64_t now = meshcore_device_now();
    char text[96], left[96];
    if (last == NULL || now == 0) {
        snprintf(text, sizeof(text), "%s", now == 0 ? _("Waiting for the date (Internet or GPS)") : _("No reading yet"));
        snprintf(left, sizeof(left), "%s", _("The curve starts at the first dated reading, then one every 5 minutes."));
    } else {
        snprintf(text, sizeof(text), _("%u %% • %s"), (unsigned int)last->level,
                 last->charging ? _("charging") : last->external ? _("cable plugged in") : _("on battery"));
        int minutes = meshcore_battery_log_minutes_left(log, now);
        meshcore_battery_log_left_text(minutes, left, sizeof(left));
        if (minutes < 0)
            snprintf(left, sizeof(left), "%s",
                     last->external ? _("Battery life: on the cable") : _("Battery life: 30 min of discharge are needed to estimate it"));
    }
    meshcore_form_set(v->now, text);
    meshcore_form_set(v->left, left);
    lv_obj_invalidate(v->curve);
}

static void tick(lv_timer_t *t)
{
    lv_obj_t *view = lv_timer_get_user_data(t);
    if (lv_obj_is_visible(view))
        meshcore_battery_view_refresh(view);
}

static void view_deleted(lv_event_t *e)
{
    lv_obj_t *view = lv_event_get_current_target(e);
    view_t *v = state(view);
    if (v == NULL)
        return;
    if (v->timer != NULL)
        lv_timer_delete(v->timer);
    lv_obj_set_user_data(view, NULL);
    lv_free(v);
}

lv_obj_t *meshcore_battery_view_create(lv_obj_t *column, bool compact)
{
    lv_obj_t *sec = meshcore_form_section(column, _("Battery"), compact);
    view_t *v = sec != NULL ? lv_zalloc(sizeof(*v)) : NULL;
    if (v == NULL)
        return NULL;
    lv_obj_set_user_data(sec, v);
    if (lv_obj_add_event_cb(sec, view_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(sec, NULL);
        lv_free(v);
        return NULL;
    }
    v->section = sec;
    v->compact = compact;
    v->now = meshcore_form_text(sec, "", false, 0xF0E8FF, true, compact);
    v->curve = v->now ? lv_obj_create(sec) : NULL;
    lv_obj_t *scale = v->curve ? meshcore_form_row(sec, compact) : NULL;
    lv_obj_t *from = scale ? meshcore_form_text(scale, _("24 h ago"), true, 0x81758E, false, compact) : NULL;
    lv_obj_t *to = from ? meshcore_form_text(scale, _("now"), true, 0x81758E, false, compact) : NULL;
    v->left = to ? meshcore_form_text(sec, "", true, 0xCBB8EA, true, compact) : NULL;
    v->timer = v->left ? lv_timer_create(tick, REFRESH_MS, sec) : NULL;
    if (v->timer == NULL || lv_obj_add_event_cb(v->curve, draw_curve, LV_EVENT_DRAW_MAIN_END, v) == NULL) {
        lv_obj_delete(sec); /* view_deleted frees the state */
        return NULL;
    }
    meshcore_ui_surface(v->curve);
    lv_obj_set_clickable(v->curve, false);
    lv_obj_set_size(v->curve, lv_pct(100), compact ? 80 : 140);
    lv_obj_set_style_pad_all(v->curve, 4, 0);
    lv_obj_set_style_bg_color(v->curve, lv_color_hex(0x0C0816), 0);
    lv_obj_set_style_bg_opa(v->curve, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(v->curve, 8, 0);
    lv_obj_set_width(scale, lv_pct(100));
    lv_obj_set_flex_flow(scale, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(scale, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    meshcore_battery_view_refresh(sec);
    return sec;
}

bool meshcore_battery_view_snapshot(lv_obj_t *view, meshcore_battery_view_snapshot_t *out)
{
    view_t *v = state(view);
    if (v == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->curve = v->curve;
    snprintf(out->now, sizeof(out->now), "%s", lv_label_get_text(v->now));
    snprintf(out->left, sizeof(out->left), "%s", lv_label_get_text(v->left));
    out->points = v->points;
    return true;
}
