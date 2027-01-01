#include "meshcore_message_info.h"
#include "meshcore_map.h"
#include "meshcore_messages.h"
#include "meshcore_node_sheet.h"
#include "meshcore_overlay.h"
#include "meshcore_statusbar.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "app/meshcore_i18n.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

/* ---- What is known of a message (pure, tested) ------------------------- */

static void snr_text(int8_t quarter_db, char *out, size_t size)
{
    int tenths = quarter_db * 10 / 4, a = tenths < 0 ? -tenths : tenths;
    snprintf(out, size, "%s%d%c%d dB", tenths < 0 ? "−" : "", a / 10, meshcore_i18n_decimal(), a % 10);
}

static void append(char *out, size_t size, size_t *used, const char *fmt, ...)
{
    if (*used >= size)
        return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out + *used, size - *used, fmt, ap);
    va_end(ap);
    if (n > 0)
        *used = *used + (size_t)n < size ? *used + (size_t)n : size - 1U;
}

/* The sender as a node: a DM's or room's contact, or in a channel the node
 * with that name (a client first). */
static const meshcore_node_t *sender_node(const meshcore_model_t *m, const meshcore_conversation_t *c,
                                          const meshcore_message_t *msg)
{
    if (c->type != MESHCORE_CONVERSATION_CHANNEL)
        return meshcore_model_find_node(m, c->key);
    const meshcore_node_t *found = NULL;
    for (size_t i = 0; i < meshcore_model_node_count(m); ++i) {
        const meshcore_node_t *n = meshcore_model_node(m, i);
        if (strcmp(n->name, msg->sender) == 0 && (found == NULL || n->type == MESHCORE_NODE_CHAT))
            found = n;
    }
    return found;
}

static const meshcore_message_t *message_of(const meshcore_model_t *m, uint32_t id, const meshcore_conversation_t **c)
{
    size_t index = 0;
    const meshcore_message_t *msg = m != NULL ? meshcore_model_find_message(m, id, &index) : NULL;
    *c = msg != NULL ? meshcore_model_conversation(m, index) : NULL;
    return *c != NULL ? msg : NULL;
}

static void hm_of(uint32_t minutes, char *out, size_t size)
{
    minutes %= 24U * 60U;
    meshcore_statusbar_hm_text(minutes / 60U, minutes % 60U, out, size);
}

