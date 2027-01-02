#include "meshcore_node_sheet.h"
#include "app/meshcore_attr.h"
#include "meshcore_map.h"
#include "meshcore_admin_sheet.h"
#include "meshcore_pointing_sheet.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_geo.h"
#include "meshcore_home.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_text_prompt.h"
#include "meshcore_ui_common.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    lv_obj_t *scrim, *card, *title, *facts, *details, *answer, *status, *request, *request_label, *close;
    lv_obj_t *favourite, *favourite_label; /* MeshCore favourite mark (0.8.0) */
    lv_obj_t *trace, *trace_label, *route; /* TRACE-ROUTE and its answer (0.9.14) */
    lv_obj_t *on_map; /* 0.9.41: its route on the map */
    lv_obj_t *rename; /* 0.9.44: a name given by the user */
    lv_obj_t *admin, *admin_sheet; /* 1.2.0: ADMINISTRATION and its sheet (a sibling, same workspace, made
                                    * at the first use; deleted with the workspace) */
    lv_obj_t *point, *point_sheet; /* 1.2.1: POINT THE ANTENNA, the same way */
    bool tracing, renaming;
    meshcore_model_t *model; /* borrowed */
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    bool compact, waiting, failed;
    bool adopting; /* AJOUTER AUX CONTACTS sent, result awaited (0.8.2) */
} sheet_t;

static sheet_t *state(lv_obj_t *sheet) { return sheet ? lv_obj_get_user_data(sheet) : NULL; }

static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    return l;
}

/* "3 j 7 h", "5 h 12 min", "42 min". */
static void duration(uint32_t s, char *out, size_t size)
{
    uint32_t d = s / 86400U, h = s % 86400U / 3600U, m = s % 3600U / 60U;
    if (d > 0)
        snprintf(out, size, _("%lu d %lu h"), (unsigned long)d, (unsigned long)h);
    else if (h > 0)
        snprintf(out, size, "%lu h %lu min", (unsigned long)h, (unsigned long)m);
    else
        snprintf(out, size, "%lu min", (unsigned long)m);
}

/* Thousands with a space: "18 342". */
static void count(uint32_t v, char *out, size_t size)
{
    if (v >= 1000U)
        snprintf(out, size, "%lu %03lu", (unsigned long)(v / 1000U), (unsigned long)(v % 1000U));
    else
        snprintf(out, size, "%lu", (unsigned long)v);
}

/* Tenths with a decimal comma: 112 → "11,2". */
static void tenths(int32_t v, char *out, size_t size)
{
    int32_t a = v < 0 ? -v : v;
    snprintf(out, size, "%s%ld%c%ld", v < 0 ? "−" : "", (long)(a / 10), meshcore_i18n_decimal(), (long)(a % 10));
}

static void append(char *out, size_t size, size_t *used, const char *format, ...)
{
    if (*used + 1U >= size)
        return;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(out + *used, size - *used, format, args);
    va_end(args);
    if (n > 0)
        *used = (size_t)n >= size - *used ? size - 1U : *used + (size_t)n;
}

/* "il y a 5 min" from seconds (ages beyond the ms clock clamped). */
static void ago(uint32_t seconds, char *out, size_t size)
{
    char age[MESHCORE_HOME_TEXT_SIZE];
    meshcore_home_format_age(seconds > 40U * 86400U ? 40U * 86400U * 1000U : seconds * 1000U, age);
    snprintf(out, size, "%s", age);
}

/* Signed tenths of dB from quarters: −12 → "−3,0". */
static void quarters(int v, char *out, size_t size) { tenths(v * 10 / 4, out, size); }

