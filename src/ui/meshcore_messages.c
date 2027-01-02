#include "meshcore_messages.h"
#include "meshcore_map.h"
#include "meshcore_message_info.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_channel.h"
#include "app/meshcore_quick_replies.h"
#include "meshcore_channel_sheet.h"
#include "meshcore_home.h"
#include "meshcore_field.h"
#include "meshcore_keyboard.h"
#include "meshcore_share.h"
#include "meshcore_scanner.h"
#include "meshcore_statusbar.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

/* Card order on the Messages page: CHANNELS, DM, ROOMS. */
static const meshcore_conversation_type_t card_types[3] = {
    MESHCORE_CONVERSATION_CHANNEL, MESHCORE_CONVERSATION_DIRECT, MESHCORE_CONVERSATION_ROOM};

/* Delivery ticks, as in text messaging: one when transmitted, two when a
 * DM is acknowledged. MeshCore has no read receipt, so there is no "lu". */
#define TICK LV_SYMBOL_OK

typedef struct {
    lv_obj_t *workspace, *list;
    /* Conversation view, children of the workspace stage. */
    lv_obj_t *chat, *name, *meta, *history, *input, *count, *send, *keyboard, *scrim, *menu, *menu_bubble;
    lv_obj_t *quick, *replies; /* 0.9.44: the quick replies button and its list */
    lv_obj_t *where, *note;    /* 1.2.2: my position into the input; a short note over the composer */
    lv_timer_t *note_timer;
    lv_obj_t *reply_items[MESHCORE_QUICK_REPLIES_MAX];
    bool replies_open;
    lv_obj_t *menu_resend, *menu_delete, *menu_hint; /* the message menu's items */
    lv_obj_t *menu_path, *menu_info; /* 0.9.41: the path on the map */
    lv_obj_t *menu_reply;            /* 1.0.4 (issue #7): @[sender] in the input */
    bool delete_armed;     /* Supprimer touched once ... */
    uint32_t delete_at;    /* ... at this time */
    /* Conversation menu over the list (long press on a row), in the body. */
    lv_obj_t *sheet_scrim, *sheet, *sheet_menu, *sheet_hint, *sheet_confirm, *confirm_text, *menu_row, *share_item;
    lv_obj_t *remove_item, *confirm_title, *confirm_action; /* delete the conversation itself */
    /* Header actions, channel sheet and sharing card (on the workspace). */
    lv_obj_t *read_all, *add_channel, *channels, *share, *scanner;
    lv_obj_t *chat_share; /* QR button in the head of a channel conversation */
    lv_obj_t *login_note; /* room not logged in: what to do, waiting, refusal */
    bool login, logging;  /* the composer asks the room password; sent */
    meshcore_model_t *model; /* borrowed */
    lv_timer_t *read_timer;  /* deferred "mark as read" (never from a listener) */
    meshcore_conversation_type_t filter;
    size_t conversation, rows, bubbles, limit;
    size_t shown, earlier;   /* messages of the open conversation shown, older ones left out (0.9.16) */
    lv_obj_t *earlier_button;
    bool to_top;             /* after EARLIER MESSAGES: the view at the top, on the older ones */
    size_t row_menu; /* conversation of the list menu, SIZE_MAX when closed */
    bool confirming, removing; /* confirmation shown; of a deletion, not of the history */
    uint32_t list_signature, history_signature, last_id, menu_id;
    bool open, compact;
} messages_t;

static messages_t *state(lv_obj_t *messages) { return messages ? lv_obj_get_user_data(messages) : NULL; }

/* ---- Small helpers ------------------------------------------------------ */

static uint32_t hash(uint32_t h, const void *data, size_t size)
{
    const unsigned char *p = data;
    for (size_t i = 0; i < size; ++i)
        h = (h ^ p[i]) * 16777619U; /* FNV-1a */
    return h;
}
static uint32_t hash_text(uint32_t h, const char *text) { return hash(h, text, strlen(text) + 1U); }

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

/* Plain object used as a container or a touch target. */
static lv_obj_t *box(lv_obj_t *parent, bool clickable)
{
    lv_obj_t *obj = lv_obj_create(parent);
    if (obj == NULL)
        return NULL;
    meshcore_ui_surface(obj);
    lv_obj_set_clickable(obj, clickable);
    if (clickable)
        lv_obj_set_scroll_on_focus(obj, false);
    return obj;
}

static void column(lv_obj_t *obj, int32_t gap)
{
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(obj, gap, 0);
}

static void scroll_to_end(lv_obj_t *obj)
{
    lv_obj_update_layout(obj);
    lv_obj_scroll_to_y(obj, lv_obj_get_scroll_y(obj) + lv_obj_get_scroll_bottom(obj), LV_ANIM_OFF);
}

/* Up to two initials, one per word, whole UTF-8 characters (names are
 * validated by the model). ASCII letters are capitalised. */
static void initials(const char *name, char out[16])
{
    size_t n = 0, words = 0;
    bool start = true;
    const unsigned char *p = (const unsigned char *)name;
    while (*p != '\0' && words < 2) {
        size_t len = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : 4;
        if (*p == ' ') {
            start = true;
            ++p;
            continue;
        }
        if (start) {
            for (size_t k = 0; k < len && p[k] != '\0'; ++k)
                out[n++] = (char)(k == 0 && p[0] >= 'a' && p[0] <= 'z' ? p[0] - 32 : p[k]);
            ++words;
            start = false;
        }
        for (size_t k = 0; k < len && *p != '\0'; ++k)
            ++p;
    }
    out[n] = '\0';
}

/* "14:12", "hier 18:36", "il y a 3 j", or an age when the device clock is
 * unknown. */
static void message_time(const meshcore_model_t *m, const meshcore_message_t *msg, char out[MESHCORE_HOME_TEXT_SIZE])
{
    uint8_t hour = 0, minute = 0;
    uint32_t now = 0, days = 0;
    if (meshcore_model_message_clock(m, msg, &hour, &minute, &days)) {
        if (days > 1)
            snprintf(out, MESHCORE_HOME_TEXT_SIZE, _("%u d ago"), (unsigned int)(days > 999U ? 999U : days));
        else
        {
            char hm[12];
            meshcore_statusbar_hm_text(hour, minute, hm, sizeof(hm)); /* 12 or 24 h, as the clock */
            snprintf(out, MESHCORE_HOME_TEXT_SIZE, "%s%s", days == 1 ? _("yesterday ") : "", hm);
        }
    }
    else if (meshcore_model_now(m, &now))
        meshcore_home_format_age((int32_t)(now - msg->time_ms) < 0 ? 0U : now - msg->time_ms, out);
    else
        snprintf(out, MESHCORE_HOME_TEXT_SIZE, "—");
}

void meshcore_messages_status_text(const meshcore_model_t *m, size_t conversation, const meshcore_message_t *msg,
                                   char out[MESHCORE_MESSAGES_STATUS_SIZE])
{
    out[0] = '\0';
    const meshcore_conversation_t *c = meshcore_model_conversation(m, conversation);
    if (c == NULL || msg == NULL)
        return;
    char when[MESHCORE_HOME_TEXT_SIZE], tries[24] = "";
    unsigned int try_number;
    message_time(m, msg, when);
    if (msg->status != MESHCORE_MESSAGE_RECEIVED && msg->attempts > 1)
        snprintf(tries, sizeof(tries), _(" • %u tries"), (unsigned int)msg->attempts);
    switch (msg->status) {
    case MESHCORE_MESSAGE_RECEIVED:
        if (!msg->has_hops)
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s", when);
        else if (msg->hops == 0)
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • direct"), when);
        else
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • %u hop%s"), when, (unsigned int)msg->hops,
                     meshcore_i18n_plural_s(msg->hops > 1));
        break;
    case MESHCORE_MESSAGE_PENDING:
        /* 0.9.14: a DM sent again by itself after a timeout; the last try
         * floods (the radio forgets the route first). */
        try_number = msg->queued ? msg->attempts + 1U : msg->attempts; /* queued: the next send */
        if (c->type == MESHCORE_CONVERSATION_DIRECT && try_number >= 2U && try_number <= MESHCORE_MODEL_DM_ATTEMPTS)
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE,
                     try_number == MESHCORE_MODEL_DM_ATTEMPTS ? _("%s • try %u of %u, by flood…")
                                                              : _("%s • try %u of %u…"),
                     when, try_number, (unsigned int)MESHCORE_MODEL_DM_ATTEMPTS);
        else
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • sending…%s"), when, tries);
        break;
    case MESHCORE_MESSAGE_DELIVERED: /* two ticks: the recipient acknowledged */
        snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • received "
                                                       TICK
                                                       TICK
                                                       "%s"), when, tries);
        break;
    case MESHCORE_MESSAGE_SENT: /* one tick: left the radio */
        if (msg->unrelayed) /* channel: no repeater passed it on */
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • no relay heard%s • long press to resend"), when,
                     tries);
        else if (msg->relays > 0)
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • broadcast "
                                                           TICK
                                                           " • relayed %u times%s"), when,
                     (unsigned int)msg->relays, tries);
        else
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • %s "
                                                           TICK
                                                           "%s"), when,
                     c->type == MESHCORE_CONVERSATION_DIRECT ? _("sent")
                     : c->type == MESHCORE_CONVERSATION_ROOM ? _("sent to the room") : _("broadcast"),
                     tries);
        break;
    case MESHCORE_MESSAGE_FAILED:
        if (msg->awaiting) /* 0.9.14: sent again when its contact is heard */
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • not received • goes again when %s is heard"), when,
                     meshcore_model_conversation_name(m, c));
        else
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, _("%s • not received%s • long press to resend"), when, tries);
        break;
    }
}

static uint32_t now_of(const meshcore_model_t *m)
{
    uint32_t now = 0;
    meshcore_model_now(m, &now);
    return now;
}

/* ---- Conversation list -------------------------------------------------- */

static void open_clicked(lv_event_t *e);
static void row_long_pressed(lv_event_t *e);

static size_t sorted(const messages_t *s, size_t order[MESHCORE_MODEL_MAX_CONVERSATIONS])
{
    size_t n = 0;
    for (size_t i = 0; s->model != NULL && i < meshcore_model_conversation_count(s->model); ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(s->model, i);
        if (c->type != s->filter)
            continue;
        size_t k = n++; /* newest first */
        while (k > 0 && meshcore_model_conversation(s->model, order[k - 1])->activity < c->activity) {
            order[k] = order[k - 1];
            --k;
        }
        order[k] = i;
    }
    return n;
}

static void preview_text(const meshcore_model_t *m, const meshcore_conversation_t *c, const meshcore_message_t *last,
                         char *out, size_t size)
{
    if (last == NULL)
        snprintf(out, size, "%s", _("No messages"));
    else if (last->status != MESHCORE_MESSAGE_RECEIVED)
        snprintf(out, size, _("You: %s"), last->text);
    else if (c->type == MESHCORE_CONVERSATION_DIRECT)
        snprintf(out, size, "%s", last->text);
    else
        snprintf(out, size, _("%s: %s"), meshcore_model_sender_name(m, last->sender), last->text);
}

