#define _POSIX_C_SOURCE 200809L
#include "meshcore_screensaver.h"
#include "app/meshcore_i18n.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define PILLS 3

#define BLIPS MESHCORE_RADAR_MAX_PLOTS
#define ROWS MESHCORE_SAVER_BOARD_ROWS

typedef struct {
    bool compact;
    lv_obj_t *box, *time, *date, *pill[PILLS], *pill_text[PILLS], *dot, *hint, *brand;
    int32_t drift_x, drift_y;
    bool lit;
    /* 1.0.9: B, the radar */
    meshcore_saver_style_t style;
    lv_obj_t *radar, *disc, *sweep, *blip[BLIPS], *blip_name[BLIPS], *radar_time, *radar_info;
    lv_point_precise_t sweep_points[2];
    int32_t radius;
    uint16_t sweep_degrees;
    size_t blips;
    lv_timer_t *timer;
    /* 1.0.9: C, the watch board */
    lv_obj_t *board, *board_time, *board_date, *board_key[ROWS], *board_value[ROWS];
} saver_t;

/* One step a minute, back to the start after 8 minutes; at most 12 px
 * (6 px compact) from the centre. */
static const int8_t drift[8][2] = {{0, 0}, {10, 4}, {-8, 8}, {4, -10}, {-12, -4}, {12, -8}, {-4, 12}, {8, 10}};

static void saver_deleted(lv_event_t *e)
{
    saver_t *s = lv_event_get_user_data(e);
    if (s->timer != NULL)
        lv_timer_delete(s->timer);
    lv_free(s);
}

static void plain(lv_obj_t *o)
{
    meshcore_ui_surface(o);
    lv_obj_set_clickable(o, false);
}

static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, int32_t letter)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_obj_set_style_text_letter_space(l, letter, 0);
    return l;
}