bool meshcore_message_info_describe(const meshcore_model_t *m, uint32_t id, meshcore_message_info_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    const meshcore_conversation_t *c = NULL;
    const meshcore_message_t *msg = message_of(m, id, &c);
    if (msg == NULL)
        return false;
    size_t conv = 0;
    (void)meshcore_model_find_message(m, id, &conv);
    out->received = msg->status == MESHCORE_MESSAGE_RECEIVED;
    uint8_t hour = 0, minute = 0;
    uint32_t days = 0;
    bool clock = meshcore_model_message_clock(m, msg, &hour, &minute, &days);
    char hm[16] = "";
    if (clock)
        meshcore_statusbar_hm_text(hour, minute, hm, sizeof(hm));

    if (out->received) {
        snprintf(out->from, sizeof(out->from), "%s",
                 c->type == MESHCORE_CONVERSATION_DIRECT || msg->sender[0] == '\0' ? meshcore_model_conversation_name(m, c)
                                                                             : meshcore_model_sender_name(m, msg->sender));
        if (clock)
            snprintf(out->arrived, sizeof(out->arrived), days == 0 ? "%s" : days == 1 ? _("yesterday %s") : _("%s, %u d ago"),
                     hm, (unsigned int)days);
        /* The sender's clock: how long before it arrived. */
        if (msg->sent_epoch != 0 && msg->epoch != 0) {
            int64_t delay = (int64_t)msg->epoch - (int64_t)msg->sent_epoch;
            if (delay >= 0 && delay <= 3600 && clock) {
                char at[16];
                uint32_t then = (uint32_t)(hour * 60U + minute + 24U * 60U - (uint32_t)(delay / 60));
                hm_of(then, at, sizeof(at));
                if (delay < 60)
                    snprintf(out->sent, sizeof(out->sent), _("%s, %u s before it arrived"), at, (unsigned int)delay);
                else
                    snprintf(out->sent, sizeof(out->sent), _("%s, %u min before it arrived"), at,
                             (unsigned int)(delay / 60));
            } else {
                snprintf(out->sent, sizeof(out->sent), "%s", _("the sender's clock is not on time"));
            }
        }
        if (msg->direct_route)
            snprintf(out->route, sizeof(out->route), "%s", _("Direct route (a path already known)"));
        else if (msg->has_hops && msg->hops == 0)
            snprintf(out->route, sizeof(out->route), "%s", _("Heard straight from the sender, no repeater"));
        else if (msg->has_hops)
            snprintf(out->route, sizeof(out->route), _("By flood, through %u repeater(s)"), (unsigned int)msg->hops);
        else
            snprintf(out->route, sizeof(out->route), "%s", _("Unknown"));
        size_t used = 0;
        char snr[16];
        if (msg->has_snr) {
            snr_text(msg->snr_quarter_db, snr, sizeof(snr));
            append(out->signal, sizeof(out->signal), &used, _("SNR %s"), snr);
        }
        if (msg->has_rssi)
            append(out->signal, sizeof(out->signal), &used, used > 0 ? _(" • RSSI %d dBm") : _("RSSI %d dBm"),
                   (int)msg->rssi);
        if (msg->relays > 0)
            snprintf(out->heard, sizeof(out->heard), _("%u time(s) by the radio"), (unsigned int)msg->relays);
    } else {
        const char *self = meshcore_model_self_name(m);
        snprintf(out->from, sizeof(out->from), self != NULL && self[0] != '\0' ? _("You (%s)") : _("You"), self);
        if (clock)
            snprintf(out->sent, sizeof(out->sent), days == 0 ? "%s" : days == 1 ? _("yesterday %s") : _("%s, %u d ago"),
                     hm, (unsigned int)days);
        char status[MESHCORE_MESSAGES_STATUS_SIZE];
        meshcore_messages_status_text(m, conv, msg, status);
        snprintf(out->status, sizeof(out->status), "%s", status);
        if (c->type == MESHCORE_CONVERSATION_CHANNEL)
            snprintf(out->route, sizeof(out->route), "%s", _("Broadcast on the channel, by flood"));
        else
            snprintf(out->route, sizeof(out->route), "%s", _("To its recipient, by the route the radio knows"));
        if (msg->relays > 0)
            snprintf(out->heard, sizeof(out->heard), _("relayed %u time(s), heard back here"), (unsigned int)msg->relays);
    }

    /* The repeaters of each way, in the order they passed it on. */
    const meshcore_node_t *sender = sender_node(m, c, msg);
    for (size_t w = 0; w < msg->relay_paths && w < MESHCORE_MODEL_RELAY_PATHS; ++w) {
        const meshcore_relay_path_t *rp = &msg->paths[w];
        meshcore_path_t path;
        meshcore_path_resolve(m, rp->hashes, rp->hash_size, rp->hash_count, &path);
        char *way = out->way[out->ways++];
        size_t used = 0;
        append(way, MESHCORE_MESSAGE_INFO_WAY, &used, out->received ? _("From %s") : _("From here"), out->from);
        for (size_t h = 0; h < path.count; ++h)
            append(way, MESHCORE_MESSAGE_INFO_WAY, &used, _("\n%u. %s"), (unsigned int)(h + 1U), path.hops[h].name);
        char snr[16];
        snr_text(rp->snr_quarter_db, snr, sizeof(snr));
        append(way, MESHCORE_MESSAGE_INFO_WAY, &used, out->received ? _("\nThen here, at %s") : _("\nHeard back here, at %s"),
               snr);
    }
    out->can_map = out->ways > 0;
    if (sender != NULL && out->received) {
        out->can_trace = true;
        memcpy(out->trace_key, sender->key, MESHCORE_MODEL_KEY_PREFIX);
    } else if (!out->received && c->type != MESHCORE_CONVERSATION_CHANNEL && meshcore_model_find_node(m, c->key) != NULL) {
        out->can_trace = true; /* a DM or room sent: the route to its recipient */
        memcpy(out->trace_key, c->key, MESHCORE_MODEL_KEY_PREFIX);
    }

    if (msg->restored)
        snprintf(out->note, sizeof(out->note), "%s",
                 _("Read back from the history: the radio's details of it are not kept after a restart."));
    else if (out->received && msg->direct_route)
        snprintf(out->note, sizeof(out->note), "%s",
                 _("It came along a direct route: such a packet carries no list of repeaters. TRACE-ROUTE shows the route to the sender."));
    else if (out->received && msg->has_hops && msg->hops > 0 && out->ways == 0)
        snprintf(out->note, sizeof(out->note), "%s",
                 _("Its packet was not found in the radio's receive log: the repeaters it came through are not known."));
    else if (out->received && !out->can_trace && c->type == MESHCORE_CONVERSATION_CHANNEL)
        snprintf(out->note, sizeof(out->note), "%s",
                 _("The sender is not among the nodes heard: no trace-route to it yet."));
    return true;
}