static bool add_row(messages_t *s, size_t index, const char *when)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, index);
    const meshcore_message_t *last = c->count ? meshcore_model_message(s->model, index, c->count - 1U) : NULL;
    int32_t height = s->compact ? 54 : 70, size = s->compact ? 34 : 46;
    lv_obj_t *row = box(s->list, true);
    if (row == NULL)
        return false;
    lv_obj_set_size(row, lv_pct(100), height);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0x251D33), 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x9950FF), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, 38, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x9950FF), LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(row, 46, LV_STATE_CHECKED);
    lv_obj_set_user_data(row, (void *)(uintptr_t)index);
    /* Short tap opens; long press opens the conversation menu. CLICKED would
     * also follow a long press, hence SHORT_CLICKED. */
    if (lv_obj_add_event_cb(row, open_clicked, LV_EVENT_SHORT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(row, row_long_pressed, LV_EVENT_LONG_PRESSED, s) == NULL)
        return false;

    lv_obj_t *avatar = box(row, false);
    if (avatar == NULL)
        return false;
    lv_obj_set_size(avatar, size, size);
    lv_obj_set_pos(avatar, s->compact ? 8 : 20, (height - size) / 2);
    lv_obj_set_style_radius(avatar, c->type == MESHCORE_CONVERSATION_DIRECT ? LV_RADIUS_CIRCLE
                                    : c->type == MESHCORE_CONVERSATION_ROOM ? 16 : 9, 0);
    lv_obj_set_style_border_width(avatar, 1, 0);
    lv_obj_set_style_border_color(avatar, lv_color_hex(0x6F55A0), 0);
    lv_obj_set_style_bg_color(avatar, lv_color_hex(0x1A1226), 0);
    lv_obj_set_style_bg_opa(avatar, LV_OPA_COVER, 0);
    char letters[16];
    if (c->type == MESHCORE_CONVERSATION_CHANNEL)
        snprintf(letters, sizeof(letters), "#");
    else
        initials(meshcore_model_conversation_name(s->model, c), letters);
    lv_obj_t *mark = text(avatar, letters, meshcore_typography_navigation(s->compact ? 320 : 1280), 0xD9C4FF);
    if (mark == NULL)
        return false;
    lv_obj_center(mark);

    int32_t x = s->compact ? 50 : 86;
    lv_obj_t *name = text(row, meshcore_model_conversation_name(s->model, c),
                          meshcore_typography_navigation(s->compact ? 320 : 1280), 0xEFE6FF);
    char preview[MESHCORE_MODEL_NAME_SIZE + MESHCORE_MODEL_TEXT_SIZE + 8];
    preview_text(s->model, c, last, preview, sizeof(preview));
    lv_obj_t *line = text(row, preview, meshcore_typography_mono(), 0x9D96B3);
    lv_obj_t *time = text(row, when, meshcore_typography_mono(), 0x8F84A6);
    if (name == NULL || line == NULL || time == NULL)
        return false;
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(line, LV_LABEL_LONG_MODE_DOTS);
    /* One line each: dots need a fixed height, or the label wraps. */
    lv_obj_set_size(name, lv_pct(s->compact ? 55 : 72), lv_font_get_line_height(lv_obj_get_style_text_font(name, 0)));
    lv_obj_set_size(line, lv_pct(s->compact ? 55 : 72), lv_font_get_line_height(lv_obj_get_style_text_font(line, 0)));
    lv_obj_set_pos(name, x, s->compact ? 6 : 10);
    lv_obj_set_pos(line, x, s->compact ? 32 : 43);
    lv_obj_align(time, LV_ALIGN_TOP_RIGHT, s->compact ? -6 : -22, s->compact ? 8 : 14);
    if (c->unread != 0) {
        lv_obj_t *badge = box(row, false);
        char count[8];
        snprintf(count, sizeof(count), "%u", c->unread > 99 ? 99U : (unsigned int)c->unread);
        lv_obj_t *digits = badge ? text(badge, count, meshcore_typography_mono(), 0xFFFFFF) : NULL;
        if (digits == NULL)
            return false;
        lv_obj_set_size(badge, LV_SIZE_CONTENT, 24);
        lv_obj_set_style_min_width(badge, 24, 0);
        lv_obj_set_style_pad_hor(badge, 7, 0);
        lv_obj_set_style_radius(badge, 12, 0);
        lv_obj_set_style_bg_color(badge, lv_color_hex(0x9A5DFF), 0);
        lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
        lv_obj_center(digits);
        lv_obj_align(badge, LV_ALIGN_BOTTOM_RIGHT, s->compact ? -6 : -22, s->compact ? -6 : -11);
    }
    ++s->rows;
    return true;
}

static void build_list(messages_t *s, bool force)
{
    if (s->list == NULL || s->open)
        return; /* hidden behind an open conversation; rebuilt on close */
    size_t order[MESHCORE_MODEL_MAX_CONVERSATIONS];
    size_t n = sorted(s, order);
    char when[MESHCORE_MODEL_MAX_CONVERSATIONS][MESHCORE_HOME_TEXT_SIZE];
    uint32_t h = hash(2166136261U, &s->filter, sizeof(s->filter));
    bool simulated = meshcore_model_is_simulated(s->model);
    h = hash(h, &simulated, sizeof(simulated));
    h = hash(h, &n, sizeof(n));
    for (size_t k = 0; k < n; ++k) {
        const meshcore_conversation_t *c = meshcore_model_conversation(s->model, order[k]);
        const meshcore_message_t *last = c->count ? meshcore_model_message(s->model, order[k], c->count - 1U) : NULL;
        when[k][0] = '\0';
        if (last != NULL) {
            message_time(s->model, last, when[k]);
            h = hash(h, &last->id, sizeof(last->id));
            h = hash(h, &last->status, sizeof(last->status));
        }
        h = hash(h, &order[k], sizeof(order[k]));
        h = hash(h, &c->unread, sizeof(c->unread));
        h = hash_text(h, meshcore_model_conversation_name(s->model, c)); /* 0.9.44: a name given changes it */
        h = hash_text(h, when[k]);
    }
    if (!force && h == s->list_signature)
        return;
    s->list_signature = h;
    if (s->menu_row != NULL) /* about to be deleted; the menu itself stays */
        s->menu_row = NULL;
    lv_obj_clean(s->list);
    s->rows = 0;
    for (size_t k = 0; k < n; ++k)
        if (!add_row(s, order[k], when[k])) {
            LV_LOG_ERROR("Cannot build the conversation list");
            break;
        }
    static const char *const notes[] = {N_("Channels: broadcast without delivery receipt"),
                                        N_("Direct messages: receipt on delivery"),
                                        N_("Rooms: the server keeps the history")};
    char note[128];
    snprintf(note, sizeof(note), "%s%s%s", n == 0 ? _("No conversations • ") : "", _(notes[s->filter]),
             simulated ? _(" • made-up data") : "");
    lv_obj_t *label = text(s->list, note, meshcore_typography_mono(), n == 0 ? 0x9D96B3 : 0x6F6585);
    if (label != NULL) {
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(label, lv_pct(100));
        lv_obj_set_style_pad_all(label, s->compact ? 8 : 18, 0);
    }
}

/* ---- Conversation menu: "Supprimer l'historique" -------------------------
 * Long press on a row, then a confirmation. Local only: MeshCore cannot
 * erase anything on other devices, nor on a room server. */

static void close_row_menu(messages_t *s)
{
    if (s->sheet == NULL || s->row_menu == SIZE_MAX)
        return;
    lv_obj_set_hidden(s->sheet, true);
    lv_obj_set_hidden(s->sheet_scrim, true);
    meshcore_overlay_hidden(s->sheet_scrim);
    if (s->menu_row != NULL)
        lv_obj_remove_state(s->menu_row, LV_STATE_CHECKED);
    s->menu_row = NULL;
    s->row_menu = SIZE_MAX;
    s->confirming = s->removing = false;
}

/* Deleting the conversation itself, per type (see meshcore_model_request_remove). */
static const char *remove_label(meshcore_conversation_type_t type)
{
    return type == MESHCORE_CONVERSATION_CHANNEL  ? _(""
                                                      LV_SYMBOL_CLOSE
                                                      "  Delete the channel")
           : type == MESHCORE_CONVERSATION_ROOM ? _(""
                                                    LV_SYMBOL_CLOSE
                                                    "  Remove the room")
                                                : _(""
                                                    LV_SYMBOL_CLOSE
                                                    "  Remove the contact");
}

static void local_only(const meshcore_model_t *m, const meshcore_conversation_t *c, char *out, size_t size)
{
    if (c->type == MESHCORE_CONVERSATION_DIRECT)
        snprintf(out, size, _("On this device only: %s keeps their messages."), meshcore_model_conversation_name(m, c));
    else if (c->type == MESHCORE_CONVERSATION_ROOM)
        snprintf(out, size, "%s", _("On this device only: the room server keeps its history."));
    else
        snprintf(out, size, "%s", _("On this device only: the other members keep their messages."));
}

/* Places the sheet inside the body: next to the row, or centered. */
static void place_sheet(messages_t *s, lv_obj_t *row)
{
    lv_obj_t *body = lv_obj_get_parent(s->list);
    lv_obj_update_layout(body);
    lv_area_t b, r;
    lv_obj_get_coords(body, &b);
    int32_t bw = lv_area_get_width(&b), bh = lv_area_get_height(&b);
    int32_t w = lv_obj_get_width(s->sheet), h = lv_obj_get_height(s->sheet), gap = 8;
    int32_t left = (bw - w) / 2, top = (bh - h) / 2;
    if (row != NULL) {
        lv_obj_get_coords(row, &r);
        top = r.y2 - b.y1 + gap;
        if (top + h > bh - gap)
            top = r.y1 - b.y1 - h - gap;
        left = r.x2 - b.x1 - w - (s->compact ? 6 : 24);
    }
    lv_obj_set_pos(s->sheet, LV_MAX(gap, LV_MIN(left, bw - w - gap)), LV_MAX(gap, LV_MIN(top, bh - h - gap)));
}

static void close_row_menu_overlay(void *user) { close_row_menu(user); }
static const meshcore_overlay_ops_t row_menu_ops = {close_row_menu_overlay, NULL};

static void open_row_menu(messages_t *s, lv_obj_t *row, size_t index)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, index);
    if (c == NULL || s->sheet == NULL || s->open)
        return;
    close_row_menu(s);
    s->row_menu = index;
    s->menu_row = row;
    if (row != NULL)
        lv_obj_add_state(row, LV_STATE_CHECKED);
    char hint[MESHCORE_MODEL_NAME_SIZE + 96];
    local_only(s->model, c, hint, sizeof(hint));
    lv_label_set_text(s->sheet_hint, hint);
    lv_obj_set_hidden(s->share_item, !(c->type == MESHCORE_CONVERSATION_CHANNEL && c->has_secret));
    lv_label_set_text(lv_obj_get_child(s->remove_item, 0), remove_label(c->type));
    lv_obj_set_state(s->remove_item, LV_STATE_DISABLED,
                     meshcore_model_remove_state(s->model) == MESHCORE_ACTION_QUEUED ||
                         meshcore_model_remove_state(s->model) == MESHCORE_ACTION_RUNNING);
    lv_obj_set_hidden(s->sheet_menu, false);
    lv_obj_set_hidden(s->sheet_confirm, true);
    lv_obj_set_hidden(s->sheet_scrim, false);
    lv_obj_set_hidden(s->sheet, false);
    meshcore_overlay_shown(s->sheet_scrim, &row_menu_ops, s);
    place_sheet(s, row);
}

static void show_confirm(messages_t *s, bool remove)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->row_menu);
    if (c == NULL)
        return;
    char hint[MESHCORE_MODEL_NAME_SIZE + 96], text[2 * MESHCORE_MODEL_NAME_SIZE + 256];
    local_only(s->model, c, hint, sizeof(hint));
    s->removing = remove;
    if (remove) {
        bool channel = c->type == MESHCORE_CONVERSATION_CHANNEL;
        lv_label_set_text(s->confirm_title, channel ? _("Delete the channel?")
                                            : c->type == MESHCORE_CONVERSATION_ROOM ? _("Remove the room?")
                                                                                    : _("Remove the contact?"));
        lv_label_set_text(lv_obj_get_child(s->confirm_action, 0), channel ? _(""
                                                                              LV_SYMBOL_CLOSE
                                                                              "  Delete")
                                                                          : _(""
                                                                              LV_SYMBOL_CLOSE
                                                                              "  Remove"));
        if (channel)
            snprintf(text, sizeof(text),
                     _("“%s” leaves the radio module with its history. To come back: its name and key, or its QR code."),
                     meshcore_model_conversation_name(s->model, c));
        else
            snprintf(text, sizeof(text),
                     _("“%s” leaves the contacts of the radio module, with the conversation. A new advert can bring it "
                       "back."),
                     meshcore_model_conversation_name(s->model, c));
    } else if (c->count == 0)
        snprintf(text, sizeof(text), _("“%s” holds no messages.\n%s"), meshcore_model_conversation_name(s->model, c), hint);
    else
        snprintf(text, sizeof(text), c->count > 1 ? _("“%s”: %u messages erased from this device.\n%s")
                                                   : _("“%s”: %u message erased from this device.\n%s"),
                 meshcore_model_conversation_name(s->model, c), (unsigned int)c->count, hint);
    if (!remove) {
        lv_label_set_text(s->confirm_title, _("Delete the history?"));
        lv_label_set_text(lv_obj_get_child(s->confirm_action, 0), _(""
                                                                    LV_SYMBOL_TRASH
                                                                    "  Erase"));
    }
    lv_label_set_text(s->confirm_text, text);
    if (s->menu_row != NULL)
        lv_obj_remove_state(s->menu_row, LV_STATE_CHECKED);
    s->menu_row = NULL;
    s->confirming = true;
    lv_obj_set_hidden(s->sheet_menu, true);
    lv_obj_set_hidden(s->sheet_confirm, false);
    place_sheet(s, NULL);
}