static lv_obj_t *pill(lv_obj_t *row, bool compact, lv_obj_t **label)
{
    lv_obj_t *p = lv_obj_create(row);
    if (p == NULL)
        return NULL;
    plain(p);
    lv_obj_set_size(p, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(0x2E2640), 0);
    lv_obj_set_style_pad_hor(p, compact ? 12 : 20, 0);
    lv_obj_set_style_pad_ver(p, compact ? 6 : 10, 0);
    lv_obj_set_style_pad_column(p, compact ? 6 : 10, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    *label = text(p, compact ? meshcore_typography_micro() : meshcore_typography_terminal(), 0xC9BDE0, 0);
    return *label != NULL ? p : NULL;
}

static lv_obj_t *column(lv_obj_t *parent, int32_t gap)
{
    lv_obj_t *c = lv_obj_create(parent);
    if (c == NULL)
        return NULL;
    plain(c);
    lv_obj_set_size(c, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, gap, 0);
    return c;
}

static lv_obj_t *circle(lv_obj_t *parent, int32_t size, uint32_t border, int32_t width)
{
    lv_obj_t *c = lv_obj_create(parent);
    if (c == NULL)
        return NULL;
    plain(c);
    lv_obj_set_size(c, size, size);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(c, width, 0);
    lv_obj_set_style_border_color(c, lv_color_hex(border), 0);
    return c;
}

/* The beam: from the centre to the edge at sweep_degrees (0 = north,
 * clockwise). Only its own box is drawn again. */
static void place_sweep(saver_t *s)
{
    float a = (float)s->sweep_degrees * 3.14159265f / 180.0f, r = (float)(s->radius - 3);
    lv_point_precise_t *pts = &s->sweep_points[0];
    pts[0].x = pts[0].y = (lv_value_precise_t)s->radius;
    pts[1].x = (lv_value_precise_t)((float)s->radius + r * sinf(a));
    pts[1].y = (lv_value_precise_t)((float)s->radius - r * cosf(a));
    lv_line_set_points(s->sweep, pts, 2);
}

static void sweep_tick(lv_timer_t *timer)
{
    saver_t *s = lv_timer_get_user_data(timer);
    /* Another style, or the screen off (the saver hidden): nothing drawn. */
    lv_obj_t *root = lv_obj_get_parent(s->radar);
    if (s->style != MESHCORE_SAVER_RADAR || lv_obj_is_hidden(root) ||
        (lv_obj_get_parent(root) != NULL && lv_obj_is_hidden(lv_obj_get_parent(root))))
        return;
    s->sweep_degrees = (uint16_t)((s->sweep_degrees + 3U) % 360U);
    place_sweep(s);
}

static bool build_radar(saver_t *s, lv_obj_t *root)
{
    bool c = s->compact;
    int32_t size = c ? 200 : 400;
    s->radius = size / 2;
    if ((s->radar = column(root, c ? 8 : 16)) == NULL || (s->disc = circle(s->radar, size, 0x3A2C58, 2)) == NULL)
        return false;
    lv_obj_set_style_clip_corner(s->disc, false, 0);
    for (int i = 1; i <= 2; ++i) {
        lv_obj_t *ring = circle(s->disc, size * i / 3, 0x2A2238, 1);
        if (ring == NULL)
            return false;
        lv_obj_center(ring);
    }
    if ((s->sweep = lv_line_create(s->disc)) == NULL)
        return false;
    lv_obj_set_clickable(s->sweep, false);
    lv_obj_set_style_line_width(s->sweep, c ? 2 : 3, 0);
    lv_obj_set_style_line_color(s->sweep, lv_color_hex(0xA874FF), 0);
    lv_obj_set_style_line_opa(s->sweep, LV_OPA_80, 0);
    lv_obj_set_style_line_rounded(s->sweep, true, 0);
    place_sweep(s);
    for (unsigned int i = 0; i < BLIPS; ++i) {
        if ((s->blip[i] = circle(s->disc, c ? 6 : 10, 0xC9A8FF, 0)) == NULL ||
            (s->blip_name[i] = text(s->disc, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9A8FB0,
                                    1)) == NULL)
            return false;
        lv_obj_set_style_bg_color(s->blip[i], lv_color_hex(0xC9A8FF), 0);
        lv_obj_set_style_bg_opa(s->blip[i], LV_OPA_COVER, 0);
        lv_obj_set_hidden(s->blip[i], true);
        lv_obj_set_hidden(s->blip_name[i], true);
    }
    if ((s->radar_time = text(s->radar, meshcore_typography_value(c), 0xE9DCFF, c ? 2 : 4)) == NULL ||
        (s->radar_info = text(s->radar, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0xCFC3E6,
                              c ? 1 : 2)) == NULL)
        return false;
    s->timer = lv_timer_create(sweep_tick, MESHCORE_SAVER_SWEEP_MS, s);
    return s->timer != NULL;
}

static bool build_board(saver_t *s, lv_obj_t *root)
{
    bool c = s->compact;
    lv_obj_t *title, *table;
    if ((s->board = column(root, c ? 4 : 10)) == NULL ||
        (title = text(s->board, meshcore_typography_controls(), 0xC4A1FF, c ? 2 : 4)) == NULL ||
        (s->board_time = text(s->board, meshcore_typography_clock(c), 0xE9DCFF, c ? 2 : 6)) == NULL ||
        (s->board_date = text(s->board, c ? meshcore_typography_micro() : meshcore_typography_body(), 0xCFC3E6,
                              c ? 1 : 4)) == NULL ||
        (table = column(s->board, c ? 4 : 10)) == NULL)
        return false;
    lv_label_set_text(title, _("WATCH BOARD"));
    lv_obj_set_flex_align(table, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_border_width(table, 1, 0);
    lv_obj_set_style_border_color(table, lv_color_hex(0x2E2640), 0);
    lv_obj_set_style_radius(table, c ? 8 : 14, 0);
    lv_obj_set_style_pad_all(table, c ? 10 : 22, 0);
    lv_obj_set_style_margin_top(table, c ? 6 : 16, 0);
    static const char *const keys[ROWS] = {N_("MESSAGES"), N_("NODES"), N_("LAST HEARD"), N_("RADIO"), N_("BATTERY")};
    for (unsigned int i = 0; i < ROWS; ++i) {
        lv_obj_t *row = lv_obj_create(table);
        if (row == NULL)
            return false;
        plain(row);
        lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, c ? 8 : 24, 0);
        if ((s->board_key[i] = text(row, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9A8FB0,
                                    c ? 1 : 2)) == NULL ||
            (s->board_value[i] = text(row, c ? meshcore_typography_micro() : meshcore_typography_body(), 0xE6DCF7,
                                      0)) == NULL)
            return false;
        lv_obj_set_width(s->board_key[i], c ? 90 : 260);
        lv_label_set_text(s->board_key[i], _(keys[i]));
    }
    return true;
}

lv_obj_t *meshcore_screensaver_create(lv_obj_t *parent, bool compact)
{
    if (parent == NULL)
        return NULL;
    saver_t *s = lv_zalloc(sizeof(*s));
    if (s == NULL)
        return NULL;
    s->compact = compact;
    lv_obj_t *root = lv_obj_create(parent);
    if (root == NULL || lv_obj_add_event_cb(root, saver_deleted, LV_EVENT_DELETE, s) == NULL) {
        if (root != NULL)
            lv_obj_delete(root);
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(root, s);
    plain(root);
    lv_obj_set_size(root, lv_pct(100), lv_pct(100));
    bool ok = true;
    /* Corner marks: the name, and how to wake. */
    ok = ok && (s->brand = text(root, meshcore_typography_brand(), 0xC9BDE0, compact ? 4 : 6)) != NULL;
    ok = ok && (s->hint = text(root, compact ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9A8FB0,
                               compact ? 1 : 2)) != NULL;
    /* The block that drifts: time, date, pills. */
    ok = ok && (s->box = lv_obj_create(root)) != NULL;
    if (ok) {
        plain(s->box);
        lv_obj_set_size(s->box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(s->box, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(s->box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(s->box, compact ? 8 : 18, 0);
    }
    ok = ok && (s->time = text(s->box, meshcore_typography_clock(compact), 0xE9DCFF, compact ? 2 : 6)) != NULL;
    ok = ok && (s->date = text(s->box, compact ? meshcore_typography_navigation(320) : meshcore_typography_body(),
                               0xCFC3E6, compact ? 2 : 5)) != NULL;
    if (ok)
        lv_obj_set_style_margin_top(s->date, compact ? 4 : 10, 0);
    lv_obj_t *row = ok ? lv_obj_create(s->box) : NULL;
    ok = ok && row != NULL;
    if (ok) {
        plain(row);
        lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        /* Compact: one pill per line (320 px is too narrow for three). */
        lv_obj_set_flex_flow(row, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_gap(row, compact ? 6 : 14, 0);
        lv_obj_set_style_margin_top(row, compact ? 8 : 26, 0);
    }
    for (unsigned int i = 0; ok && i < PILLS; ++i)
        ok = (s->pill[i] = pill(row, compact, &s->pill_text[i])) != NULL;
    /* A violet dot before "N messages non lus" when there are some. */
    ok = ok && (s->dot = lv_obj_create(s->pill[0])) != NULL;
    ok = ok && build_radar(s, root) && build_board(s, root); /* 1.0.9 */
    if (!ok) {
        lv_obj_delete(root); /* frees s */
        return NULL;
    }
    plain(s->dot);
    lv_obj_set_size(s->dot, compact ? 6 : 10, compact ? 6 : 10);
    lv_obj_set_style_radius(s->dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s->dot, lv_color_hex(0xA874FF), 0);
    lv_obj_set_style_bg_opa(s->dot, LV_OPA_COVER, 0);
    lv_obj_move_to_index(s->dot, 0);
    lv_obj_set_hidden(s->dot, true);
    lv_label_set_text(s->brand, "CORE5");
    lv_label_set_text(s->hint, _("TOUCH THE SCREEN TO WAKE UP"));
    lv_obj_align(s->brand, LV_ALIGN_TOP_LEFT, compact ? 16 : 56, compact ? 16 : 40);
    lv_obj_align(s->hint, LV_ALIGN_BOTTOM_MID, 0, compact ? -16 : -40);
    lv_obj_align(s->box, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_opa(s->brand, LV_OPA_80, 0);
    lv_obj_align(s->radar, LV_ALIGN_CENTER, 0, 0);
    lv_obj_align(s->board, LV_ALIGN_CENTER, 0, 0);
    meshcore_screensaver_set_style(root, MESHCORE_SAVER_CLOCK);
    (void)meshcore_screensaver_refresh(root, NULL, true, 0);
    return root;
}

void meshcore_screensaver_unread_text(int unread, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (unread < 0)
        snprintf(out, size, "%s", _("Messages: —"));
    else if (unread == 0)
        snprintf(out, size, "%s", _("No unread messages"));
    else
        snprintf(out, size, unread > 1 ? _("%d unread messages") : _("%d unread message"), unread);
}

void meshcore_screensaver_heard_text(int heard, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (heard < 0)
        snprintf(out, size, "%s", _("Nodes: —"));
    else if (heard == 0)
        snprintf(out, size, "%s", _("No node heard (1 h)"));
    else
        snprintf(out, size, heard > 1 ? _("%d nodes heard (1 h)") : _("%d node heard (1 h)"), heard);
}

void meshcore_screensaver_radio_text(meshcore_link_state_t link, uint32_t hz, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    switch (link) {
    case MESHCORE_LINK_CONNECTED:
        if (hz != 0) /* 869618000 -> "869.618 MHz" (the decimal mark of the language) */
            snprintf(out, size, _("Radio ready • %u%c%03u MHz"), (unsigned)(hz / 1000000U), meshcore_i18n_decimal(),
                     (unsigned)((hz % 1000000U + 500U) / 1000U % 1000U));
        else
            snprintf(out, size, "%s", _("Radio ready"));
        break;
    case MESHCORE_LINK_CONNECTING:
        snprintf(out, size, "%s", _("Radio: connecting…"));
        break;
    case MESHCORE_LINK_ERROR:
        snprintf(out, size, "%s", _("Radio error"));
        break;
    default:
        snprintf(out, size, "%s", _("No radio"));
        break;
    }
}

static void set(lv_obj_t *label, const char *t)
{
    if (strcmp(lv_label_get_text(label), t) != 0)
        lv_label_set_text(label, t);
}

bool meshcore_screensaver_refresh(lv_obj_t *saver, const meshcore_screensaver_info_t *info, bool clock_24h, time_t now)
{
    saver_t *s = saver != NULL ? lv_obj_get_user_data(saver) : NULL;
    if (s == NULL)
        return false;
    char hm[16] = "--:--", date[48] = "", t[128];
    struct tm local;
    if (now > 0 && localtime_r(&now, &local) != NULL) {
        if (clock_24h)
            snprintf(hm, sizeof(hm), "%02d:%02d", local.tm_hour, local.tm_min);
        else
            snprintf(hm, sizeof(hm), "%d:%02d %s", local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12, local.tm_min,
                     local.tm_hour < 12 ? "AM" : "PM");
        /* "SATURDAY, DECEMBER 12"; each language puts the parts in its own order. */
        meshcore_i18n_date_pattern(date, sizeof(date), &local, _("{weekday}, {month} {day}"));
        const int8_t *d = drift[(unsigned)local.tm_min % 8U];
        int32_t scale = s->compact ? 2 : 1; /* half as far on 320 px */
        if (d[0] / scale != s->drift_x || d[1] / scale != s->drift_y) {
            s->drift_x = d[0] / scale;
            s->drift_y = d[1] / scale;
            lv_obj_align(s->box, LV_ALIGN_CENTER, s->drift_x, s->drift_y);
            lv_obj_align(s->radar, LV_ALIGN_CENTER, s->drift_x, s->drift_y);
            lv_obj_align(s->board, LV_ALIGN_CENTER, s->drift_x, s->drift_y);
        }
    }
    bool new_time = strcmp(lv_label_get_text(s->time), hm) != 0;
    set(s->time, hm);
    set(s->date, date);
    meshcore_screensaver_unread_text(info ? info->unread : -1, t, sizeof(t));
    set(s->pill_text[0], t);
    meshcore_screensaver_heard_text(info ? info->heard : -1, t, sizeof(t));
    set(s->pill_text[1], t);
    meshcore_screensaver_radio_text(info ? info->link : MESHCORE_LINK_DISCONNECTED, info ? info->frequency_hz : 0, t,
                                    sizeof(t));
    if (info == NULL)
        snprintf(t, sizeof(t), "%s", _("Radio: —"));
    set(s->pill_text[2], t);
    bool lit = info != NULL && info->unread > 0;
    if (lit != s->lit) {
        s->lit = lit;
        lv_obj_set_hidden(s->dot, !lit);
        lv_obj_set_style_border_color(s->pill[0], lv_color_hex(lit ? 0x3A2C58 : 0x2E2640), 0);
        lv_obj_set_style_text_color(s->pill_text[0], lv_color_hex(lit ? 0xE6DCF7 : 0xC9BDE0), 0);
    }
    /* 1.0.9, B: the time, the nodes heard and the outer ring; the blips. */
    set(s->radar_time, hm);
    char heard[48];
    meshcore_screensaver_heard_text(info ? info->heard : -1, heard, sizeof(heard));
    if (info != NULL && info->range[0] != '\0')
        snprintf(t, sizeof(t), "%s • %s", heard, info->range);
    else
        snprintf(t, sizeof(t), "%s", heard);
    set(s->radar_info, t);
    size_t n = info != NULL ? (info->plot_count < BLIPS ? info->plot_count : BLIPS) : 0;
    int32_t dot = s->compact ? 6 : 10, reach = s->radius - dot;
    lv_area_t taken[BLIPS]; /* 1.0.12: a name that would cover another is left out (its dot stays) */
    size_t used = 0;
    for (size_t i = 0; i < BLIPS; ++i) {
        bool on = i < n;
        lv_obj_set_hidden(s->blip[i], !on);
        lv_obj_set_hidden(s->blip_name[i], !on);
        if (!on)
            continue;
        const meshcore_radar_plot_t *pl = &info->plots[i];
        int32_t x = s->radius + (int32_t)pl->x * reach / 1000, y = s->radius + (int32_t)pl->y * reach / 1000;
        lv_obj_set_pos(s->blip[i], x - dot / 2, y - dot / 2);
        lv_obj_set_pos(s->blip_name[i], x + dot, y - dot);
        set(s->blip_name[i], pl->name);
        lv_point_t size;
        lv_text_get_size(&size, pl->name, lv_obj_get_style_text_font(s->blip_name[i], 0),
                         lv_obj_get_style_text_letter_space(s->blip_name[i], 0), 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_area_t box = {x + dot - 4, y - dot - 2, x + dot + size.x + 4, y - dot + size.y + 2};
        bool clear = true;
        for (size_t k = 0; k < used && clear; ++k)
            clear = !(box.x1 <= taken[k].x2 && taken[k].x1 <= box.x2 && box.y1 <= taken[k].y2 && taken[k].y1 <= box.y2);
        lv_obj_set_hidden(s->blip_name[i], !clear);
        if (clear)
            taken[used++] = box;
        /* Unknown position (on the edge): dimmer. */
        lv_obj_set_style_bg_opa(s->blip[i], pl->located ? LV_OPA_COVER : LV_OPA_40, 0);
    }
    s->blips = n;
    /* 1.0.9, C: the board. */
    set(s->board_time, hm);
    set(s->board_date, date);
    meshcore_screensaver_unread_text(info ? info->unread : -1, t, sizeof(t));
    set(s->board_value[0], t);
    set(s->board_value[1], heard);
    meshcore_screensaver_last_text(info ? info->last_name : NULL, info ? info->last_age_s : 0, t, sizeof(t));
    set(s->board_value[2], t);
    meshcore_screensaver_radio_text(info ? info->link : MESHCORE_LINK_DISCONNECTED, info ? info->frequency_hz : 0, t,
                                    sizeof(t));
    set(s->board_value[3], info != NULL ? t : _("Radio: —"));
    meshcore_screensaver_battery_text(info ? info->battery : -1, info != NULL && info->charging, t, sizeof(t));
    set(s->board_value[4], t);
    return new_time;
}

void meshcore_screensaver_set_style(lv_obj_t *saver, meshcore_saver_style_t style)
{
    saver_t *s = saver != NULL ? lv_obj_get_user_data(saver) : NULL;
    if (s == NULL)
        return;
    if ((unsigned int)style >= MESHCORE_SAVER_STYLES)
        style = MESHCORE_SAVER_CLOCK;
    s->style = style;
    lv_obj_set_hidden(s->box, style != MESHCORE_SAVER_CLOCK);
    lv_obj_set_hidden(s->radar, style != MESHCORE_SAVER_RADAR);
    lv_obj_set_hidden(s->board, style != MESHCORE_SAVER_BOARD);
}

void meshcore_screensaver_last_text(const char *name, uint32_t age_s, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (name == NULL || name[0] == '\0')
        snprintf(out, size, "%s", "—");
    else if (age_s < 60U)
        snprintf(out, size, _("%s, just now"), name);
    else if (age_s < 3600U)
        snprintf(out, size, _("%s, %u min ago"), name, (unsigned)(age_s / 60U));
    else
        snprintf(out, size, _("%s, %u h ago"), name, (unsigned)(age_s / 3600U));
}

void meshcore_screensaver_battery_text(int percent, bool charging, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (percent < 0)
        snprintf(out, size, "%s", "—");
    else
        snprintf(out, size, charging ? _("%d %% • charging") : "%d %%", percent);
}

bool meshcore_screensaver_snapshot(lv_obj_t *saver, meshcore_screensaver_snapshot_t *out)
{
    saver_t *s = saver != NULL ? lv_obj_get_user_data(saver) : NULL;
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    snprintf(out->time, sizeof(out->time), "%s", lv_label_get_text(s->time));
    snprintf(out->date, sizeof(out->date), "%s", lv_label_get_text(s->date));
    snprintf(out->unread, sizeof(out->unread), "%s", lv_label_get_text(s->pill_text[0]));
    snprintf(out->heard, sizeof(out->heard), "%s", lv_label_get_text(s->pill_text[1]));
    snprintf(out->radio, sizeof(out->radio), "%s", lv_label_get_text(s->pill_text[2]));
    snprintf(out->hint, sizeof(out->hint), "%s", lv_label_get_text(s->hint));
    out->drift_x = s->drift_x;
    out->drift_y = s->drift_y;
    out->unread_lit = s->lit;
    out->style = s->style;
    out->blips = s->blips;
    out->sweep_degrees = s->sweep_degrees;
    snprintf(out->radar_info, sizeof(out->radar_info), "%s", lv_label_get_text(s->radar_info));
    for (unsigned int i = 0; i < ROWS; ++i) {
        snprintf(out->board[i][0], sizeof(out->board[i][0]), "%s", lv_label_get_text(s->board_key[i]));
        snprintf(out->board[i][1], sizeof(out->board[i][1]), "%s", lv_label_get_text(s->board_value[i]));
    }
    return true;
}
