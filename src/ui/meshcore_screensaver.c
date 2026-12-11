#define _POSIX_C_SOURCE 200809L
#include "meshcore_screensaver.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>

#define PILLS 3

typedef struct {
    bool compact;
    lv_obj_t *box, *time, *date, *pill[PILLS], *pill_text[PILLS], *dot, *hint, *brand;
    int32_t drift_x, drift_y;
    bool lit;
} saver_t;

/* One step a minute, back to the start after 8 minutes; at most 12 px
 * (6 px compact) from the centre. */
static const int8_t drift[8][2] = {{0, 0}, {10, 4}, {-8, 8}, {4, -10}, {-12, -4}, {12, -8}, {-4, 12}, {8, 10}};

static void saver_deleted(lv_event_t *e)
{
    saver_t *s = lv_event_get_user_data(e);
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
    lv_label_set_text(s->hint, "TOUCHE L’ÉCRAN POUR RÉVEILLER");
    lv_obj_align(s->brand, LV_ALIGN_TOP_LEFT, compact ? 16 : 56, compact ? 16 : 40);
    lv_obj_align(s->hint, LV_ALIGN_BOTTOM_MID, 0, compact ? -16 : -40);
    lv_obj_align(s->box, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_opa(s->brand, LV_OPA_80, 0);
    meshcore_screensaver_refresh(root, NULL, true, 0);
    return root;
}

void meshcore_screensaver_unread_text(int unread, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (unread < 0)
        snprintf(out, size, "Messages : —");
    else if (unread == 0)
        snprintf(out, size, "Aucun message non lu");
    else
        snprintf(out, size, "%d message%s non lu%s", unread, unread > 1 ? "s" : "", unread > 1 ? "s" : "");
}

void meshcore_screensaver_heard_text(int heard, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (heard < 0)
        snprintf(out, size, "Nœuds : —");
    else if (heard == 0)
        snprintf(out, size, "Aucun nœud entendu (1 h)");
    else
        snprintf(out, size, "%d nœud%s entendu%s (1 h)", heard, heard > 1 ? "s" : "", heard > 1 ? "s" : "");
}

void meshcore_screensaver_radio_text(meshcore_link_state_t link, uint32_t hz, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    switch (link) {
    case MESHCORE_LINK_CONNECTED:
        if (hz != 0) /* 869618000 -> "869,618 MHz" */
            snprintf(out, size, "Radio prête • %u,%03u MHz", (unsigned)(hz / 1000000U),
                     (unsigned)((hz % 1000000U + 500U) / 1000U % 1000U));
        else
            snprintf(out, size, "Radio prête");
        break;
    case MESHCORE_LINK_CONNECTING:
        snprintf(out, size, "Radio : connexion…");
        break;
    case MESHCORE_LINK_ERROR:
        snprintf(out, size, "Radio en erreur");
        break;
    default:
        snprintf(out, size, "Radio absente");
        break;
    }
}

static void set(lv_obj_t *label, const char *t)
{
    if (strcmp(lv_label_get_text(label), t) != 0)
        lv_label_set_text(label, t);
}

void meshcore_screensaver_refresh(lv_obj_t *saver, const meshcore_screensaver_info_t *info, bool clock_24h, time_t now)
{
    saver_t *s = saver != NULL ? lv_obj_get_user_data(saver) : NULL;
    if (s == NULL)
        return;
    char hm[16] = "--:--", date[48] = "", t[64];
    struct tm local;
    if (now > 0 && localtime_r(&now, &local) != NULL) {
        if (clock_24h)
            snprintf(hm, sizeof(hm), "%02d:%02d", local.tm_hour, local.tm_min);
        else
            snprintf(hm, sizeof(hm), "%d:%02d %s", local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12, local.tm_min,
                     local.tm_hour < 12 ? "AM" : "PM");
        static const char *const days[] = {"DIMANCHE", "LUNDI", "MARDI", "MERCREDI", "JEUDI", "VENDREDI", "SAMEDI"};
        static const char *const months[] = {"JANVIER", "FÉVRIER", "MARS", "AVRIL", "MAI", "JUIN",
                                             "JUILLET", "AOÛT", "SEPTEMBRE", "OCTOBRE", "NOVEMBRE", "DÉCEMBRE"};
        snprintf(date, sizeof(date), "%s %d %s", days[local.tm_wday % 7], local.tm_mday, months[local.tm_mon % 12]);
        const int8_t *d = drift[(unsigned)local.tm_min % 8U];
        int32_t scale = s->compact ? 2 : 1; /* half as far on 320 px */
        if (d[0] / scale != s->drift_x || d[1] / scale != s->drift_y) {
            s->drift_x = d[0] / scale;
            s->drift_y = d[1] / scale;
            lv_obj_align(s->box, LV_ALIGN_CENTER, s->drift_x, s->drift_y);
        }
    }
    set(s->time, hm);
    set(s->date, date);
    meshcore_screensaver_unread_text(info ? info->unread : -1, t, sizeof(t));
    set(s->pill_text[0], t);
    meshcore_screensaver_heard_text(info ? info->heard : -1, t, sizeof(t));
    set(s->pill_text[1], t);
    meshcore_screensaver_radio_text(info ? info->link : MESHCORE_LINK_DISCONNECTED, info ? info->frequency_hz : 0, t,
                                    sizeof(t));
    if (info == NULL)
        snprintf(t, sizeof(t), "Radio : —");
    set(s->pill_text[2], t);
    bool lit = info != NULL && info->unread > 0;
    if (lit != s->lit) {
        s->lit = lit;
        lv_obj_set_hidden(s->dot, !lit);
        lv_obj_set_style_border_color(s->pill[0], lv_color_hex(lit ? 0x3A2C58 : 0x2E2640), 0);
        lv_obj_set_style_text_color(s->pill_text[0], lv_color_hex(lit ? 0xE6DCF7 : 0xC9BDE0), 0);
    }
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
    return true;
}