static void row_long_pressed(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    lv_obj_t *row = lv_event_get_current_target(e);
    open_row_menu(s, row, (size_t)(uintptr_t)lv_obj_get_user_data(row));
}

static void clear_asked(lv_event_t *e) { show_confirm(lv_event_get_user_data(e), false); }
static void remove_asked(lv_event_t *e) { show_confirm(lv_event_get_user_data(e), true); }

/* QR code of a channel (meshcore://channel/add), with its key in groups of 4. */
static void share_channel(messages_t *s, size_t index)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, index);
    char url[MESHCORE_SHARE_URL_SIZE], hex[MESHCORE_CHANNEL_SECRET_HEX_SIZE], grouped[48];
    if (c == NULL || c->type != MESHCORE_CONVERSATION_CHANNEL || !c->has_secret ||
        !meshcore_channel_share_url(c->name, c->secret, url, sizeof(url)))
        return;
    meshcore_channel_format_secret(c->secret, hex);
    size_t k = 0;
    for (size_t i = 0; i < 32; ++i) { /* two lines of four groups */
        if (i > 0 && i % 4 == 0)
            grouped[k++] = i == 16 ? '\n' : ' ';
        grouped[k++] = hex[i];
    }
    grouped[k] = '\0';
    char detail[MESHCORE_MODEL_NAME_SIZE + 64];
    snprintf(detail, sizeof(detail), _("%s\nKey:\n%s"), c->name, grouped);
    const char *hint = _("Whoever scans this code reads the channel: show it to members only.");
    switch (meshcore_channel_kind(c->name, c->secret)) {
    case MESHCORE_CHANNEL_PUBLIC:
        hint = _("The channel open to all, already on most devices.");
        break;
    case MESHCORE_CHANNEL_HASHTAG:
        hint = _("Key made from the name: anyone who knows the name can read this channel.");
        break;
    case MESHCORE_CHANNEL_PRIVATE:
        break;
    }
    meshcore_share_show(s->share, _("SHARE THE CHANNEL"), url, detail, hint);
}

static void close_menu(messages_t *s);
static void show_keyboard(messages_t *s, bool shown);

static void chat_share_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    if (s->open) {
        close_menu(s);
        show_keyboard(s, false);
        share_channel(s, s->conversation);
    }
}

/* Small QR pictogram: three finder squares and a few modules. */
static void draw_qr_icon(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    lv_obj_t *b = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(b, &a);
    int32_t u = s->compact ? 2 : 3, size = 7 * u;
    int32_t x0 = s->compact ? (a.x1 + a.x2) / 2 - size / 2 : a.x1 + 14, y0 = (a.y1 + a.y2) / 2 - size / 2;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_TRANSP;
    d.border_color = lv_color_hex(0xE0CDFC);
    d.border_width = s->compact ? 1 : 2;
    d.radius = 1;
    static const int8_t finders[3][2] = {{0, 0}, {4, 0}, {0, 4}};
    for (int i = 0; i < 3; ++i) {
        lv_area_t f = {x0 + finders[i][0] * u, y0 + finders[i][1] * u, x0 + (finders[i][0] + 3) * u - 1,
                       y0 + (finders[i][1] + 3) * u - 1};
        lv_draw_rect(layer, &d, &f);
    }
    d.bg_color = lv_color_hex(0xE0CDFC);
    d.bg_opa = LV_OPA_COVER;
    d.border_width = 0;
    static const int8_t modules[4][2] = {{4, 4}, {6, 5}, {5, 6}, {6, 4}};
    for (int i = 0; i < 4; ++i) {
        lv_area_t m = {x0 + modules[i][0] * u, y0 + modules[i][1] * u, x0 + (modules[i][0] + 1) * u - 1,
                       y0 + (modules[i][1] + 1) * u - 1};
        lv_draw_rect(layer, &d, &m);
    }
}

static void open_scanner(void *user_data)
{
    messages_t *s = user_data;
    meshcore_share_hide(s->share);
    meshcore_scanner_open(s->scanner);
}

static void share_asked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    size_t index = s->row_menu;
    close_row_menu(s);
    share_channel(s, index);
}
static void sheet_cancel(lv_event_t *e) { close_row_menu(lv_event_get_user_data(e)); }
static void list_scrolled(lv_event_t *e) { close_row_menu(lv_event_get_user_data(e)); }

static void erase_confirmed(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    size_t index = s->row_menu;
    bool remove = s->removing;
    close_row_menu(s); /* before the write: the list is rebuilt by it */
    if (s->model == NULL)
        return;
    /* A deletion leaves the list when the radio confirms it. */
    if (remove ? !meshcore_model_request_remove(s->model, index) : !meshcore_model_clear_conversation(s->model, index))
        LV_LOG_WARN("Conversation cannot be %s", remove ? "deleted" : "cleared");
}

/* ---- Conversation view -------------------------------------------------- */

static void close_replies(messages_t *s);
static lv_obj_t *button(lv_obj_t *parent, const char *label, uint32_t color, uint32_t bg, uint32_t border);

static void close_menu(messages_t *s)
{
    close_replies(s); /* 0.9.44: wherever the menu goes, the quick replies' list goes too */
    if (s->menu == NULL || s->menu_id == 0)
        return;
    lv_obj_set_hidden(s->menu, true);
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
    if (s->menu_bubble != NULL)
        lv_obj_set_style_border_width(s->menu_bubble, 1, 0);
    s->menu_bubble = NULL;
    s->menu_id = 0;
    s->delete_armed = false;
}

static void show_keyboard(messages_t *s, bool shown)
{
    if (s->keyboard == NULL || lv_obj_is_hidden(s->keyboard) != shown)
        return;
    meshcore_keyboard_show(s->keyboard, shown);
    /* The input shows its cursor and focus only while the keyboard is up. */
    lv_keyboard_set_textarea(s->keyboard, shown ? s->input : NULL);
    if (shown) {
        close_menu(s);
        meshcore_keyboard_focus(s->input);
        scroll_to_end(s->history);
    } else {
        lv_obj_remove_state(s->input, LV_STATE_FOCUSED);
    }
}

static void close_menu_overlay(void *user) { close_menu(user); }
static const meshcore_overlay_ops_t menu_ops = {close_menu_overlay, NULL};

/* ---- Quick replies (0.9.44) ------------------------------------------------------------ */

static void close_replies(messages_t *s)
{
    if (s->replies == NULL || !s->replies_open)
        return;
    s->replies_open = false;
    lv_obj_set_hidden(s->replies, true);
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
}

static void close_replies_overlay(void *user) { close_replies(user); }
static const meshcore_overlay_ops_t replies_ops = {close_replies_overlay, NULL};

/* The sentence goes into the field, after what is typed: still to send,
 * or to complete. Refused whole when the conversation's limit is passed. */
static void reply_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    lv_obj_t *item = lv_event_get_current_target(e);
    const char *reply = NULL;
    for (size_t i = 0; i < MESHCORE_QUICK_REPLIES_MAX && reply == NULL; ++i)
        if (s->reply_items[i] == item)
            reply = meshcore_quick_replies_at(i);
    close_replies(s);
    if (reply == NULL || s->login)
        return;
    const char *now = lv_textarea_get_text(s->input);
    size_t len = strlen(now);
    char add[MESHCORE_QUICK_REPLY_BYTES + 2U];
    snprintf(add, sizeof(add), "%s%s", len > 0 && now[len - 1] != ' ' ? " " : "", reply);
    lv_textarea_set_cursor_pos(s->input, LV_TEXTAREA_CURSOR_LAST);
    lv_textarea_add_text(s->input, add); /* the byte limit applies (input_event) */
    show_keyboard(s, true);
}

static void open_replies(messages_t *s)
{
    if (s->replies == NULL || s->login || !s->open)
        return;
    close_menu(s);
    show_keyboard(s, false); /* the list needs the room */
    lv_obj_clean(s->replies);
    memset(s->reply_items, 0, sizeof(s->reply_items));
    bool c = s->compact;
    lv_obj_t *title = text(s->replies, _("Quick replies"), c ? meshcore_typography_micro() : meshcore_typography_mono(),
                           0x9D8CBD);
    if (title == NULL)
        return;
    lv_obj_set_style_pad_all(title, 4, 0);
    size_t count = meshcore_quick_replies_count();
    for (size_t i = 0; i < count; ++i) {
        lv_obj_t *item = button(s->replies, meshcore_quick_replies_at(i), 0xEFE6FF, 0x120C1E, 0);
        if (item == NULL || lv_obj_add_event_cb(item, reply_clicked, LV_EVENT_CLICKED, s) == NULL)
            break;
        lv_obj_t *l = lv_obj_get_child(item, 0);
        lv_obj_set_size(item, lv_pct(100), c ? 36 : 48);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x3A2554), LV_STATE_PRESSED);
        lv_obj_set_style_radius(item, 8, 0);
        lv_obj_set_style_text_font(l, meshcore_typography_body(), 0); /* emoji too */
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(l, lv_pct(100));
        lv_obj_set_height(l, lv_font_get_line_height(meshcore_typography_body()));
        lv_obj_set_align(l, LV_ALIGN_LEFT_MID);
        lv_obj_set_style_pad_hor(item, c ? 8 : 14, 0);
        s->reply_items[i] = item;
    }
    if (count == 0) {
        lv_obj_t *none = text(s->replies, _("None yet: add some in Options > Keyboard and language."),
                              c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x7F7598);
        if (none != NULL) {
            lv_label_set_long_mode(none, LV_LABEL_LONG_MODE_WRAP);
            lv_obj_set_width(none, lv_pct(100));
            lv_obj_set_style_pad_all(none, 6, 0);
        }
    }
    s->replies_open = true;
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_set_hidden(s->replies, false);
    lv_obj_move_foreground(s->scrim);
    lv_obj_move_foreground(s->replies);
    meshcore_overlay_shown(s->scrim, &replies_ops, s);
    /* Above the composer, from its button; scrolls when the chat is short. */
    lv_obj_update_layout(s->chat);
    lv_area_t chat, bar;
    lv_obj_get_coords(s->chat, &chat);
    lv_obj_get_coords(lv_obj_get_parent(s->quick), &bar);
    int32_t gap = 8, room = bar.y1 - chat.y1 - 2 * gap;
    lv_obj_set_style_max_height(s->replies, LV_MAX(room, 60), 0);
    lv_obj_update_layout(s->chat);
    int32_t h = lv_obj_get_height(s->replies);
    lv_obj_set_pos(s->replies, gap, LV_MAX(gap, bar.y1 - chat.y1 - h - gap));
    lv_obj_scroll_to_y(s->replies, 0, LV_ANIM_OFF);
}

static void quick_clicked(lv_event_t *e) { open_replies(lv_event_get_user_data(e)); }