void meshcore_node_details_text(const meshcore_model_t *m, const meshcore_node_details_t *e, uint32_t now,
                                char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (e == NULL)
        return;
    size_t used = 0;
    char a[MESHCORE_HOME_TEXT_SIZE], b[MESHCORE_HOME_TEXT_SIZE], c[MESHCORE_HOME_TEXT_SIZE];
    if (e->owner[0] != '\0')
        append(out, size, &used, _("Owner: %s\n"), e->owner);
    if (e->firmware[0] != '\0')
        append(out, size, &used, _("Firmware %s\n"), e->firmware);
    if (e->has_clock) {
        int32_t off = e->clock_offset_s;
        uint32_t abs_off = off < 0 ? (uint32_t)-off : (uint32_t)off;
        if (abs_off <= 5U) {
            append(out, size, &used, "%s", _("Its clock is right\n"));
        } else if (abs_off > 86400U && now != 0) {
            /* 0.9.51 (Tab5, 18/12: "behind by 947 d"): a repeater just
             * restarted has no time yet; say so, with the date it believes. */
            time_t their = (time_t)now + off;
            struct tm t;
            if (gmtime_r(&their, &t) != NULL)
                snprintf(a, sizeof(a), "%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
            else
                snprintf(a, sizeof(a), "?");
            append(out, size, &used, _("Its clock is not set: it believes it is %s (its admin can sync it)\n"), a);
        } else {
            duration(abs_off, a, sizeof(a));
            append(out, size, &used, off > 0 ? _("Its clock is %s ahead\n") : _("Its clock is %s behind\n"),
                   abs_off < 60U ? "< 1 min" : a);
        }
    }
    if (e->features & 0x80U)
        append(out, size, &used, "%s", _("Forwarding off: it relays nothing\n"));
    if (e->has_advert_path) {
        if (now != 0 && e->advert_epoch != 0 && now >= e->advert_epoch)
            ago(now - e->advert_epoch, a, sizeof(a));
        else
            snprintf(a, sizeof(a), "%s", _("date unknown"));
        unsigned int hops = e->advert_path_len & 0x3FU;
        if (hops == 0)
            append(out, size, &used, _("Last advert: %s, heard directly\n"), a);
        else
            append(out, size, &used, _("Last advert: %s, %u hop(s)\n"), a, hops);
    }
    if (e->guest == MESHCORE_GUEST_ACCEPTED)
        append(out, size, &used, "%s", _("Guest login: accepted\n"));
    else if (e->guest == MESHCORE_GUEST_REFUSED)
        append(out, size, &used, "%s", _("Guest login: refused (a password is set): no status nor neighbours\n"));
    if (e->has_stats) {
        const meshcore_repeater_stats_t *s = &e->stats;
        duration(s->uptime_s, a, sizeof(a));
        append(out, size, &used, _("Battery %u%c%02u V • running for %s\n"), s->battery_mv / 1000U,
               meshcore_i18n_decimal(), s->battery_mv % 1000U / 10U, a);
        count(s->received, b, sizeof(b));
        count(s->sent, c, sizeof(c));
        append(out, size, &used, _("Packets received %s • sent %s\n"), b, c);
        duration(s->airtime_s, a, sizeof(a));
        append(out, size, &used, _("Airtime %s • noise %d dBm\n"), a, (int)s->noise_floor_dbm);
        if (s->has_extended) {
            quarters(s->last_snr_quarter_db, a, sizeof(a));
            append(out, size, &used, _("Last packet heard: %d dBm, SNR %s dB • queue %u\n"), (int)s->last_rssi_dbm, a,
                   (unsigned)s->tx_queue);
            count(s->received_flood, a, sizeof(a));
            count(s->received_direct, b, sizeof(b));
            append(out, size, &used, _("Received: %s flood, %s direct • duplicates %u • errors %lu\n"), a, b,
                   (unsigned)(s->direct_dups + s->flood_dups), (unsigned long)s->receive_errors);
        }
    }
    if (e->has_neighbours) {
        append(out, size, &used, _("Hears %u node(s)%s\n"), (unsigned)e->neighbour_total,
               e->neighbour_count != 0 ? _(", the strongest:") : "");
        for (uint8_t k = 0; k < e->neighbour_count; ++k) {
            const meshcore_neighbour_t *nb = &e->neighbours[k];
            const meshcore_node_t *n = meshcore_model_find_node(m, nb->prefix);
            const meshcore_node_details_t *nd = meshcore_model_details(m, nb->prefix);
            const char *name = n != NULL && meshcore_model_node_name(m, n)[0] != '\0' ? meshcore_model_node_name(m, n)
                               : nd != NULL && nd->name[0] != '\0'                     ? nd->name
                                                                                       : NULL;
            if (name == NULL) {
                snprintf(c, sizeof(c), "%02X%02X%02X", nb->prefix[0], nb->prefix[1], nb->prefix[2]);
                name = c;
            }
            quarters(nb->snr_quarter_db, a, sizeof(a));
            ago(nb->heard_s_ago, b, sizeof(b));
            append(out, size, &used, _("• %s: SNR %s dB, %s\n"), name, a, b);
        }
    }
    if (e->inquired_epoch > 1U && now != 0 && now >= e->inquired_epoch) {
        ago(now - e->inquired_epoch, a, sizeof(a));
        append(out, size, &used, _("Asked after DISCOVER %s\n"), a);
    }
    if (used > 0 && out[used - 1] == '\n')
        out[used - 1] = '\0';
}

void meshcore_node_status_text(const meshcore_node_status_t *st, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (st == NULL)
        return;
    char a[24], b[24], c[24];
    size_t used = 0;
    if (st->type == MESHCORE_NODE_SENSOR) {
        if (st->has_temperature) {
            tenths(st->temperature_tenth_c, a, sizeof(a));
            append(out, size, &used, _("Temperature %s °C\n"), a);
        }
        if (st->has_humidity) {
            tenths(st->humidity_tenth_percent, a, sizeof(a));
            append(out, size, &used, _("Humidity %s %%\n"), a);
        }
        if (st->has_pressure) {
            tenths(st->pressure_tenth_hpa, a, sizeof(a));
            append(out, size, &used, _("Pressure %s hPa\n"), a);
        }
        if (st->has_voltage)
            append(out, size, &used, _("Voltage %u%c%02u V\n"), st->voltage_mv / 1000U, meshcore_i18n_decimal(), st->voltage_mv % 1000U / 10U);
        if (used == 0)
            append(out, size, &used, _("No reading returned\n"));
    } else {
        duration(st->uptime_s, a, sizeof(a));
        append(out, size, &used, _("Battery %u%c%02u V • running for %s\n"), st->battery_mv / 1000U, meshcore_i18n_decimal(), st->battery_mv % 1000U / 10U, a);
        count(st->packets_received, b, sizeof(b));
        count(st->packets_sent, c, sizeof(c));
        append(out, size, &used, _("Packets received %s • sent %s\n"), b, c);
        duration(st->airtime_s, a, sizeof(a));
        append(out, size, &used, _("Airtime %s • noise %d dBm\n"), a, (int)st->noise_floor_dbm);
    }
    if (used > 0 && out[used - 1] == '\n')
        out[used - 1] = '\0';
}

/* A hop of a trace: the node of the model whose key starts with these
 * bytes, by name if only one does; else the bytes in hexadecimal. */
static void hop_name(const meshcore_model_t *m, const uint8_t *hash, size_t size, char *out, size_t out_size)
{
    const meshcore_node_t *found = NULL;
    size_t hits = 0;
    for (size_t i = 0; m != NULL && i < meshcore_model_node_count(m); ++i) {
        const meshcore_node_t *n = meshcore_model_node(m, i);
        if (memcmp(n->key, hash, size) == 0) {
            found = n;
            ++hits;
        }
    }
    char hex[12] = "";
    for (size_t i = 0; i < size && i < 4; ++i)
        snprintf(hex + 2 * i, sizeof(hex) - 2 * i, "%02X", hash[i]);
    if (hits == 1 && meshcore_model_node_name(m, found)[0] != '\0')
        snprintf(out, out_size, "%s (%s)", meshcore_model_node_name(m, found), hex);
    else
        snprintf(out, out_size, hits > 1 ? "%s?" : "%s", hex);
}

static void snr_text(int8_t quarter_db, char *out, size_t size)
{
    int tenths = quarter_db * 10 / 4, a = tenths < 0 ? -tenths : tenths;
    snprintf(out, size, "%s%d%c%d dB", tenths < 0 ? "−" : "", a / 10, meshcore_i18n_decimal(), a % 10);
}

const char *meshcore_node_trace_failure_text(meshcore_trace_failure_t f)
{
    static const char *const why[] = {
        [MESHCORE_TRACE_FAIL_NONE] = N_("The trace-route did not come back."),
        [MESHCORE_TRACE_FAIL_NO_ANSWER] = N_("The trace-route did not come back in time: a repeater on the way is out of range. Try again."),
        [MESHCORE_TRACE_FAIL_NO_ROUTE] = N_("No route to this node yet: send it a message or wait for its next advert, then try again."),
        [MESHCORE_TRACE_FAIL_DIRECT] = N_("In direct range: no repeater on the way to trace."),
        [MESHCORE_TRACE_FAIL_NO_RADIO] = N_("No radio module."),
    };
    return _(why[f <= MESHCORE_TRACE_FAIL_NO_RADIO ? f : MESHCORE_TRACE_FAIL_NONE]);
}

void meshcore_node_trace_text(const meshcore_model_t *m, const meshcore_trace_t *t, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (t == NULL)
        return;
    size_t used = 0;
    char who[MESHCORE_MODEL_NAME_SIZE + 16], snr[16];
    append(out, size, &used, _("Trace-route: %u hop%s there and back"), (unsigned int)t->hops, meshcore_i18n_plural_s(t->hops != 1));
    for (size_t i = 0; i < t->hops; ++i) {
        hop_name(m, t->hashes[i], t->hash_size, who, sizeof(who));
        snr_text(t->snr_quarter_db[i], snr, sizeof(snr));
        append(out, size, &used, _("\n%u. %s heard it at %s"), (unsigned int)(i + 1U), who, snr);
    }
    snr_text(t->snr_quarter_db[t->hops], snr, sizeof(snr));
    append(out, size, &used, _("\nBack here at %s"), snr);
}

static const char *type_name(meshcore_node_type_t t)
{
    return t == MESHCORE_NODE_REPEATER ? _("REPEATER")
           : t == MESHCORE_NODE_SENSOR ? _("SENSOR")
           : t == MESHCORE_NODE_ROOM   ? _("ROOM")
           : t == MESHCORE_NODE_CHAT   ? _("CLIENT")
                                       : _("NODE");
}

static bool asks(meshcore_node_type_t t) { return t == MESHCORE_NODE_REPEATER || t == MESHCORE_NODE_SENSOR; }

static void set_status(sheet_t *s, const char *value, bool failed)
{
    s->failed = failed && value != NULL;
    lv_label_set_text(s->status, value ? value : "");
    lv_obj_set_style_text_color(s->status, lv_color_hex(failed ? 0xFF8FB5 : 0x9D96B3), 0);
    lv_obj_set_hidden(s->status, value == NULL || value[0] == '\0');
}

/* Everything from the model: facts, last answer, button. */
static void fill(sheet_t *s)
{
    const meshcore_node_t *n = s->model ? meshcore_model_find_node(s->model, s->key) : NULL;
    if (n == NULL) {
        meshcore_node_sheet_close(s->scrim); /* forgotten or removed meanwhile */
        return;
    }
    char title[MESHCORE_MODEL_NAME_SIZE + 24], facts[448], line[96];
    const char *alias = meshcore_model_alias(s->model, n->key); /* 0.9.44: the user's name first */
    if (alias != NULL)
        snprintf(title, sizeof(title), "%s", alias);
    else if (n->name[0] != '\0')
        snprintf(title, sizeof(title), "%s", n->name);
    else
        snprintf(title, sizeof(title), "%s %02X%02X%02X", type_name(n->type), n->key[0], n->key[1], n->key[2]);
    lv_label_set_text(s->title, title);
    size_t used = 0;
    if (alias != NULL)
        used = (size_t)snprintf(facts, sizeof(facts), _("Advertised name: %s\n"),
                                n->name[0] != '\0' ? n->name : _("not received yet"));
    used += (size_t)snprintf(facts + used, sizeof(facts) - used, _("%s • key %02x%02x%02x%02x%02x%02x…"),
                             type_name(n->type), n->key[0], n->key[1], n->key[2], n->key[3], n->key[4], n->key[5]);
    uint32_t now = 0;
    if (n->has_signal) {
        int a = n->snr_tenth_db < 0 ? -n->snr_tenth_db : n->snr_tenth_db;
        snprintf(line, sizeof(line), _("\nSignal %d dBm • SNR %s%d%c%d dB"), (int)n->rssi_dbm, n->snr_tenth_db < 0 ? "−" : "",
                 a / 10, meshcore_i18n_decimal(), a % 10);
        used += (size_t)snprintf(facts + used, sizeof(facts) - used, "%s", line);
    }
    if (n->last_heard_ms != 0 && meshcore_model_now(s->model, &now) && used < sizeof(facts)) {
        char age[MESHCORE_HOME_TEXT_SIZE];
        meshcore_home_format_age((int32_t)(now - n->last_heard_ms) < 0 ? 0U : now - n->last_heard_ms, age);
        used += (size_t)snprintf(facts + used, sizeof(facts) - used, _("\nHeard %s"), age);
    }
    if (n->has_location && used < sizeof(facts)) {
        char where[MESHCORE_GEO_TEXT_SIZE];
        meshcore_geo_format((meshcore_geo_point_t){n->latitude_e6 / 1e6, n->longitude_e6 / 1e6}, where);
        used += (size_t)snprintf(facts + used, sizeof(facts) - used, _("\nAdvertised position %s"), where);
    }
    if (n->has_battery && used < sizeof(facts))
        used += (size_t)snprintf(facts + used, sizeof(facts) - used, _("\nAdvertised battery %u %%"), n->battery_percent);
    if (!n->pending && used < sizeof(facts)) { /* the route the radio keeps (0.9.14) */
        if (!n->has_path)
            used += (size_t)snprintf(facts + used, sizeof(facts) - used, "%s", _("\nRoute unknown: messages flood"));
        else if (n->path_hops == 0)
            used += (size_t)snprintf(facts + used, sizeof(facts) - used, "%s", _("\nRoute: direct"));
        else
            used += (size_t)snprintf(facts + used, sizeof(facts) - used, _("\nRoute: %u hop%s"),
                                     (unsigned int)n->path_hops, meshcore_i18n_plural_s(n->path_hops > 1));
    }
    if (n->pending && used < sizeof(facts)) /* 0.8.2 */
        snprintf(facts + used, sizeof(facts) - used, "%s", _("\nNot in the radio contacts: forgotten on restart"));
    lv_label_set_text(s->facts, facts);
    static char details[1024] MESHCORE_PSRAM_BSS; /* 0.9.49; one sheet at a time, LVGL's thread only */
    meshcore_node_details_text(s->model, meshcore_model_details(s->model, n->key),
                               meshcore_model_wall_epoch(s->model, now != 0 ? now : n->last_heard_ms), details,
                               sizeof(details));
    if (strcmp(lv_label_get_text(s->details), details) != 0)
        lv_label_set_text(s->details, details);
    lv_obj_set_hidden(s->details, details[0] == '\0');
    char answer[256];
    meshcore_node_status_text(meshcore_model_node_status(s->model, s->key), answer, sizeof(answer));
    lv_label_set_text(s->answer, answer);
    lv_obj_set_hidden(s->answer, answer[0] == '\0');
    lv_obj_set_hidden(s->request, !asks(n->type));
    lv_obj_set_hidden(s->admin, n->type != MESHCORE_NODE_REPEATER || n->pending); /* 1.2.0 */
    lv_obj_set_hidden(s->point, n->type != MESHCORE_NODE_REPEATER || n->pending); /* 1.2.1 */
    char route[512];
    meshcore_node_trace_text(s->model, meshcore_model_node_trace(s->model, s->key), route, sizeof(route));
    lv_label_set_text(s->route, route);
    lv_obj_set_hidden(s->route, route[0] == '\0');
    lv_obj_set_hidden(s->trace, n->pending); /* the radio traces its contacts */
    lv_obj_set_hidden(s->on_map, !(n->has_path && n->path_hops > 0)); /* 0.9.41: a route through repeaters */
    lv_obj_set_state(s->trace, LV_STATE_DISABLED, s->tracing || meshcore_model_link(s->model) != MESHCORE_LINK_CONNECTED);
    /* A node the radio does not keep (pending): AJOUTER AUX CONTACTS (0.8.2).
     * A contact: the favourite mark, which only a contact carries. */
    bool linked = meshcore_model_link(s->model) == MESHCORE_LINK_CONNECTED;
    if (n->pending) {
        meshcore_action_state_t add = meshcore_model_contact_state(s->model);
        bool add_busy = add == MESHCORE_ACTION_QUEUED || add == MESHCORE_ACTION_RUNNING;
        lv_label_set_text(s->favourite_label, s->compact ? _("ADD") : _("ADD TO CONTACTS"));
        lv_obj_set_state(s->favourite, LV_STATE_CHECKED, false);
        lv_obj_set_state(s->favourite, LV_STATE_DISABLED, add_busy || !linked || n->name[0] == '\0');
    } else {
        meshcore_action_state_t fav = meshcore_model_favourite_state(s->model);
        bool fav_busy = fav == MESHCORE_ACTION_QUEUED || fav == MESHCORE_ACTION_RUNNING;
        lv_label_set_text(s->favourite_label, n->favourite ? (s->compact ? _("FAVORITE −") : _("REMOVE FROM FAVORITES"))
                                                           : (s->compact ? _("FAVORITE +") : _("ADD TO FAVORITES")));
        lv_obj_set_state(s->favourite, LV_STATE_CHECKED, n->favourite);
        lv_obj_set_state(s->favourite, LV_STATE_DISABLED, fav_busy || !linked);
    }
    lv_label_set_text(s->request_label, n->type == MESHCORE_NODE_SENSOR ? (s->compact ? _("READINGS") : _("ASK FOR READINGS"))
                                                                        : (s->compact ? _("STATUS") : _("ASK FOR STATUS")));
    lv_obj_set_state(s->request, LV_STATE_DISABLED, s->waiting);
}

static void request_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->waiting || s->model == NULL)
        return;
    if (!meshcore_model_request_status(s->model, s->key)) {
        set_status(s, _("A request is already running, try again in a moment."), true);
        return;
    }
    s->waiting = true;
    set_status(s, _("Request sent, waiting for the node’s answer…"), false);
    fill(s);
}