bool meshcore_message_info_path(const meshcore_model_t *m, uint32_t id, size_t way, meshcore_path_t *out)
{
    const meshcore_conversation_t *c = NULL;
    const meshcore_message_t *msg = message_of(m, id, &c);
    if (msg == NULL || out == NULL || way >= msg->relay_paths)
        return false;
    const meshcore_relay_path_t *rp = &msg->paths[way];
    bool received = msg->status == MESHCORE_MESSAGE_RECEIVED;
    uint8_t hashes[MESHCORE_MODEL_RELAY_PATH_BYTES];
    size_t n = rp->hash_count, size = rp->hash_size;
    /* Received: the repeaters from the sender's side; the map goes from here. */
    for (size_t h = 0; h < n; ++h)
        memcpy(hashes + h * size, rp->hashes + (received ? n - 1U - h : h) * size, size);
    meshcore_path_resolve(m, hashes, rp->hash_size, rp->hash_count, out);
    out->has_snr = true;
    out->snr_quarter_db = rp->snr_quarter_db;
    const meshcore_node_t *sender = received ? sender_node(m, c, msg) : NULL;
    if (sender != NULL && sender->has_location) {
        out->has_end = true;
        out->end.latitude = sender->latitude_e6 / 1e6;
        out->end.longitude = sender->longitude_e6 / 1e6;
        snprintf(out->end_name, sizeof(out->end_name), "%s", sender->name);
    }
    return true;
}

/* ---- The sheet ---------------------------------------------------------- */

typedef struct {
    meshcore_model_t *model;
    uint32_t id;
    bool compact, tracing, traced;
    lv_obj_t *scrim, *panel, *body;
    lv_obj_t *rows[7], *values[7];
    lv_obj_t *ways_title, *ways, *note, *map, *trace, *trace_text, *close;
    lv_timer_t *timer;
    meshcore_message_info_t info;
    char trace_line[640];
} info_t;

static info_t *current;

static lv_obj_t *label(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, value);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static lv_obj_t *plain(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    if (o != NULL) {
        meshcore_ui_surface(o);
        lv_obj_set_clickable(o, false);
        lv_obj_set_scrollable(o, false);
    }
    return o;
}

static lv_obj_t *action(info_t *s, lv_obj_t *parent, const char *text, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_obj_create(parent);
    if (b == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_scroll_on_focus(b, false);
    lv_obj_set_size(b, LV_SIZE_CONTENT, s->compact ? 36 : 48);
    lv_obj_set_style_pad_hor(b, s->compact ? 10 : 18, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1D1430), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x38244E), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 100, LV_STATE_DISABLED);
    lv_obj_t *l = label(b, text, meshcore_typography_controls(), 0xE0CDFC);
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    lv_obj_center(l);
    return b;
}

static void set_text(lv_obj_t *l, const char *text)
{
    if (l != NULL && strcmp(lv_label_get_text(l), text) != 0)
        lv_label_set_text(l, text);
}

static void close_sheet(void *user)
{
    info_t *s = user;
    if (s != NULL && s->scrim != NULL)
        lv_obj_delete(s->scrim); /* the rest goes with it (deleted event) */
}

static const meshcore_overlay_ops_t ops = {close_sheet, NULL};