static void open_menu(messages_t *s, lv_obj_t *bubble, uint32_t id)
{
    size_t index = 0;
    const meshcore_message_t *msg = meshcore_model_find_message(s->model, id, &index);
    if (msg == NULL || index != s->conversation)
        return;
    show_keyboard(s, false);
    close_menu(s);
    /* Renvoyer for a DM not received or a channel message no repeater
     * passed on; Supprimer for every message. */
    bool failed = msg->status == MESHCORE_MESSAGE_FAILED;
    bool unrelayed = msg->unrelayed && msg->status == MESHCORE_MESSAGE_SENT;
    lv_obj_set_hidden(s->menu_resend, !(failed || unrelayed));
    lv_obj_set_hidden(s->menu_path, msg->relay_paths == 0); /* 0.9.41: a relay heard: its path */
    lv_obj_set_hidden(s->menu_info, false); /* 0.9.44: every message */
    /* 1.0.4 (issue #7): a received message of a channel or a room can be
     * answered to its sender, as the MeshCore apps do; in a private
     * conversation everything written already goes to that contact. */
    const meshcore_conversation_t *conv = meshcore_model_conversation(s->model, index);
    lv_obj_set_hidden(s->menu_reply, s->login || msg->status != MESHCORE_MESSAGE_RECEIVED || conv == NULL ||
                                         conv->type == MESHCORE_CONVERSATION_DIRECT);
    lv_obj_set_hidden(s->menu_hint, !(failed || unrelayed));
    lv_label_set_text(s->menu_hint, unrelayed ? _("No repeater relayed this message.")
                                              : _("No delivery receipt from the recipient."));
    lv_label_set_text(lv_obj_get_child(s->menu_delete, 0), _(""
                                                             LV_SYMBOL_TRASH
                                                             "  Delete"));
    s->menu_id = id;
    s->menu_bubble = bubble;
    lv_obj_set_style_border_width(bubble, 2, 0);
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_set_hidden(s->menu, false);
    /* The scrim is shared with the quick replies' list, which brings it to
     * the front: the menu goes over it again, or it takes no touch (Tab5,
     * 18/12: Info, Delete, Resend did nothing). */
    lv_obj_move_foreground(s->scrim);
    lv_obj_move_foreground(s->menu);
    meshcore_overlay_shown(s->scrim, &menu_ops, s);
    lv_obj_update_layout(s->chat);
    /* Under the whole message (bubble and status line), above it if no room. */
    lv_area_t chat, item, b;
    lv_obj_get_coords(s->chat, &chat);
    lv_obj_get_coords(lv_obj_get_parent(bubble), &item);
    lv_obj_get_coords(bubble, &b);
    int32_t w = lv_obj_get_width(s->menu), h = lv_obj_get_height(s->menu), gap = 8;
    int32_t ch = lv_area_get_height(&chat), cw = lv_area_get_width(&chat);
    int32_t top = item.y2 - chat.y1 + gap;
    if (top + h > ch - gap)
        top = item.y1 - chat.y1 - h - gap;
    top = LV_MAX(gap, LV_MIN(top, ch - h - gap));
    int32_t left = LV_MAX(gap, LV_MIN(b.x2 - chat.x1 - w, cw - w - gap));
    lv_obj_set_pos(s->menu, left, top);
}

static void bubble_long_pressed(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    lv_obj_t *bubble = lv_event_get_current_target(e);
    open_menu(s, bubble, (uint32_t)(uintptr_t)lv_obj_get_user_data(bubble));
}

/* ---- 1.2.2: positions in messages ------------------------------------------------ */

static void note_hide(lv_timer_t *t)
{
    messages_t *s = lv_timer_get_user_data(t);
    lv_obj_set_hidden(s->note, true);
    lv_timer_pause(t);
}

/* A line over the composer for a few seconds. */
static void show_note(messages_t *s, const char *message)
{
    if (s->note == NULL)
        return;
    lv_label_set_text(s->note, message);
    lv_obj_set_hidden(s->note, false);
    lv_obj_move_foreground(s->note);
    lv_obj_update_layout(s->chat);
    lv_obj_align_to(s->note, lv_obj_get_parent(s->input), LV_ALIGN_OUT_TOP_MID, 0, s->compact ? -4 : -8);
    if (s->note_timer == NULL)
        s->note_timer = lv_timer_create(note_hide, 6000, s);
    if (s->note_timer != NULL) {
        lv_timer_reset(s->note_timer);
        lv_timer_resume(s->note_timer);
    }
}

/* 📍: my position into the input, as COPIER writes it (5 decimals). Only a
 * position I chose: the GPS fix, the fixed one or a point on the map; never
 * the approximate one (Internet address), which is not where I am. */
static void where_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    if (s->login)
        return;
    meshcore_map_position_t here;
    meshcore_map_position(&here);
    if (here.source != MESHCORE_MAP_POSITION_GPS && here.source != MESHCORE_MAP_POSITION_FIXED &&
        here.source != MESHCORE_MAP_POSITION_POINTED) {
        show_note(s, here.source == MESHCORE_MAP_POSITION_APPROX
                         ? _("Only an approximate position (Internet address): not sent. Wait for a GPS fix, set a "
                             "fixed position (Options › Position and map) or touch a point on the map.")
                         : _("No position to share: no GPS fix, no fixed position (Options › Position and map), no "
                             "point touched on the map."));
        return;
    }
    char where[MESHCORE_GEO_TEXT_SIZE + 2];
    const char *now = lv_textarea_get_text(s->input);
    size_t len = strlen(now);
    char coords[MESHCORE_GEO_TEXT_SIZE];
    meshcore_geo_format_copy(here.point, coords);
    snprintf(where, sizeof(where), "%s%s", len > 0 && now[len - 1] != ' ' ? " " : "", coords);
    lv_textarea_set_cursor_pos(s->input, LV_TEXTAREA_CURSOR_LAST);
    lv_textarea_add_text(s->input, where); /* the byte limit applies (input_event) */
    show_note(s, here.source == MESHCORE_MAP_POSITION_GPS     ? _("Your GPS position, added to the message.")
                 : here.source == MESHCORE_MAP_POSITION_FIXED ? _("Your fixed position, added to the message.")
                                                              : _("The point touched on the map, added to the message."));
    show_keyboard(s, true);
}

/* SUR LA CARTE under a message holding coordinates: the point on the map,
 * with a line from my position when it is known. */
static void position_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = (uint32_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    const meshcore_message_t *msg = s->model != NULL ? meshcore_model_find_message(s->model, id, NULL) : NULL;
    meshcore_geo_point_t point;
    if (msg == NULL || !meshcore_geo_find(msg->text, &point, NULL, NULL))
        return;
    close_menu(s);
    show_keyboard(s, false);
    meshcore_path_t path;
    memset(&path, 0, sizeof(path));
    path.has_end = true;
    path.end = point;
    bool own = msg->status != MESHCORE_MESSAGE_RECEIVED;
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->conversation);
    const char *who = own ? _("you")
                      : msg->sender[0] != '\0' ? meshcore_model_sender_name(s->model, msg->sender)
                      : c != NULL               ? c->name
                                                : "?";
    snprintf(path.end_name, sizeof(path.end_name), "%s", who);
    char title[64];
    snprintf(title, sizeof(title), _("Position sent by %s"), who);
    meshcore_map_show_path(&path, title);
}

static bool add_message(messages_t *s, const meshcore_conversation_t *c, const meshcore_message_t *msg,
                        const char *status, int32_t max_width)
{
    bool own = msg->status != MESHCORE_MESSAGE_RECEIVED;
    /* In red: a DM not received, a channel message no repeater relayed. */
    bool failed = msg->status == MESHCORE_MESSAGE_FAILED || (msg->unrelayed && msg->status == MESHCORE_MESSAGE_SENT);
    lv_obj_t *item = box(s->history, false);
    if (item == NULL)
        return false;
    lv_obj_set_size(item, lv_pct(100), LV_SIZE_CONTENT);
    column(item, 4);
    lv_obj_set_flex_align(item, LV_FLEX_ALIGN_START, own ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START,
                          own ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START);
    if (!own && c->type != MESHCORE_CONVERSATION_DIRECT && text(item, meshcore_model_sender_name(s->model, msg->sender), meshcore_typography_mono(), 0xB49BE0) == NULL)
        return false;
    lv_obj_t *bubble = box(item, own && failed);
    lv_obj_t *body = bubble ? text(bubble, msg->text, meshcore_typography_message(), 0xECE4FB) : NULL;
    lv_obj_t *info = text(item, status, meshcore_typography_status(),
                          failed                                       ? 0xFF9AA6
                          : msg->status == MESHCORE_MESSAGE_DELIVERED ? 0xC9A8FF
                          : msg->status == MESHCORE_MESSAGE_SENT      ? 0x9D8FBF
                                                                      : 0x7F7598);
    if (body == NULL || info == NULL)
        return false;
    lv_obj_set_size(bubble, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(bubble, s->compact ? 8 : 14, 0);
    lv_obj_set_style_pad_ver(bubble, s->compact ? 5 : 9, 0);
    lv_obj_set_style_radius(bubble, 12, 0);
    lv_obj_set_style_border_width(bubble, 1, 0);
    lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bubble, lv_color_hex(own ? 0x3B2368 : 0x1A1326), 0);
    lv_obj_set_style_border_color(bubble, lv_color_hex(failed ? 0xFF9AA6 : own ? 0x7B4FD0 : 0x3A2D52), 0);
    lv_label_set_long_mode(body, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(body, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(body, max_width, 0);
    /* Long press on any message: its menu (Renvoyer when it can be sent
     * again, Supprimer always). */
    lv_obj_set_user_data(bubble, (void *)(uintptr_t)msg->id);
    lv_obj_set_clickable(bubble, true);
    lv_obj_set_style_shadow_color(bubble, lv_color_hex(failed && own ? 0xFF7A8A : 0x9A6BE8), LV_STATE_PRESSED);
    meshcore_ui_shadow(bubble, 18, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_opa(bubble, 90, LV_STATE_PRESSED);
    if (lv_obj_add_event_cb(bubble, bubble_long_pressed, LV_EVENT_LONG_PRESSED, s) == NULL)
        return false;
    /* 1.2.2: coordinates in it: SUR LA CARTE, under its text. */
    if (meshcore_geo_find(msg->text, NULL, NULL, NULL)) {
        lv_obj_set_flex_flow(bubble, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(bubble, s->compact ? 4 : 8, 0);
        lv_obj_t *chip = button(bubble, _(LV_SYMBOL_GPS "  ON THE MAP"), 0xF2D2A0, own ? 0x2A1850 : 0x120D1C, 0x8A6A3A);
        if (chip == NULL)
            return false;
        lv_obj_set_size(chip, LV_SIZE_CONTENT, s->compact ? 30 : 40);
        lv_obj_set_style_pad_hor(chip, s->compact ? 8 : 14, 0);
        lv_obj_set_user_data(chip, (void *)(uintptr_t)msg->id);
        if (lv_obj_add_event_cb(chip, position_clicked, LV_EVENT_CLICKED, s) == NULL)
            return false;
    }
    ++s->bubbles;
    return true;
}

static lv_obj_t *button(lv_obj_t *parent, const char *label, uint32_t color, uint32_t bg, uint32_t border);
static void build_history(messages_t *s, bool force);

static void rebuild_history_async(void *user_data) { build_history(user_data, true); }

static void earlier_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    s->shown += MESHCORE_MESSAGES_PAGE;
    s->to_top = true;
    lv_async_call(rebuild_history_async, s); /* not inside the button's own event: it is rebuilt */
}

static void build_history(messages_t *s, bool force)
{
    if (!s->open || s->history == NULL)
        return;
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->conversation);
    if (c == NULL)
        return;
    /* One status buffer, recomputed when building: small stack on the device. */
    char status[MESHCORE_MESSAGES_STATUS_SIZE];
    uint32_t h = hash(2166136261U, &s->conversation, sizeof(s->conversation)), last_id = 0;
    size_t first = c->count > s->shown ? c->count - s->shown : 0;
    h = hash(h, &first, sizeof(first));
    for (size_t k = first; k < c->count; ++k) {
        const meshcore_message_t *msg = meshcore_model_message(s->model, s->conversation, k);
        meshcore_messages_status_text(s->model, s->conversation, msg, status);
        h = hash(h, &msg->id, sizeof(msg->id));
        h = hash_text(h, status);
        last_id = msg->id;
    }
    if (!force && h == s->history_signature)
        return;
    s->history_signature = h;
    bool newer = force || last_id != s->last_id;
    s->last_id = last_id;
    lv_obj_update_layout(s->history);
    int32_t scroll = lv_obj_get_scroll_y(s->history);
    bool at_end = lv_obj_get_scroll_bottom(s->history) < 24;
    close_menu(s); /* its bubble is about to be rebuilt */
    lv_obj_clean(s->history);
    s->bubbles = 0;
    s->earlier = first;
    s->earlier_button = NULL;
    if (first > 0) { /* the older ones, a page at a time */
        char label[64];
        snprintf(label, sizeof(label), _("EARLIER MESSAGES (%u)"), (unsigned int)first);
        lv_obj_t *row = box(s->history, false); /* centred on its own line */
        s->earlier_button = row ? button(row, label, 0xD9C4FF, 0x1A1326, 0x514269) : NULL;
        if (s->earlier_button == NULL || lv_obj_add_event_cb(s->earlier_button, earlier_clicked, LV_EVENT_CLICKED, s) == NULL) {
            LV_LOG_ERROR("Cannot add the earlier messages button");
            s->earlier_button = NULL;
        } else {
            lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_size(s->earlier_button, LV_SIZE_CONTENT, s->compact ? 30 : 40);
            lv_obj_set_style_pad_hor(s->earlier_button, s->compact ? 10 : 20, 0);
        }
    }
    int32_t width = lv_obj_get_content_width(s->history);
    int32_t max_width = (width > 0 ? width : 600) * 62 / 100 - (s->compact ? 16 : 28);
    for (size_t k = first; k < c->count; ++k) {
        const meshcore_message_t *msg = meshcore_model_message(s->model, s->conversation, k);
        meshcore_messages_status_text(s->model, s->conversation, msg, status);
        if (!add_message(s, c, msg, status, max_width)) {
            LV_LOG_ERROR("Cannot build the conversation");
            break;
        }
    }
    if (c->count == 0) {
        lv_obj_t *empty = text(s->history, _("NO MESSAGES"), meshcore_typography_mono(), 0x7D7394);
        if (empty != NULL)
            lv_obj_set_align(empty, LV_ALIGN_CENTER);
    }
    if (s->to_top) {
        s->to_top = false;
        lv_obj_update_layout(s->history);
        lv_obj_scroll_to_y(s->history, 0, LV_ANIM_OFF);
    } else if (newer || at_end)
        scroll_to_end(s->history);
    else {
        lv_obj_update_layout(s->history);
        lv_obj_scroll_to_y(s->history, scroll, LV_ANIM_OFF);
    }
}

static void head_texts(messages_t *s)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->conversation);
    if (c == NULL)
        return;
    char meta[96];
    if (c->type == MESHCORE_CONVERSATION_CHANNEL) {
        snprintf(meta, sizeof(meta), _("%s • SHARED KEY • NO RECEIPT"), c->channel == 0 ? _("PUBLIC CHANNEL") : _("PRIVATE CHANNEL"));
    } else if (c->type == MESHCORE_CONVERSATION_ROOM) {
        snprintf(meta, sizeof(meta), "%s", _("ROOM • HISTORY KEPT BY THE SERVER"));
    } else {
        const meshcore_node_t *node = meshcore_model_find_node(s->model, c->key);
        if (node != NULL && node->has_signal)
            snprintf(meta, sizeof(meta), _("DIRECT MESSAGE • %d dBm • %d.%d dB"), (int)node->rssi_dbm,
                     node->snr_tenth_db / 10, (node->snr_tenth_db < 0 ? -node->snr_tenth_db : node->snr_tenth_db) % 10);
        else
            snprintf(meta, sizeof(meta), "%s", _("DIRECT MESSAGE • DELIVERY RECEIPT"));
    }
    const char *title = meshcore_model_conversation_name(s->model, c); /* 0.9.44: the user's name first */
    if (strcmp(lv_label_get_text(s->name), title) != 0)
        lv_label_set_text(s->name, title);
    if (strcmp(lv_label_get_text(s->meta), meta) != 0)
        lv_label_set_text(s->meta, meta);
}