static void trace_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->tracing || s->model == NULL)
        return;
    if (!meshcore_model_request_trace(s->model, s->key)) {
        set_status(s, _("A trace-route is already running, try again in a moment."), true);
        return;
    }
    s->tracing = true;
    set_status(s, _("Trace-route sent, waiting for it to come back…"), false);
    fill(s);
}

static void favourite_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    const meshcore_node_t *n = s->model ? meshcore_model_find_node(s->model, s->key) : NULL;
    if (n == NULL)
        return;
    if (n->pending) { /* AJOUTER AUX CONTACTS */
        if (!meshcore_model_request_adopt(s->model, s->key)) {
            set_status(s, n->name[0] == '\0' ? _("Name not received yet: wait for its next advert.")
                                             : _("An addition is already running, try again in a moment."),
                       true);
            return;
        }
        s->adopting = true;
        set_status(s, _("Adding to the radio contacts…"), false);
        fill(s);
        return;
    }
    if (!meshcore_model_request_favourite(s->model, s->key, !n->favourite)) {
        set_status(s, n->pending ? _("This node is not in the radio contacts: it cannot be a favorite.")
                                 : _("A change is already running, try again in a moment."),
                   true);
        return;
    }
    set_status(s, n->favourite ? _("Removing from favorites…") : _("Adding to favorites: kept by the cleanup and when the radio is full."),
               false);
    fill(s);
}