static void fill(info_t *s)
{
    if (!meshcore_message_info_describe(s->model, s->id, &s->info)) {
        close_sheet(s); /* the message went (deleted, conversation erased) */
        return;
    }
    const meshcore_message_info_t *i = &s->info;
    const char *values[7] = {i->from, i->sent, i->arrived, i->status, i->route, i->signal, i->heard};
    for (size_t k = 0; k < 7; ++k) {
        set_text(s->values[k], values[k]);
        lv_obj_set_hidden(s->rows[k], values[k][0] == '\0');
    }
    char ways[MESHCORE_MESSAGE_INFO_WAY * MESHCORE_MODEL_RELAY_PATHS + 8] = "";
    size_t used = 0;
    for (size_t w = 0; w < i->ways; ++w)
        append(ways, sizeof(ways), &used, w == 0 ? "%s" : "\n\n%s", i->way[w]);
    set_text(s->ways, ways);
    lv_obj_set_hidden(s->ways, i->ways == 0);
    lv_obj_set_hidden(s->ways_title, i->ways == 0);
    set_text(s->note, i->note);
    lv_obj_set_hidden(s->note, i->note[0] == '\0');
    lv_obj_set_hidden(s->map, !i->can_map);
    lv_obj_set_hidden(s->trace, !i->can_trace);
    lv_obj_set_state(s->trace, LV_STATE_DISABLED,
                     s->tracing || meshcore_model_link(s->model) != MESHCORE_LINK_CONNECTED);
    /* The trace-route: running, answered or failed. */
    if (s->tracing) {
        meshcore_action_state_t st = meshcore_model_trace_state(s->model);
        if (st == MESHCORE_ACTION_IDLE) {
            s->tracing = false;
            s->traced = true;
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->tracing = false;
            snprintf(s->trace_line, sizeof(s->trace_line), "%s",
                     meshcore_node_trace_failure_text(meshcore_model_trace_failure(s->model)));
        }
    }
    if (s->traced) {
        const meshcore_trace_t *t = meshcore_model_node_trace(s->model, i->trace_key);
        if (t != NULL)
            meshcore_node_trace_text(s->model, t, s->trace_line, sizeof(s->trace_line));
    }
    set_text(s->trace_text, s->trace_line);
    lv_obj_set_hidden(s->trace_text, s->trace_line[0] == '\0');
}

static void tick(lv_timer_t *t) { fill(lv_timer_get_user_data(t)); }

static void scrim_pressed(lv_event_t *e)
{
    info_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) == s->scrim)
        meshcore_overlay_request_close(s->scrim);
}

static void close_clicked(lv_event_t *e) { meshcore_overlay_request_close(((info_t *)lv_event_get_user_data(e))->scrim); }

static void map_clicked(lv_event_t *e)
{
    info_t *s = lv_event_get_user_data(e);
    meshcore_path_t path;
    if (!meshcore_message_info_path(s->model, s->id, 0, &path))
        return;
    char title[96];
    snprintf(title, sizeof(title), _("Path: %u repeater(s), %u on the map"), (unsigned int)path.count,
             (unsigned int)path.placed);
    meshcore_overlay_request_close(s->scrim);
    meshcore_map_show_path(&path, title);
}

static void trace_clicked(lv_event_t *e)
{
    info_t *s = lv_event_get_user_data(e);
    if (s->tracing || !s->info.can_trace)
        return;
    s->traced = false;
    if (!meshcore_model_request_trace(s->model, s->info.trace_key)) {
        snprintf(s->trace_line, sizeof(s->trace_line), "%s", _("A trace-route is already running, try again in a moment."));
    } else {
        s->tracing = true;
        snprintf(s->trace_line, sizeof(s->trace_line), "%s", _("Trace-route sent, waiting for it to come back…"));
    }
    fill(s);
}

static void deleted(lv_event_t *e)
{
    info_t *s = lv_event_get_user_data(e);
    meshcore_overlay_hidden(s->scrim);
    if (s->timer != NULL)
        lv_timer_delete(s->timer);
    if (current == s)
        current = NULL;
    free(s);
}