static void update_counter(messages_t *s)
{
    size_t used = strlen(lv_textarea_get_text(s->input));
    char count[24];
    snprintf(count, sizeof(count), "%u/%u", (unsigned int)used, (unsigned int)s->limit);
    if (strcmp(lv_label_get_text(s->count), count) != 0)
        lv_label_set_text(s->count, count);
    lv_obj_set_style_text_color(s->count, lv_color_hex(!s->login && used + 10U >= s->limit ? 0xFFC3CB : 0x7F7598), 0);
    /* Login: an empty password is the guest access; waiting: no resend. */
    bool empty = s->login ? s->logging : used == 0;
    if (lv_obj_has_state(s->send, LV_STATE_DISABLED) != empty)
        lv_obj_set_state(s->send, LV_STATE_DISABLED, empty);
}

static void set_login_note(messages_t *s, const char *text, bool refused)
{
    lv_label_set_text(s->login_note, text);
    lv_obj_set_style_text_color(s->login_note, lv_color_hex(refused ? 0xFF9AA6 : 0xC9A8FF), 0);
}

/* A room not logged in: the composer becomes its login (CMD_SEND_LOGIN). */
static void apply_login(messages_t *s)
{
    const meshcore_conversation_t *c = s->open ? meshcore_model_conversation(s->model, s->conversation) : NULL;
    bool login = c != NULL && c->type == MESHCORE_CONVERSATION_ROOM && !c->logged_in;
    if (s->logging && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_login_state(s->model);
        if (st == MESHCORE_ACTION_FAILED || (st == MESHCORE_ACTION_IDLE && login)) {
            s->logging = false;
            set_login_note(s, _("Login refused: wrong password or room out of reach."), true);
            lv_textarea_set_text(s->input, "");
        } else if (st == MESHCORE_ACTION_IDLE) {
            s->logging = false;
        }
    }
    if (login != s->login) {
        s->login = login;
        lv_textarea_set_text(s->input, "");
        meshcore_field_set_sensitive(s->input, login);
        lv_textarea_set_placeholder_text(s->input, login ? _("Password (empty: guest access)") : _("Write a message…"));
        lv_label_set_text(lv_obj_get_child(s->send, 0), login ? _("LOG IN") : _("SEND"));
        lv_obj_set_hidden(s->quick, login); /* 0.9.44: never into a password */
        lv_obj_set_hidden(s->where, login); /* 1.2.2: nor a position */
        close_replies(s);
        s->limit = login ? MESHCORE_MODEL_PASSWORD_SIZE - 1U : meshcore_model_text_limit(s->model, s->conversation);
        if (login)
            set_login_note(s, _("This room asks for a login to read and write. Enter its password, or leave it empty for guest "
                                "access."),
                           false);
    }
    lv_obj_set_hidden(s->login_note, !login);
    update_counter(s);
}

/* Trimmed copy of the input; the model validates UTF-8 and the limit again. */
static void send_now(messages_t *s)
{
    if (!s->open || s->model == NULL)
        return;
    if (s->login) { /* the password as typed, spaces included */
        if (!s->logging && meshcore_model_request_login(s->model, s->conversation, lv_textarea_get_text(s->input))) {
            s->logging = true;
            set_login_note(s, _("Logging in to the room…"), false);
            update_counter(s);
        }
        return;
    }
    const char *typed = lv_textarea_get_text(s->input);
    while (*typed == ' ')
        ++typed;
    char message[MESHCORE_MODEL_TEXT_SIZE];
    size_t length = strlen(typed);
    while (length > 0 && typed[length - 1] == ' ')
        --length;
    if (length == 0 || length >= sizeof(message))
        return;
    memcpy(message, typed, length);
    message[length] = '\0';
    if (meshcore_model_send_message(s->model, s->conversation, message, now_of(s->model), NULL))
        lv_textarea_set_text(s->input, "");
    else
        LV_LOG_WARN("Message refused (invalid text or MeshCore length limit)");
}

/* ---- Events --------------------------------------------------------------- */

static void open_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    size_t index = (size_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    meshcore_messages_open(s->list, index);
}

static void card_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    lv_obj_t *card = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < 3; ++i)
        if (meshcore_workspace_card(s->workspace, i) == card)
            meshcore_messages_set_filter(s->list, card_types[i]);
}

static void back_clicked(lv_event_t *e) { meshcore_messages_close(((messages_t *)lv_event_get_user_data(e))->list); }
static void send_clicked(lv_event_t *e) { send_now(lv_event_get_user_data(e)); }
static void history_pressed(lv_event_t *e) { show_keyboard(lv_event_get_user_data(e), false); }
static void history_scrolled(lv_event_t *e) { close_menu(lv_event_get_user_data(e)); }
static void scrim_pressed(lv_event_t *e) { close_menu(lv_event_get_user_data(e)); /* and the quick replies */ }

/* 0.9.41: the first relay heard, on the map. */
static void path_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = s->menu_id;
    close_menu(s);
    show_keyboard(s, false); /* 1.2.2: open, the map tab went wrong (tab 5) */
    size_t index = 0;
    const meshcore_message_t *msg = s->model != NULL ? meshcore_model_find_message(s->model, id, &index) : NULL;
    if (msg == NULL || msg->relay_paths == 0)
        return;
    /* 0.9.46: the same path as the message's Info: a received message's
     * repeaters from here back to its sender, and the sender at the end when
     * it advertises a position (before: in the packet's order, no sender). */
    meshcore_path_t path;
    if (!meshcore_message_info_path(s->model, id, 0, &path))
        return;
    char title[64];
    snprintf(title, sizeof(title), _("Path: %u repeater(s), %u on the map"), (unsigned)path.count,
             (unsigned)path.placed);
    meshcore_map_show_path(&path, title);
}

/* 0.9.44: the message's Info. */
/* 1.0.4 (issue #7): Répondre puts "@[name] " at the start of the input, the
 * mention the MeshCore apps write and show; once, whatever was typed stays
 * after it. */
static void reply_to_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = s->menu_id;
    close_menu(s);
    const meshcore_message_t *msg = s->model != NULL ? meshcore_model_find_message(s->model, id, NULL) : NULL;
    if (msg == NULL || s->login || s->input == NULL)
        return;
    const char *name = msg->sender; /* its name on the mesh, not the one given here: others know that one */
    char mention[MESHCORE_MODEL_NAME_SIZE + 8U];
    if (name == NULL || name[0] == '\0' || snprintf(mention, sizeof(mention), "@[%s] ", name) >= (int)sizeof(mention))
        return;
    if (strncmp(lv_textarea_get_text(s->input), mention, strlen(mention)) != 0) {
        lv_textarea_set_cursor_pos(s->input, 0);
        lv_textarea_add_text(s->input, mention); /* the byte limit applies (input_event) */
    }
    lv_textarea_set_cursor_pos(s->input, LV_TEXTAREA_CURSOR_LAST);
    show_keyboard(s, true);
}

static void info_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = s->menu_id;
    close_menu(s);
    if (s->model != NULL && id != 0)
        (void)meshcore_message_info_open(lv_obj_get_parent(s->chat), s->model, id); /* over the whole stage */
}

static void resend_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = s->menu_id;
    close_menu(s);
    if (s->model != NULL && id != 0 && !meshcore_model_resend_message(s->model, id, now_of(s->model)))
        LV_LOG_WARN("Message cannot be resent");
}

#define DELETE_CONFIRM_MS 3000U
/* Supprimer: a second touch within 3 s removes the message (local history). */
static void delete_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = s->menu_id;
    if (s->model == NULL || id == 0)
        return;
    if (!s->delete_armed || lv_tick_elaps(s->delete_at) > DELETE_CONFIRM_MS) {
        s->delete_armed = true;
        s->delete_at = lv_tick_get();
        lv_label_set_text(lv_obj_get_child(s->menu_delete, 0), _(""
                                                                 LV_SYMBOL_TRASH
                                                                 "  Confirm"));
        return;
    }
    close_menu(s);
    if (!meshcore_model_delete_message(s->model, id))
        LV_LOG_WARN("Message cannot be deleted");
}