/* 0.9.41: the route the radio keeps to this contact, on the map. */
/* 0.9.44: RENAME. Kept by CORE5 only, by key: MeshCore rewrites a
 * contact's name in the radio at each of its adverts. */
static void rename_done(meshcore_text_prompt_answer_t answer, const char *text, void *user_data)
{
    sheet_t *s = user_data;
    if (!s->renaming)
        return;
    s->renaming = false;
    if (s->model == NULL || answer == MESHCORE_TEXT_PROMPT_CANCELLED)
        return;
    const char *had = meshcore_model_alias(s->model, s->key);
    if (answer == MESHCORE_TEXT_PROMPT_EXTRA || text[0] == '\0') {
        if (had != NULL && meshcore_model_set_alias(s->model, s->key, NULL))
            set_status(s, _("Back to the name it advertises."), false);
    } else if (had != NULL && strcmp(had, text) == 0) {
        return;
    } else if (meshcore_model_set_alias(s->model, s->key, text)) {
        set_status(s, _("Name kept on this Tab5 only: nothing is sent on the air."), false);
    } else {
        set_status(s, _("Not kept: 128 names given already, or characters not allowed."), true);
    }
    fill(s);
}

static void rename_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    const meshcore_node_t *n = s->model ? meshcore_model_find_node(s->model, s->key) : NULL;
    if (n == NULL)
        return;
    const char *alias = meshcore_model_alias(s->model, s->key);
    char note[256], title[96];
    if (n->name[0] != '\0')
        snprintf(note, sizeof(note), _("Only on this Tab5, never sent on the air. It advertises “%s”: that name stays shown in small."),
                 n->name);
    else
        snprintf(note, sizeof(note), "%s", _("Only on this Tab5, never sent on the air."));
    snprintf(title, sizeof(title), "%s", _(LV_SYMBOL_EDIT "  RENAME"));
    meshcore_text_prompt_t p = {
        .title = title,
        .note = note,
        .text = alias != NULL ? alias : n->name,
        .placeholder = n->name[0] != '\0' ? n->name : NULL,
        .extra = alias != NULL ? (s->compact ? _("ADVERTISED") : _("ADVERTISED NAME")) : NULL,
        .max_bytes = MESHCORE_MODEL_NAME_SIZE - 1U,
        .allow_empty = true, /* nothing: back to the advertised name */
    };
    s->renaming = true;
    if (meshcore_text_prompt_open(lv_obj_get_parent(s->scrim), s->compact, &p, rename_done, s) == NULL) {
        s->renaming = false;
        set_status(s, _("Not enough memory to open the keyboard."), true);
    }
}