lv_obj_t *meshcore_message_info_open(lv_obj_t *parent, meshcore_model_t *model, uint32_t id)
{
    if (parent == NULL || model == NULL || meshcore_model_find_message(model, id, NULL) == NULL)
        return NULL;
    if (current != NULL)
        close_sheet(current);
    info_t *s = calloc(1, sizeof(*s));
    if (s == NULL)
        return NULL;
    s->model = model;
    s->id = id;
    s->compact = meshcore_ui_compact(parent);
    bool c = s->compact;
    s->scrim = lv_obj_create(parent);
    if (s->scrim == NULL) {
        free(s);
        return NULL;
    }
    meshcore_ui_surface(s->scrim);
    lv_obj_set_floating(s->scrim, true);
    lv_obj_set_size(s->scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s->scrim, 0, 0);
    lv_obj_set_style_bg_color(s->scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->scrim, 175, 0);
    lv_obj_set_clickable(s->scrim, true);
    lv_obj_add_event_cb(s->scrim, deleted, LV_EVENT_DELETE, s);
    lv_obj_add_event_cb(s->scrim, scrim_pressed, LV_EVENT_CLICKED, s);
    current = s;

    lv_obj_t *p = s->panel = lv_obj_create(s->scrim);
    if (p == NULL)
        goto fail;
    meshcore_ui_surface(p);
    lv_obj_set_clickable(p, true); /* a press in it does not close it */
    lv_obj_set_size(p, c ? lv_pct(96) : 640, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(p, lv_pct(94), 0);
    lv_obj_center(p);
    lv_obj_set_style_radius(p, 14, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(p, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(p, 250, 0);
    lv_obj_set_style_pad_all(p, c ? 10 : 20, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(p, c ? 6 : 10, 0);
    lv_obj_set_scrollable(p, true);
    lv_obj_set_scroll_dir(p, LV_DIR_VER);
    meshcore_ui_scroller(p);
    meshcore_ui_shadow(p, 28, 0);
    lv_obj_set_style_shadow_color(p, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(p, 160, 0);

    lv_obj_t *title = label(p, _(""
                                       LV_SYMBOL_LIST
                                       "  Message info"), meshcore_typography_controls(), /* has the LVGL symbols */
                            0xF3EFFF);
    if (title == NULL)
        goto fail;
    static const char *const names[7] = {N_("From"), N_("Sent"), N_("Received"), N_("State"),
                                         N_("Route"), N_("Signal"), N_("Heard")};
    const lv_font_t *body = c ? meshcore_typography_micro() : meshcore_typography_mono();
    for (size_t k = 0; k < 7; ++k) {
        lv_obj_t *row = s->rows[k] = plain(p);
        if (row == NULL)
            goto fail;
        lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, 12, 0);
        lv_obj_t *name = label(row, _(names[k]), body, 0x8F84A8);
        s->values[k] = label(row, "", body, 0xECE4FB);
        if (name == NULL || s->values[k] == NULL)
            goto fail;
        lv_obj_set_width(name, c ? 72 : 130);
        lv_obj_set_flex_grow(s->values[k], 1);
        lv_label_set_long_mode(s->values[k], LV_LABEL_LONG_MODE_WRAP);
    }
    s->ways_title = label(p, _("Repeaters it came through"), body, 0xF2D2A0);
    s->ways = label(p, "", body, 0xECE4FB);
    s->note = label(p, "", body, 0x9C90B4);
    lv_obj_t *actions = plain(p);
    if (s->ways_title == NULL || s->ways == NULL || s->note == NULL || actions == NULL)
        goto fail;
    lv_obj_set_width(s->ways, lv_pct(100));
    lv_label_set_long_mode(s->ways, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->note, lv_pct(100));
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_size(actions, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(actions, 10, 0);
    lv_obj_set_style_pad_row(actions, 8, 0);
    lv_obj_set_style_pad_top(actions, 4, 0);
    s->map = action(s, actions, c ? _(""
                                         LV_SYMBOL_GPS
                                         "  MAP")
                                  : _(""
                                      LV_SYMBOL_GPS
                                      "  PATH ON THE MAP"), map_clicked);
    s->trace = action(s, actions, c ? _("TRACE") : _("TRACE-ROUTE"), trace_clicked);
    s->close = action(s, actions, _("CLOSE"), close_clicked);
    s->trace_text = label(p, "", body, 0xC9B8EE);
    if (s->map == NULL || s->trace == NULL || s->close == NULL || s->trace_text == NULL)
        goto fail;
    lv_obj_set_width(s->trace_text, lv_pct(100));
    lv_label_set_long_mode(s->trace_text, LV_LABEL_LONG_MODE_WRAP);
    /* A trace-route of the sender already done: shown at once. */
    meshcore_message_info_describe(model, id, &s->info);
    s->traced = s->info.can_trace && meshcore_model_node_trace(model, s->info.trace_key) != NULL;
    fill(s);
    if (current != s) /* closed while filling: the message went */
        return NULL;
    s->timer = lv_timer_create(tick, 400, s);
    meshcore_overlay_shown(s->scrim, &ops, s);
    return s->scrim;
fail:
    lv_obj_delete(s->scrim);
    return NULL;
}

lv_obj_t *meshcore_message_info_current(void) { return current != NULL ? current->scrim : NULL; }

bool meshcore_message_info_snapshot(lv_obj_t *sheet, meshcore_message_info_snapshot_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    if (current == NULL || sheet != current->scrim)
        return false;
    out->shown = true;
    out->id = current->id;
    out->map = lv_obj_is_hidden(current->map) ? NULL : current->map;
    out->trace = lv_obj_is_hidden(current->trace) ? NULL : current->trace;
    out->close = current->close;
    out->trace_text = current->trace_line;
    out->info = &current->info;
    return true;
}