static void input_event(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_INSERT) {
        /* MeshCore counts bytes: refuse an insertion past the limit. */
        const char *added = lv_event_get_param(e);
        if (added != NULL && strlen(lv_textarea_get_text(s->input)) + strlen(added) > s->limit)
            lv_textarea_set_insert_replace(s->input, "");
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        update_counter(s);
    } else if (code == LV_EVENT_CLICKED) {
        show_keyboard(s, true);
    } else if (code == LV_EVENT_READY) {
        send_now(s);
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    (void)keyboard;
    messages_t *s = user_data;
    if (action == MESHCORE_KEYBOARD_HIDE)
        show_keyboard(s, false);
    else
        send_now(s);
}

static void read_later(lv_timer_t *t)
{
    messages_t *s = lv_timer_get_user_data(t);
    lv_timer_pause(t);
    if (s->open && s->model != NULL)
        meshcore_model_mark_conversation_read(s->model, s->conversation);
}

static void workspace_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    messages_t *s = lv_event_get_user_data(e);
    /* Children only listen to input events, never DELETE: freeing here, before
     * they are deleted, leaves no callback able to reach the freed state. */
    if (s->list != NULL)
        lv_obj_set_user_data(s->list, NULL);
    if (s->read_timer != NULL)
        lv_timer_delete(s->read_timer);
    if (s->note_timer != NULL)
        lv_timer_delete(s->note_timer);
    lv_async_call_cancel(rebuild_history_async, s);
    lv_free(s);
}

/* ---- Header actions -------------------------------------------------------- */

static void read_all_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    close_row_menu(s);
    if (s->model != NULL)
        meshcore_model_mark_read(s->model); /* local: MeshCore has no read receipt */
}

static void add_channel_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    close_row_menu(s);
    meshcore_channel_sheet_open(s->channels);
}

/* From the sheet's timer, never from a model listener. */
static void channel_added(size_t conversation, bool created_private, void *user_data)
{
    messages_t *s = user_data;
    meshcore_messages_set_filter(s->list, MESHCORE_CONVERSATION_CHANNEL);
    meshcore_messages_open(s->list, conversation);
    if (created_private)
        share_channel(s, conversation);
}

/* "Tout lu" only while something is unread; "Canal" always. Compact: icons. */
static void update_header(messages_t *s)
{
    bool unread = s->model != NULL && meshcore_model_unread(s->model) > 0;
    if (lv_obj_is_hidden(s->read_all) == unread) {
        lv_obj_set_hidden(s->read_all, !unread);
        meshcore_workspace_header_changed(s->workspace);
    }
    lv_obj_set_state(s->add_channel, LV_STATE_DISABLED, s->model == NULL);
}

static lv_obj_t *header_button(messages_t *s, lv_obj_t *header, const char *symbol, const char *label, bool primary)
{
    bool c = s->compact;
    lv_obj_t *b = box(header, true);
    lv_obj_t *icon = b ? text(b, symbol, meshcore_typography_controls(), 0xD9C4FF) : NULL;
    lv_obj_t *word = b && !c ? text(b, label, meshcore_typography_controls(), 0xF0E8FF) : NULL;
    if (icon == NULL || (!c && word == NULL))
        return NULL;
    lv_obj_set_size(b, c ? 42 : LV_SIZE_CONTENT, c ? 36 : 48);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(b, c ? 0 : 20, 0);
    lv_obj_set_style_pad_column(b, 10, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0x9A6BE8 : 0x4A3A66), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x1B1230 : 0x120C1E), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    if (word != NULL)
        lv_obj_set_style_text_letter_space(word, 2, 0);
    return b;
}

/* ---- Construction --------------------------------------------------------- */

static lv_obj_t *button(lv_obj_t *parent, const char *label, uint32_t color, uint32_t bg, uint32_t border)
{
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, meshcore_typography_controls(), color) : NULL;
    if (l == NULL)
        return NULL;
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, border ? 1 : 0, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x38244E), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 100, LV_STATE_DISABLED);
    lv_obj_center(l);
    return b;
}