/* 1.2.0: the repeater's administration, over this sheet. */
static void admin_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->admin_sheet == NULL) { /* made at the first use: its fields and console cost memory */
        s->admin_sheet = meshcore_admin_sheet_create(lv_obj_get_parent(s->scrim), s->compact);
        meshcore_admin_sheet_bind_model(s->admin_sheet, s->model);
    }
    if (!meshcore_admin_sheet_open(s->admin_sheet, s->key))
        set_status(s, _("Not enough memory to open the administration."), true);
}

/* 1.2.1: antenna pointing on this repeater, over this sheet. */
static void point_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (s->point_sheet == NULL) {
        s->point_sheet = meshcore_pointing_sheet_create(lv_obj_get_parent(s->scrim), s->compact);
        meshcore_pointing_sheet_bind_model(s->point_sheet, s->model);
    }
    if (!meshcore_pointing_sheet_open(s->point_sheet, s->key))
        set_status(s, _("Not enough memory to open the antenna pointing."), true);
}

static void on_map_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    const meshcore_node_t *n = s->model != NULL ? meshcore_model_find_node(s->model, s->key) : NULL;
    if (n == NULL || !n->has_path || n->path_hops == 0)
        return;
    meshcore_path_t path;
    meshcore_path_resolve(s->model, n->path, n->path_hash_size, n->path_hops, &path);
    if (n->has_location) {
        path.has_end = true;
        path.end = (meshcore_geo_point_t){n->latitude_e6 / 1e6, n->longitude_e6 / 1e6};
        snprintf(path.end_name, sizeof(path.end_name), "%s", meshcore_model_node_name(s->model, n));
    }
    char title[96];
    snprintf(title, sizeof(title), _("Route to %s: %u repeater(s), %u on the map"), meshcore_model_node_name(s->model, n),
             (unsigned)path.count,
             (unsigned)path.placed);
    meshcore_node_sheet_close(s->scrim);
    meshcore_map_show_path(&path, title);
}