static bool build_chat(messages_t *s, lv_obj_t *stage)
{
    bool c = s->compact;
    s->chat = box(stage, false);
    if (s->chat == NULL)
        return false;
    lv_obj_set_size(s->chat, lv_pct(100), lv_pct(100));
    column(s->chat, 0);
    /* Typing or dragging in a conversation must not swipe to another tab. */
    lv_obj_set_scroll_chain_hor(s->chat, false);
    lv_obj_set_style_bg_color(s->chat, lv_color_hex(0x08080F), 0);
    lv_obj_set_style_bg_opa(s->chat, 150, 0);
    lv_obj_set_style_border_width(s->chat, 1, 0);
    lv_obj_set_style_border_color(s->chat, lv_color_hex(0x292336), 0);

    lv_obj_t *head = box(s->chat, false);
    if (head == NULL)
        return false;
    lv_obj_set_size(head, lv_pct(100), c ? 50 : 72);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(head, c ? 6 : 16, 0);
    lv_obj_set_style_pad_column(head, c ? 8 : 18, 0);
    lv_obj_set_style_bg_color(head, lv_color_hex(0x0C0A15), 0);
    lv_obj_set_style_bg_opa(head, 204, 0);
    lv_obj_set_style_border_side(head, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(head, 1, 0);
    lv_obj_set_style_border_color(head, lv_color_hex(0x2F2540), 0);
    lv_obj_t *back = button(head, _(""
                                    LV_SYMBOL_LEFT
                                    "  Back"), 0xE0CDFC, 0x1B1426, 0x514269);
    lv_obj_t *titles = box(head, false);
    if (back == NULL || titles == NULL || lv_obj_add_event_cb(back, back_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(back, LV_SIZE_CONTENT, c ? 38 : 48);
    lv_obj_set_style_pad_hor(back, c ? 8 : 18, 0);
    lv_obj_set_height(titles, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(titles, 1);
    column(titles, 3);
    s->name = text(titles, "", meshcore_typography_navigation(c ? 320 : 1280), 0xF3EFFF);
    s->meta = text(titles, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9D96B3);
    if (s->name == NULL || s->meta == NULL)
        return false;
    lv_obj_set_width(s->name, lv_pct(100));
    lv_obj_set_width(s->meta, lv_pct(100));
    lv_label_set_long_mode(s->name, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(s->meta, LV_LABEL_LONG_MODE_DOTS);
    s->login_note = text(s->chat, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0xC9A8FF);
    if (s->login_note == NULL)
        return false;
    lv_label_set_long_mode(s->login_note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->login_note, lv_pct(100));
    lv_obj_set_style_pad_hor(s->login_note, c ? 8 : 24, 0);
    lv_obj_set_style_pad_ver(s->login_note, c ? 4 : 10, 0);
    lv_obj_set_style_bg_color(s->login_note, lv_color_hex(0x170F24), 0);
    lv_obj_set_style_bg_opa(s->login_note, LV_OPA_COVER, 0);
    lv_obj_set_hidden(s->login_note, true);
    /* Channel conversations: its QR code, one touch away (the pictogram
     * alone in compact). */
    s->chat_share = button(head, c ? "" : _("SHARE"), 0xE0CDFC, 0x1B1426, 0x6F55A0);
    if (s->chat_share == NULL || lv_obj_add_event_cb(s->chat_share, chat_share_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(s->chat_share, draw_qr_icon, LV_EVENT_DRAW_MAIN_END, s) == NULL)
        return false;
    lv_obj_set_size(s->chat_share, c ? 38 : LV_SIZE_CONTENT, c ? 38 : 48);
    if (!c) {
        lv_obj_set_style_pad_left(s->chat_share, 14 + 21 + 10, 0);
        lv_obj_set_style_pad_right(s->chat_share, 18, 0);
        lv_obj_set_style_text_letter_space(lv_obj_get_child(s->chat_share, 0), 2, 0);
    }
    lv_obj_set_hidden(s->chat_share, true);

    s->history = box(s->chat, true);
    if (s->history == NULL || !meshcore_ui_scroller(s->history))
        return false;
    lv_obj_set_width(s->history, lv_pct(100));
    lv_obj_set_flex_grow(s->history, 1);
    column(s->history, c ? 6 : 12);
    lv_obj_set_style_pad_left(s->history, c ? 6 : 24, 0);
    lv_obj_set_style_pad_right(s->history, c ? 12 : 26, 0);
    lv_obj_set_style_pad_ver(s->history, c ? 6 : 16, 0);
    if (lv_obj_add_event_cb(s->history, history_pressed, LV_EVENT_PRESSED, s) == NULL ||
        lv_obj_add_event_cb(s->history, history_scrolled, LV_EVENT_SCROLL_BEGIN, s) == NULL)
        return false;

    lv_obj_t *composer = box(s->chat, false);
    if (composer == NULL)
        return false;
    lv_obj_set_size(composer, lv_pct(100), c ? 46 : 70);
    lv_obj_set_flex_flow(composer, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(composer, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(composer, c ? 6 : 16, 0);
    lv_obj_set_style_pad_column(composer, c ? 6 : 12, 0);
    lv_obj_set_style_bg_color(composer, lv_color_hex(0x0C0A15), 0);
    lv_obj_set_style_bg_opa(composer, 204, 0);
    lv_obj_set_style_border_side(composer, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(composer, 1, 0);
    lv_obj_set_style_border_color(composer, lv_color_hex(0x2F2540), 0);
    /* 0.9.44: quick replies, before the field. */
    s->quick = button(composer, LV_SYMBOL_CHARGE, 0xF2D2A0, 0x1B1230, 0x6F55A0);
    /* 1.2.2: my position into the input. */
    s->where = s->quick != NULL ? button(composer, LV_SYMBOL_GPS, 0xF2D2A0, 0x1B1230, 0x6F55A0) : NULL;
    s->input = s->where != NULL ? lv_textarea_create(composer) : NULL;
    if (s->input == NULL || lv_obj_add_event_cb(s->quick, quick_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(s->where, where_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(s->quick, c ? 34 : 48, c ? 34 : 48);
    lv_obj_set_style_pad_all(s->quick, 0, 0);
    lv_obj_set_size(s->where, c ? 34 : 48, c ? 34 : 48);
    lv_obj_set_style_pad_all(s->where, 0, 0);
    lv_textarea_set_one_line(s->input, true);
    lv_textarea_set_placeholder_text(s->input, _("Write a message…"));
    lv_obj_set_height(s->input, c ? 34 : 48);
    lv_obj_set_flex_grow(s->input, 1);
    lv_obj_set_scroll_on_focus(s->input, false);
    lv_obj_set_style_text_font(s->input, meshcore_typography_navigation(c ? 320 : 1280), 0);
    lv_obj_set_style_text_color(s->input, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_color(s->input, lv_color_hex(0x7F7598), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(s->input, lv_color_hex(0x120D1C), 0);
    lv_obj_set_style_bg_opa(s->input, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s->input, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(s->input, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(s->input, 1, 0);
    lv_obj_set_style_radius(s->input, 10, 0);
    lv_obj_set_style_pad_hor(s->input, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(s->input, c ? 5 : 11, 0);
    meshcore_ui_text_cursor(s->input);
    if (!meshcore_field_setup(s->input, false)) /* a room password turns it sensitive */
        return false;
    s->count = text(composer, "0/0", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x7F7598);
    s->send = button(composer, _("SEND"), 0xFFFFFF, 0x5B31A8, 0x9A6BE8);
    if (s->count == NULL || s->send == NULL)
        return false;
    lv_obj_set_size(s->send, LV_SIZE_CONTENT, c ? 34 : 48);
    lv_obj_set_style_pad_hor(s->send, c ? 8 : 22, 0);
    lv_obj_set_style_bg_color(s->send, lv_color_hex(0x7A48D0), LV_STATE_PRESSED);
    lv_obj_add_state(s->send, LV_STATE_DISABLED);
    static const lv_event_code_t input_codes[] = {LV_EVENT_INSERT, LV_EVENT_VALUE_CHANGED, LV_EVENT_CLICKED,
                                                  LV_EVENT_READY};
    for (size_t i = 0; i < sizeof(input_codes) / sizeof(input_codes[0]); ++i)
        if (lv_obj_add_event_cb(s->input, input_event, input_codes[i], s) == NULL)
            return false;
    if (lv_obj_add_event_cb(s->send, send_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;

    /* 1.2.2: a short note over the composer (the position button). */
    s->note = text(s->chat, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0xF2D2A0);
    if (s->note == NULL)
        return false;
    lv_obj_set_floating(s->note, true);
    lv_obj_set_hidden(s->note, true);
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->note, lv_pct(92));
    lv_obj_set_style_pad_all(s->note, c ? 6 : 10, 0);
    lv_obj_set_style_radius(s->note, 10, 0);
    lv_obj_set_style_bg_color(s->note, lv_color_hex(0x1B1230), 0);
    lv_obj_set_style_bg_opa(s->note, 240, 0);
    lv_obj_set_style_border_width(s->note, 1, 0);
    lv_obj_set_style_border_color(s->note, lv_color_hex(0x8A6A3A), 0);

    s->keyboard = meshcore_keyboard_create(s->chat, s->compact, keyboard_action, s);
    meshcore_keyboard_set_target(s->keyboard, s->input);
    if (s->keyboard == NULL)
        return false;

    /* Resend menu over the conversation, with a scrim that closes it. */
    s->scrim = box(s->chat, true);
    s->menu = box(s->chat, false);
    if (s->scrim == NULL || s->menu == NULL || lv_obj_add_event_cb(s->scrim, scrim_pressed, LV_EVENT_PRESSED, s) == NULL)
        return false;
    lv_obj_set_floating(s->scrim, true);
    lv_obj_set_hidden(s->scrim, true);
    lv_obj_set_size(s->scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_floating(s->menu, true);
    lv_obj_set_hidden(s->menu, true);
    lv_obj_set_size(s->menu, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    column(s->menu, 4);
    lv_obj_set_style_pad_all(s->menu, 6, 0);
    lv_obj_set_style_radius(s->menu, 12, 0);
    lv_obj_set_style_border_width(s->menu, 1, 0);
    lv_obj_set_style_border_color(s->menu, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->menu, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->menu, 245, 0);
    meshcore_ui_shadow(s->menu, 24, 0);
    lv_obj_set_style_shadow_color(s->menu, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(s->menu, 150, 0);
    lv_obj_t *resend = button(s->menu, _(""
                                         LV_SYMBOL_REFRESH
                                         "  Resend"), 0xFFC3CB, 0x120C1E, 0);
    lv_obj_t *hint = text(s->menu, _("No delivery receipt from the recipient."), meshcore_typography_mono(), 0x7F7598);
    lv_obj_t *erase = button(s->menu, _(""
                                        LV_SYMBOL_TRASH
                                        "  Delete"), 0xECE4FB, 0x120C1E, 0);
    lv_obj_t *path = button(s->menu, _(""
                                       LV_SYMBOL_GPS
                                       "  Path on the map"), 0xF2D2A0, 0x120C1E, 0); /* 0.9.41 */
    lv_obj_t *info = button(s->menu, _(""
                                       LV_SYMBOL_LIST
                                       "  Info"), 0xE0CDFC, 0x120C1E, 0); /* 0.9.44 */
    lv_obj_t *answer = button(s->menu, _(""
                                         LV_SYMBOL_EDIT
                                         "  Reply"), 0xEFE6FF, 0x120C1E, 0); /* 1.0.4 */
    if (resend == NULL || hint == NULL || erase == NULL || path == NULL || info == NULL || answer == NULL ||
        lv_obj_add_event_cb(answer, reply_to_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(info, info_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(path, path_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(resend, resend_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(erase, delete_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    s->menu_resend = resend;
    s->menu_hint = hint;
    s->menu_delete = erase;
    s->menu_path = path;
    s->menu_info = info;
    s->menu_reply = answer;
    lv_obj_move_to_index(path, 0); /* first: above Resend */
    lv_obj_move_to_index(info, 0); /* 0.9.44: Info above all */
    lv_obj_move_to_index(answer, 0); /* 1.0.4: Reply first, what is most used */
    lv_obj_set_hidden(path, true);
    lv_obj_set_hidden(answer, true);
    lv_obj_t *items[] = {resend, erase, path, info, answer};
    for (unsigned int i = 0; i < 5; ++i) {
        lv_obj_set_size(items[i], c ? 180 : 260, c ? 40 : 52);
        lv_obj_set_style_bg_color(items[i], lv_color_hex(0x3A2554), LV_STATE_PRESSED);
        lv_obj_set_style_radius(items[i], 8, 0);
        lv_obj_set_align(lv_obj_get_child(items[i], 0), LV_ALIGN_LEFT_MID);
        lv_obj_set_x(lv_obj_get_child(items[i], 0), 14);
    }
    lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(hint, c ? 180 : 260);
    lv_obj_set_style_pad_all(hint, 6, 0);
    /* 0.9.44: the quick replies' list, over the conversation like the menu. */
    s->replies = box(s->chat, false);
    if (s->replies == NULL)
        return false;
    lv_obj_set_floating(s->replies, true);
    lv_obj_set_hidden(s->replies, true);
    lv_obj_set_size(s->replies, c ? lv_pct(92) : 520, LV_SIZE_CONTENT);
    column(s->replies, 4);
    meshcore_ui_scroller(s->replies);
    lv_obj_set_style_pad_all(s->replies, 6, 0);
    lv_obj_set_style_radius(s->replies, 12, 0);
    lv_obj_set_style_border_width(s->replies, 1, 0);
    lv_obj_set_style_border_color(s->replies, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->replies, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->replies, 245, 0);
    meshcore_ui_shadow(s->replies, 24, 0);
    lv_obj_set_style_shadow_color(s->replies, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(s->replies, 150, 0);
    return true;
}

/* Floating panel over the list: the menu, then the confirmation. */
static lv_obj_t *floating_panel(lv_obj_t *parent)
{
    lv_obj_t *p = box(parent, false);
    if (p == NULL)
        return NULL;
    lv_obj_set_size(p, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(p, 6, 0);
    lv_obj_set_style_radius(p, 12, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(p, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(p, 245, 0);
    meshcore_ui_shadow(p, 24, 0);
    lv_obj_set_style_shadow_color(p, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(p, 150, 0);
    lv_obj_set_hidden(p, true);
    return p;
}

static bool build_sheet(messages_t *s, lv_obj_t *body)
{
    bool c = s->compact;
    int32_t menu_width = c ? 220 : 300, confirm_width = c ? 226 : 440; /* compact: within 96 % of the body */
    s->sheet_scrim = box(body, true);
    s->sheet = floating_panel(body);
    if (s->sheet_scrim == NULL || s->sheet == NULL ||
        lv_obj_add_event_cb(s->sheet_scrim, sheet_cancel, LV_EVENT_PRESSED, s) == NULL)
        return false;
    lv_obj_set_size(s->sheet_scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s->sheet_scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->sheet_scrim, 90, 0);
    lv_obj_set_hidden(s->sheet_scrim, true);
    lv_obj_set_style_max_width(s->sheet, lv_pct(96), 0);

    s->sheet_menu = box(s->sheet, false);
    if (s->sheet_menu == NULL)
        return false;
    lv_obj_set_size(s->sheet_menu, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    column(s->sheet_menu, 4);
    s->share_item = button(s->sheet_menu, _(""
                                            LV_SYMBOL_EYE_OPEN
                                            "  Share the channel (QR)"), 0xE0CDFC, 0x120C1E, 0);
    if (s->share_item == NULL || lv_obj_add_event_cb(s->share_item, share_asked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(s->share_item, menu_width, c ? 40 : 52);
    lv_obj_set_style_radius(s->share_item, 8, 0);
    lv_obj_set_style_bg_color(s->share_item, lv_color_hex(0x3A2554), LV_STATE_PRESSED);
    lv_obj_set_align(lv_obj_get_child(s->share_item, 0), LV_ALIGN_LEFT_MID);
    lv_obj_set_x(lv_obj_get_child(s->share_item, 0), 14);
    lv_obj_t *clear = button(s->sheet_menu, _(""
                                              LV_SYMBOL_TRASH
                                              "  Delete the history"), 0xFF9AA6, 0x120C1E, 0);
    s->sheet_hint = text(s->sheet_menu, "", meshcore_typography_mono(), 0x7F7598);
    if (clear == NULL || s->sheet_hint == NULL || lv_obj_add_event_cb(clear, clear_asked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(clear, menu_width, c ? 40 : 52);
    lv_obj_set_style_radius(clear, 8, 0);
    lv_obj_set_style_bg_color(clear, lv_color_hex(0x3A2554), LV_STATE_PRESSED);
    lv_obj_set_align(lv_obj_get_child(clear, 0), LV_ALIGN_LEFT_MID);
    lv_obj_set_x(lv_obj_get_child(clear, 0), 14);
    s->remove_item = button(s->sheet_menu, remove_label(MESHCORE_CONVERSATION_CHANNEL), 0xFF9AA6, 0x120C1E, 0);
    if (s->remove_item == NULL || lv_obj_add_event_cb(s->remove_item, remove_asked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_move_to_index(s->remove_item, lv_obj_get_index(clear) + 1);
    lv_obj_set_size(s->remove_item, menu_width, c ? 40 : 52);
    lv_obj_set_style_radius(s->remove_item, 8, 0);
    lv_obj_set_style_bg_color(s->remove_item, lv_color_hex(0x3A2554), LV_STATE_PRESSED);
    lv_obj_set_align(lv_obj_get_child(s->remove_item, 0), LV_ALIGN_LEFT_MID);
    lv_obj_set_x(lv_obj_get_child(s->remove_item, 0), 14);
    lv_label_set_long_mode(s->sheet_hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->sheet_hint, menu_width);
    lv_obj_set_style_pad_all(s->sheet_hint, 6, 0);
    /* Compact: no room for it under three actions; the history confirmation
     * says it anyway. */
    lv_obj_set_hidden(s->sheet_hint, c);

    s->sheet_confirm = box(s->sheet, false);
    if (s->sheet_confirm == NULL)
        return false;
    lv_obj_set_size(s->sheet_confirm, confirm_width, LV_SIZE_CONTENT);
    column(s->sheet_confirm, c ? 6 : 12);
    lv_obj_set_style_pad_all(s->sheet_confirm, c ? 6 : 14, 0);
    lv_obj_set_hidden(s->sheet_confirm, true);
    lv_obj_t *title = text(s->sheet_confirm, _("Delete the history?"), meshcore_typography_navigation(c ? 320 : 1280),
                           0xF3EFFF);
    s->confirm_title = title;
    s->confirm_text = text(s->sheet_confirm, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0xB4A7C8);
    lv_obj_t *actions = box(s->sheet_confirm, false);
    if (title == NULL || s->confirm_text == NULL || actions == NULL)
        return false;
    lv_label_set_long_mode(s->confirm_text, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->confirm_text, lv_pct(100));
    lv_obj_set_style_text_line_space(s->confirm_text, 4, 0);
    lv_obj_set_size(actions, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(actions, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(actions, 10, 0);
    lv_obj_set_style_pad_top(actions, 4, 0);
    lv_obj_t *cancel = button(actions, _("Cancel"), 0xE0CDFC, 0x1B1426, 0x514269);
    lv_obj_t *erase = button(actions, _(""
                                        LV_SYMBOL_TRASH
                                        "  Erase"), 0xFFC3CB, 0x5A1E2C, 0xFF9AA6);
    s->confirm_action = erase;
    if (cancel == NULL || erase == NULL || lv_obj_add_event_cb(cancel, sheet_cancel, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(erase, erase_confirmed, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(cancel, LV_SIZE_CONTENT, c ? 38 : 48);
    lv_obj_set_size(erase, LV_SIZE_CONTENT, c ? 38 : 48);
    lv_obj_set_style_pad_hor(cancel, c ? 10 : 22, 0);
    lv_obj_set_style_pad_hor(erase, c ? 10 : 22, 0);
    lv_obj_set_style_bg_color(erase, lv_color_hex(0x7A2A3C), LV_STATE_PRESSED);
    return true;
}

lv_obj_t *meshcore_messages_create(lv_obj_t *workspace)
{
    lv_obj_t *body = meshcore_workspace_body(workspace), *stage = meshcore_workspace_stage(workspace);
    if (body == NULL || stage == NULL)
        return NULL;
    messages_t *s = lv_zalloc(sizeof(*s));
    if (s == NULL)
        return NULL;
    s->workspace = workspace;
    s->filter = MESHCORE_CONVERSATION_DIRECT;
    s->row_menu = SIZE_MAX;
    s->compact = meshcore_ui_compact(workspace);
    s->read_timer = lv_timer_create(read_later, 1, s);
    if (s->read_timer == NULL || lv_obj_add_event_cb(workspace, workspace_deleted, LV_EVENT_DELETE, s) == NULL) {
        if (s->read_timer)
            lv_timer_delete(s->read_timer);
        lv_free(s);
        return NULL;
    }
    lv_timer_pause(s->read_timer);
    /* From here the workspace owns the state: failures delete objects only. */
    s->list = box(body, false);
    if (s->list == NULL || !meshcore_ui_scroller(s->list))
        goto fail;
    lv_obj_set_user_data(s->list, s);
    lv_obj_set_size(s->list, lv_pct(100), lv_pct(100));
    column(s->list, 0);
    lv_obj_set_style_border_width(s->list, 1, 0);
    lv_obj_set_style_border_color(s->list, lv_color_hex(0x2C2438), 0);
    lv_obj_set_style_bg_color(s->list, lv_color_hex(0x08080F), 0);
    lv_obj_set_style_bg_opa(s->list, 110, 0);
    lv_obj_set_style_pad_top(s->list, 4, 0);
    if (lv_obj_add_event_cb(s->list, list_scrolled, LV_EVENT_SCROLL_BEGIN, s) == NULL || !build_sheet(s, body))
        goto fail;
    for (unsigned int i = 0; i < 3; ++i) {
        lv_obj_t *card = meshcore_workspace_card(workspace, i);
        if (card == NULL || lv_obj_add_event_cb(card, card_clicked, LV_EVENT_CLICKED, s) == NULL)
            goto fail;
        lv_obj_set_clickable(card, true);
    }
    meshcore_workspace_set_card_selected(workspace, 1);
    if (!build_chat(s, stage))
        goto fail;
    /* Header: mark everything read, add a channel; then their overlays. */
    lv_obj_t *header = meshcore_workspace_header(workspace);
    s->read_all = header ? header_button(s, header, LV_SYMBOL_OK, _("ALL READ"), false) : NULL;
    s->add_channel = header ? header_button(s, header, LV_SYMBOL_PLUS, _("CHANNEL"), true) : NULL;
    s->channels = meshcore_channel_sheet_create(workspace, s->compact, channel_added, s);
    s->share = meshcore_share_create(workspace, s->compact);
    s->scanner = meshcore_scanner_create(workspace, s->compact);
    if (s->read_all == NULL || s->add_channel == NULL || s->channels == NULL || s->share == NULL || s->scanner == NULL ||
        lv_obj_add_event_cb(s->read_all, read_all_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(s->add_channel, add_channel_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;
    lv_obj_set_hidden(s->read_all, true);
    meshcore_channel_sheet_set_scan(s->channels, open_scanner, s);
    meshcore_workspace_header_changed(workspace);
    build_list(s, true);
    return s->list;
fail:
    LV_LOG_ERROR("Cannot assemble the Messages screen");
    if (s->list != NULL) {
        lv_obj_set_user_data(s->list, NULL);
        lv_obj_delete(s->list);
        s->list = NULL;
    }
    if (s->sheet_scrim != NULL)
        lv_obj_delete(s->sheet_scrim);
    if (s->sheet != NULL)
        lv_obj_delete(s->sheet);
    s->sheet_scrim = s->sheet = NULL;
    if (s->chat != NULL) {
        lv_obj_delete(s->chat);
        s->chat = NULL;
    }
    lv_obj_t *extra[] = {s->read_all, s->add_channel, s->channels, s->share, s->scanner};
    for (size_t i = 0; i < sizeof(extra) / sizeof(extra[0]); ++i)
        if (extra[i] != NULL)
            lv_obj_delete(extra[i]);
    s->read_all = s->add_channel = s->channels = s->share = s->scanner = NULL;
    meshcore_workspace_header_changed(workspace);
    return NULL;
}

void meshcore_messages_bind_model(lv_obj_t *messages, meshcore_model_t *model)
{
    messages_t *s = state(messages);
    if (s == NULL)
        return;
    meshcore_messages_close(messages);
    s->model = model;
    meshcore_channel_sheet_bind_model(s->channels, model);
    meshcore_scanner_bind_model(s->scanner, model);
    update_header(s);
    build_list(s, true);
}

void meshcore_messages_update(lv_obj_t *messages)
{
    messages_t *s = state(messages);
    if (s == NULL)
        return;
    update_header(s);
    meshcore_channel_sheet_update(s->channels);
    meshcore_scanner_update(s->scanner);
    if (!s->open) {
        build_list(s, false);
        return;
    }
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->conversation);
    if (c == NULL)
        return;
    head_texts(s);
    apply_login(s);
    size_t limit = meshcore_model_text_limit(s->model, s->conversation);
    if (!s->login && limit != s->limit) {
        s->limit = limit;
        update_counter(s);
    }
    build_history(s, false);
    /* A message arrived in the open conversation: read it, but not from here
     * (a model listener may be running). */
    if (c->unread != 0)
        lv_timer_resume(s->read_timer);
}

void meshcore_messages_set_filter(lv_obj_t *messages, meshcore_conversation_type_t type)
{
    messages_t *s = state(messages);
    if (s == NULL || (unsigned int)type > MESHCORE_CONVERSATION_ROOM)
        return;
    close_row_menu(s);
    s->filter = type;
    for (int i = 0; i < 3; ++i)
        if (card_types[i] == type)
            meshcore_workspace_set_card_selected(s->workspace, i);
    build_list(s, true);
}

bool meshcore_messages_open(lv_obj_t *messages, size_t conversation)
{
    messages_t *s = state(messages);
    if (s == NULL || meshcore_model_conversation(s->model, conversation) == NULL || s->chat == NULL)
        return false;
    close_row_menu(s);
    /* Open first: the list is no longer rebuilt, even by the notification
     * that marking as read triggers (the clicked row stays alive). */
    s->open = true;
    s->conversation = conversation;
    s->shown = MESHCORE_MESSAGES_PAGE;
    s->to_top = false;
    const meshcore_conversation_t *opened = meshcore_model_conversation(s->model, conversation);
    lv_obj_set_hidden(s->chat_share, !(opened->type == MESHCORE_CONVERSATION_CHANNEL && opened->has_secret));
    meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_TEXT);
    lv_textarea_set_text(s->input, "");
    s->limit = meshcore_model_text_limit(s->model, conversation);
    s->login = s->logging = false;
    meshcore_field_set_sensitive(s->input, false);
    lv_textarea_set_placeholder_text(s->input, _("Write a message…"));
    lv_label_set_text(lv_obj_get_child(s->send, 0), _("SEND"));
    lv_obj_set_hidden(s->quick, false); /* 0.9.44; apply_login hides it for a room's password */
    lv_obj_set_hidden(s->where, false);
    apply_login(s); /* a room not logged in asks its password first */
    head_texts(s);
    meshcore_workspace_set_staged(s->workspace, true);
    lv_obj_update_layout(s->chat);
    build_history(s, true);
    meshcore_model_mark_conversation_read(s->model, conversation);
    return true;
}

void meshcore_messages_close(lv_obj_t *messages)
{
    messages_t *s = state(messages);
    if (s != NULL) {
        close_row_menu(s); /* closing also dismisses the list menu, */
        meshcore_channel_sheet_close(s->channels); /* the channel sheet */
        meshcore_share_hide(s->share);             /* the QR code */
        meshcore_scanner_close(s->scanner);        /* and the scanner */
    }
    if (s == NULL || !s->open)
        return;
    close_menu(s);
    show_keyboard(s, false);
    lv_timer_pause(s->read_timer);
    s->open = false;
    s->last_id = 0;
    lv_async_call_cancel(rebuild_history_async, s);
    s->earlier_button = NULL;
    lv_obj_clean(s->history);
    s->bubbles = 0;
    meshcore_workspace_set_staged(s->workspace, false);
    build_list(s, true);
}

bool meshcore_messages_snapshot(lv_obj_t *messages, meshcore_messages_snapshot_t *out)
{
    messages_t *s = state(messages);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->open = s->open;
    out->conversation = s->conversation;
    out->filter = s->filter;
    out->rows = s->rows;
    out->bubbles = s->bubbles;
    out->earlier = s->open ? s->earlier : 0;
    out->earlier_button = s->open ? s->earlier_button : NULL;
    out->keyboard = s->keyboard != NULL && !lv_obj_is_hidden(s->keyboard);
    out->menu = s->menu_id != 0;
    out->menu_message = s->menu_id;
    out->menu_resend = s->menu_resend != NULL && s->menu_id != 0 && !lv_obj_is_hidden(s->menu_resend) ? s->menu_resend : NULL;
    out->menu_delete = s->menu_id != 0 ? s->menu_delete : NULL;
    out->menu_path = s->menu_path != NULL && s->menu_id != 0 && !lv_obj_is_hidden(s->menu_path) ? s->menu_path : NULL;
    out->menu_info = s->menu_info != NULL && s->menu_id != 0 && !lv_obj_is_hidden(s->menu_info) ? s->menu_info : NULL;
    out->menu_reply = s->menu_reply != NULL && s->menu_id != 0 && !lv_obj_is_hidden(s->menu_reply) ? s->menu_reply : NULL;
    out->input = s->input;
    out->quick = s->quick != NULL && !lv_obj_is_hidden(s->quick) ? s->quick : NULL;
    out->where = s->where != NULL && !lv_obj_is_hidden(s->where) ? s->where : NULL;
    snprintf(out->note, sizeof(out->note), "%s", s->note != NULL && !lv_obj_is_hidden(s->note) ? lv_label_get_text(s->note) : "");
    out->positions = 0;
    if (s->history != NULL) /* 1.2.2: ON THE MAP chips shown */
        for (uint32_t i = 0; i < lv_obj_get_child_count(s->history); ++i) {
            lv_obj_t *item = lv_obj_get_child(s->history, i);
            for (uint32_t j = 0; j < lv_obj_get_child_count(item); ++j) {
                lv_obj_t *bubble = lv_obj_get_child(item, j);
                if (lv_obj_get_child_count(bubble) == 2) {
                    out->position_chip = lv_obj_get_child(bubble, 1);
                    ++out->positions;
                }
            }
        }
    out->replies_open = s->replies_open;
    memcpy(out->reply_items, s->reply_items, sizeof(out->reply_items));
    out->text_limit = s->limit;
    out->list_menu = s->row_menu != SIZE_MAX;
    out->list_confirm = s->row_menu != SIZE_MAX && s->confirming;
    out->list_remove = out->list_confirm && s->removing;
    out->list_menu_conversation = s->row_menu;
    out->read_all = !lv_obj_is_hidden(s->read_all);
    out->share = meshcore_share_shown(s->share);
    snprintf(out->share_url, sizeof(out->share_url), "%s", meshcore_share_url(s->share));
    out->chat_share = s->open && !lv_obj_is_hidden(s->chat_share) ? s->chat_share : NULL;
    out->login = s->open && s->login;
    out->logging = s->logging;
    snprintf(out->login_note, sizeof(out->login_note), "%s", out->login ? lv_label_get_text(s->login_note) : "");
    out->scanner = s->scanner;
    return true;
}

lv_obj_t *meshcore_messages_channel_sheet(lv_obj_t *messages)
{
    messages_t *s = state(messages);
    return s ? s->channels : NULL;
}

lv_obj_t *meshcore_messages_header_button(lv_obj_t *messages, bool add_channel)
{
    messages_t *s = state(messages);
    return s ? (add_channel ? s->add_channel : s->read_all) : NULL;
}