static void close_clicked(lv_event_t *e) { meshcore_node_sheet_close(((sheet_t *)lv_event_get_user_data(e))->scrim); }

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
    if (s != NULL && s->renaming)
        meshcore_text_prompt_cancel(); /* its answer would come to a freed sheet */
    lv_free(lv_obj_get_user_data(scrim));
    lv_obj_set_user_data(scrim, NULL);
}

static lv_obj_t *button(sheet_t *s, lv_obj_t *parent, const char *label, bool primary, lv_obj_t **text_out,
                        lv_event_cb_t cb)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_t *l = b ? lv_label_create(b) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_clickable(b, true);
    lv_obj_set_size(b, LV_SIZE_CONTENT, s->compact ? 36 : 46);
    lv_obj_set_flex_grow(b, primary ? 1 : 0);
    lv_obj_set_style_pad_hor(b, s->compact ? 10 : 20, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x6F55A0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_label_set_text(l, label);
    lv_obj_set_style_text_font(l, meshcore_typography_controls(), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_letter_space(l, s->compact ? 0 : 2, 0);
    lv_obj_center(l);
    if (text_out != NULL)
        *text_out = l;
    return b;
}

lv_obj_t *meshcore_node_sheet_create(lv_obj_t *workspace, bool compact)
{
    sheet_t *s = lv_zalloc(sizeof(*s));
    lv_obj_t *scrim = s ? lv_obj_create(workspace) : NULL;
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
    s->scrim = scrim;
    s->compact = compact;
    meshcore_ui_surface(scrim);
    lv_obj_set_floating(scrim, true);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 190, 0);
    s->card = lv_obj_create(scrim);
    if (s->card == NULL || lv_obj_add_event_cb(scrim, scrim_clicked, LV_EVENT_CLICKED, NULL) == NULL)
        goto fail;
    meshcore_ui_surface(s->card);
    /* 0.9.26: wider with the large text, its buttons on one line. */
    lv_obj_set_size(s->card, compact ? lv_pct(94) : meshcore_typography_large() ? 680 : 560, LV_SIZE_CONTENT);
    /* 0.9.44: never taller than the page (a trace-route, the advertised
     * name, a second row of buttons): it scrolls instead. */
    lv_obj_set_style_max_height(s->card, lv_pct(96), 0);
    meshcore_ui_scroller(s->card);
    lv_obj_center(s->card);
    lv_obj_set_flex_flow(s->card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->card, compact ? 12 : 24, 0);
    lv_obj_set_style_pad_row(s->card, compact ? 6 : 12, 0);
    lv_obj_set_style_radius(s->card, 16, 0);
    lv_obj_set_style_border_width(s->card, 1, 0);
    lv_obj_set_style_border_color(s->card, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->card, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->card, LV_OPA_COVER, 0);
    meshcore_ui_shadow(s->card, 40, 0);
    lv_obj_set_style_shadow_color(s->card, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->card, 70, 0);
    const lv_font_t *small = compact ? meshcore_typography_micro() : meshcore_typography_mono();
    s->title = text(s->card, meshcore_typography_navigation(compact ? 320 : 1280), 0xF4EEFF);
    s->facts = text(s->card, small, 0xB9B0CF);
    s->details = s->facts ? text(s->card, small, 0xD8C8F4) : NULL; /* 0.9.49 */
    s->answer = s->details ? text(s->card, small, 0x7CF0C0) : NULL;
    s->route = s->answer ? text(s->card, small, 0xC9B6FF) : NULL;
    if (s->route == NULL)
        goto fail;
    lv_obj_set_style_text_line_space(s->route, compact ? 2 : 5, 0);
    lv_obj_set_style_pad_all(s->route, compact ? 6 : 10, 0);
    lv_obj_set_style_border_width(s->route, 1, 0);
    lv_obj_set_style_border_color(s->route, lv_color_hex(0x4A3A72), 0);
    lv_obj_set_style_radius(s->route, 8, 0);
    s->status = text(s->card, small, 0x9D96B3);
    lv_obj_t *row = s->status ? lv_obj_create(s->card) : NULL;
    if (row == NULL)
        goto fail;
    lv_obj_set_style_text_line_space(s->facts, compact ? 2 : 5, 0);
    lv_obj_set_style_text_line_space(s->details, compact ? 2 : 5, 0);
    lv_obj_set_style_pad_left(s->details, compact ? 6 : 10, 0);
    lv_obj_set_style_border_side(s->details, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(s->details, 2, 0);
    lv_obj_set_style_border_color(s->details, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_hidden(s->details, true);
    lv_obj_set_style_text_line_space(s->answer, compact ? 2 : 5, 0);
    lv_obj_set_style_pad_all(s->answer, compact ? 6 : 10, 0);
    lv_obj_set_style_border_width(s->answer, 1, 0);
    lv_obj_set_style_border_color(s->answer, lv_color_hex(0x2E5A4C), 0);
    lv_obj_set_style_radius(s->answer, 8, 0);
    meshcore_ui_surface(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_style_margin_top(row, compact ? 2 : 6, 0);
    s->close = button(s, row, _("CLOSE"), false, NULL, close_clicked);
    s->request = s->close ? button(s, row, _("ASK FOR STATUS"), true, &s->request_label, request_clicked) : NULL;

    /* The favourite mark on its own line, above the other buttons. */
    lv_obj_t *fav_row = s->request ? lv_obj_create(s->card) : NULL;
    s->favourite = fav_row ? button(s, fav_row, _("ADD TO FAVORITES"), false, &s->favourite_label, favourite_clicked)
                           : NULL;
    s->trace = s->favourite ? button(s, fav_row, compact ? _("TRACE") : _("TRACE-ROUTE"), false, &s->trace_label,
                                     trace_clicked)
                            : NULL;
    s->on_map = s->trace ? button(s, fav_row, compact ? LV_SYMBOL_GPS : _(LV_SYMBOL_GPS "  ON THE MAP"), false, NULL,
                                  on_map_clicked)
                         : NULL; /* 0.9.41 */
    s->rename = s->on_map ? button(s, fav_row, compact ? LV_SYMBOL_EDIT : _(LV_SYMBOL_EDIT "  RENAME"), false, NULL,
                                   rename_clicked)
                          : NULL; /* 0.9.44 */
    /* Short labels, no icon: six buttons on two lines, even 1024 px wide (1.2.1). */
    s->admin = s->rename ? button(s, fav_row, _("ADMIN"), false,
                                  NULL, admin_clicked)
                         : NULL; /* 1.2.0 */
    s->point = s->admin ? button(s, fav_row, _("AIM"), false,
                                 NULL, point_clicked)
                        : NULL; /* 1.2.1 */
    if (s->point == NULL)
        goto fail;
    meshcore_ui_surface(fav_row);
    lv_obj_set_size(fav_row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(fav_row, LV_FLEX_FLOW_ROW_WRAP); /* 0.9.44: four buttons, a second line if needed */
    lv_obj_set_style_pad_column(fav_row, 8, 0);
    lv_obj_set_style_pad_row(fav_row, 8, 0);
    lv_obj_move_to_index(fav_row, lv_obj_get_index(row));
    lv_obj_set_style_border_color(s->favourite, lv_color_hex(0xF5B142), LV_STATE_CHECKED);
    lv_obj_set_style_text_color(s->favourite, lv_color_hex(0xF5B142), LV_STATE_CHECKED);
    lv_obj_move_to_index(s->details, -1); /* 0.9.49: last, under the buttons: they stay in reach */
    set_status(s, NULL, false);
    lv_obj_set_hidden(scrim, true);
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the node sheet");
    lv_obj_delete(scrim);
    return NULL;
}

void meshcore_node_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    meshcore_node_sheet_close(sheet);
    s->model = model;
    meshcore_admin_sheet_bind_model(s->admin_sheet, model);
    meshcore_pointing_sheet_bind_model(s->point_sheet, model);
}

static void close_overlay(void *user) { meshcore_node_sheet_close(user); }
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, NULL};

bool meshcore_node_sheet_open(lv_obj_t *sheet, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    sheet_t *s = state(sheet);
    if (s == NULL || key == NULL || s->model == NULL || meshcore_model_find_node(s->model, key) == NULL)
        return false;
    if (memcmp(s->key, key, sizeof(s->key)) != 0)
        s->waiting = s->adopting = s->tracing = false; /* a request for another node goes on unseen */
    memcpy(s->key, key, sizeof(s->key));
    set_status(s, NULL, false);
    lv_obj_set_hidden(sheet, false);
    lv_obj_move_foreground(sheet);
    meshcore_overlay_shown(sheet, &overlay_ops, sheet);
    fill(s);
    return true;
}

void meshcore_node_sheet_close(lv_obj_t *sheet)
{
    if (state(sheet) != NULL) {
        meshcore_admin_sheet_close(state(sheet)->admin_sheet);
        meshcore_pointing_sheet_close(state(sheet)->point_sheet);
        lv_obj_set_hidden(sheet, true);
        meshcore_overlay_hidden(sheet);
    }
}

void meshcore_node_sheet_update(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL || lv_obj_is_hidden(sheet))
        return;
    meshcore_admin_sheet_update(s->admin_sheet);
    if (s->waiting && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_status_state(s->model);
        if (st == MESHCORE_ACTION_IDLE) {
            s->waiting = false;
            set_status(s, NULL, false);
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->waiting = false;
            static const char *const why[] = {
                [MESHCORE_STATUS_FAIL_NONE] = N_("No answer from the node."),
                [MESHCORE_STATUS_FAIL_NO_ANSWER] = N_("No answer from the node in time: out of range, or message lost. Try again."),
                [MESHCORE_STATUS_FAIL_LOGIN_REFUSED] = N_("The node refuses guest login: it asks for a password."),
                [MESHCORE_STATUS_FAIL_NOT_CONTACT] = N_("This node is not in the radio contacts: add it first."),
                [MESHCORE_STATUS_FAIL_NO_RADIO] = N_("No radio module."),
            };
            meshcore_status_failure_t f = meshcore_model_status_failure(s->model);
            set_status(s, _(why[f <= MESHCORE_STATUS_FAIL_NO_RADIO ? f : MESHCORE_STATUS_FAIL_NONE]), true);
        }
    }
    if (s->tracing && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_trace_state(s->model);
        if (st == MESHCORE_ACTION_IDLE) {
            s->tracing = false;
            set_status(s, NULL, false);
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->tracing = false;
            set_status(s, meshcore_node_trace_failure_text(meshcore_model_trace_failure(s->model)), true);
        }
    }
    if (s->adopting && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_contact_state(s->model);
        if (st == MESHCORE_ACTION_IDLE) {
            s->adopting = false;
            set_status(s, _("Added to the radio contacts: it stays there, even after a restart."), false);
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->adopting = false;
            set_status(s, _("The radio did not add it (list full, or key to hear again): try again after its next advert."),
                       true);
        }
    }
    fill(s);
}

bool meshcore_node_sheet_snapshot(lv_obj_t *sheet, meshcore_node_sheet_snapshot_t *out)
{
    sheet_t *s = state(sheet);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->shown = !lv_obj_is_hidden(sheet);
    out->waiting = s->waiting;
    memcpy(out->key, s->key, sizeof(out->key));
    snprintf(out->title, sizeof(out->title), "%s", lv_label_get_text(s->title));
    snprintf(out->facts, sizeof(out->facts), "%s", lv_label_get_text(s->facts));
    snprintf(out->answer, sizeof(out->answer), "%s", lv_label_get_text(s->answer));
    out->answered = out->answer[0] != '\0';
    if (s->failed)
        snprintf(out->error, sizeof(out->error), "%s", lv_label_get_text(s->status));
    out->request = s->request;
    out->close = s->close;
    out->favourite = s->favourite;
    const meshcore_node_t *n = s->model ? meshcore_model_find_node(s->model, s->key) : NULL;
    out->add_contact = n != NULL && n->pending;
    out->adding = s->adopting;
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(s->status));
    out->trace = s->trace;
    out->on_map = s->on_map != NULL && !lv_obj_is_hidden(s->on_map) ? s->on_map : NULL;
    out->rename = s->rename;
    out->admin = s->admin != NULL && !lv_obj_is_hidden(s->admin) ? s->admin : NULL;
    out->admin_sheet = s->admin_sheet;
    out->point = s->point != NULL && !lv_obj_is_hidden(s->point) ? s->point : NULL;
    out->point_sheet = s->point_sheet;
    out->tracing = s->tracing;
    snprintf(out->route, sizeof(out->route), "%s", lv_label_get_text(s->route));
    snprintf(out->details, sizeof(out->details), "%s", lv_label_get_text(s->details));
    return true;
}
