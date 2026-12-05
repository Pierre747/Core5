#include "meshcore_messages.h"
#include "meshcore_home.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Card order on the Messages page: CHANNELS, DM, ROOMS. */
static const meshcore_conversation_type_t card_types[3] = {
    MESHCORE_CONVERSATION_CHANNEL, MESHCORE_CONVERSATION_DIRECT, MESHCORE_CONVERSATION_ROOM};

/* Keyboard keys with an action. LVGL symbols come from the fallback font. */
#define KEY_SHIFT LV_SYMBOL_UP
#define KEY_BACK LV_SYMBOL_BACKSPACE
#define KEY_HIDE LV_SYMBOL_DOWN
#define KEY_SEND LV_SYMBOL_NEW_LINE
#define KEY_SPACE "espace"
#define KEY_DIGITS "?123"
#define KEY_LETTERS "abc"
/* Delivery ticks, as in text messaging: one when transmitted, two when a
 * DM is acknowledged. MeshCore has no read receipt, so there is no "lu". */
#define TICK LV_SYMBOL_OK

typedef struct {
    lv_obj_t *workspace, *list;
    /* Conversation view, children of the workspace stage. */
    lv_obj_t *chat, *name, *meta, *history, *input, *count, *send, *keyboard, *scrim, *menu, *menu_bubble;
    /* Conversation menu over the list (long press on a row), in the body. */
    lv_obj_t *sheet_scrim, *sheet, *sheet_menu, *sheet_hint, *sheet_confirm, *confirm_text, *menu_row;
    meshcore_model_t *model; /* borrowed */
    lv_timer_t *read_timer;  /* deferred "mark as read" (never from a listener) */
    meshcore_conversation_type_t filter;
    size_t conversation, rows, bubbles, limit;
    size_t row_menu; /* conversation of the list menu, SIZE_MAX when closed */
    bool confirming;
    uint32_t list_signature, history_signature, last_id, menu_id;
    bool open, upper, compact;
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

/* Scrollbar in the CORE5 charter: thin violet gradient on a dark rail. The
 * rail is drawn by draw_rail() only while the content overflows. */
static void draw_rail(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (layer == NULL || lv_obj_get_scroll_top(obj) + lv_obj_get_scroll_bottom(obj) <= 0)
        return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int32_t border = lv_obj_get_style_border_width(obj, 0);
    lv_area_t rail = {a.x2 - border - 9, a.y1 + border, a.x2 - border, a.y2 - border};
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(0x150F20);
    d.bg_opa = LV_OPA_COVER;
    lv_draw_rect(layer, &d, &rail);
    rail.x2 = rail.x1;
    d.bg_color = lv_color_hex(0x2A2038);
    lv_draw_rect(layer, &d, &rail);
}

static bool scroller(lv_obj_t *obj)
{
    lv_obj_set_scrollable(obj, true);
    lv_obj_set_scroll_dir(obj, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_elastic(obj, false);
    lv_obj_set_style_pad_right(obj, 14, 0); /* content stays left of the rail */
    lv_obj_set_style_width(obj, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(obj, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_ver(obj, 8, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xC99AFF), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x7B4FD0), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xE2CCFF), LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x9A6BE8), LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    return lv_obj_add_event_cb(obj, draw_rail, LV_EVENT_DRAW_MAIN_END, NULL) != NULL;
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
            snprintf(out, MESHCORE_HOME_TEXT_SIZE, "il y a %u j", (unsigned int)(days > 999U ? 999U : days));
        else
            snprintf(out, MESHCORE_HOME_TEXT_SIZE, "%s%02u:%02u", days == 1 ? "hier " : "", (unsigned int)hour,
                     (unsigned int)minute);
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
    message_time(m, msg, when);
    if (msg->status != MESHCORE_MESSAGE_RECEIVED && msg->attempts > 1)
        snprintf(tries, sizeof(tries), " • %u essais", (unsigned int)msg->attempts);
    switch (msg->status) {
    case MESHCORE_MESSAGE_RECEIVED:
        if (!msg->has_hops)
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s", when);
        else if (msg->hops == 0)
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s • direct", when);
        else
            snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s • %u saut%s", when, (unsigned int)msg->hops,
                     msg->hops > 1 ? "s" : "");
        break;
    case MESHCORE_MESSAGE_PENDING:
        snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s • envoi…%s", when, tries);
        break;
    case MESHCORE_MESSAGE_DELIVERED: /* two ticks: the recipient acknowledged */
        snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s • reçu " TICK TICK "%s", when, tries);
        break;
    case MESHCORE_MESSAGE_SENT: /* one tick: left the radio */
        snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s • %s " TICK "%s", when,
                 c->type == MESHCORE_CONVERSATION_DIRECT ? "envoyé"
                 : c->type == MESHCORE_CONVERSATION_ROOM ? "envoyé au salon" : "diffusé",
                 tries);
        break;
    case MESHCORE_MESSAGE_FAILED:
        snprintf(out, MESHCORE_MESSAGES_STATUS_SIZE, "%s • non reçu%s • appui long pour renvoyer", when, tries);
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

static void preview_text(const meshcore_conversation_t *c, const meshcore_message_t *last, char *out, size_t size)
{
    if (last == NULL)
        snprintf(out, size, "Aucun message");
    else if (last->status != MESHCORE_MESSAGE_RECEIVED)
        snprintf(out, size, "Vous : %s", last->text);
    else if (c->type == MESHCORE_CONVERSATION_DIRECT)
        snprintf(out, size, "%s", last->text);
    else
        snprintf(out, size, "%s : %s", last->sender, last->text);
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
        initials(c->name, letters);
    lv_obj_t *mark = text(avatar, letters, meshcore_typography_navigation(s->compact ? 320 : 1280), 0xD9C4FF);
    if (mark == NULL)
        return false;
    lv_obj_center(mark);

    int32_t x = s->compact ? 50 : 86;
    lv_obj_t *name = text(row, c->name, meshcore_typography_navigation(s->compact ? 320 : 1280), 0xEFE6FF);
    char preview[MESHCORE_MODEL_NAME_SIZE + MESHCORE_MODEL_TEXT_SIZE + 8];
    preview_text(c, last, preview, sizeof(preview));
    lv_obj_t *line = text(row, preview, meshcore_typography_mono(), 0x9D96B3);
    lv_obj_t *time = text(row, when, meshcore_typography_mono(), 0x8F84A6);
    if (name == NULL || line == NULL || time == NULL)
        return false;
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(line, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(name, lv_pct(s->compact ? 55 : 72));
    lv_obj_set_width(line, lv_pct(s->compact ? 55 : 72));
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
        h = hash_text(h, c->name);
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
    static const char *const notes[] = {"Canaux : diffusion sans accusé de réception",
                                        "Messages directs : accusé de réception à la livraison",
                                        "Salons : le serveur garde l’historique"};
    char note[128];
    snprintf(note, sizeof(note), "%s%s%s", n == 0 ? "Aucune conversation • " : "", notes[s->filter],
             simulated ? " • données fictives" : "");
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
    if (s->menu_row != NULL)
        lv_obj_remove_state(s->menu_row, LV_STATE_CHECKED);
    s->menu_row = NULL;
    s->row_menu = SIZE_MAX;
    s->confirming = false;
}

static void local_only(const meshcore_conversation_t *c, char *out, size_t size)
{
    if (c->type == MESHCORE_CONVERSATION_DIRECT)
        snprintf(out, size, "Sur cet appareil uniquement : %s garde ses messages.", c->name);
    else if (c->type == MESHCORE_CONVERSATION_ROOM)
        snprintf(out, size, "Sur cet appareil uniquement : le serveur du salon garde son historique.");
    else
        snprintf(out, size, "Sur cet appareil uniquement : les autres membres gardent leurs messages.");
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
    local_only(c, hint, sizeof(hint));
    lv_label_set_text(s->sheet_hint, hint);
    lv_obj_set_hidden(s->sheet_menu, false);
    lv_obj_set_hidden(s->sheet_confirm, true);
    lv_obj_set_hidden(s->sheet_scrim, false);
    lv_obj_set_hidden(s->sheet, false);
    place_sheet(s, row);
}

static void show_confirm(messages_t *s)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->row_menu);
    if (c == NULL)
        return;
    char hint[MESHCORE_MODEL_NAME_SIZE + 96], text[2 * MESHCORE_MODEL_NAME_SIZE + 192];
    local_only(c, hint, sizeof(hint));
    if (c->count == 0)
        snprintf(text, sizeof(text), "« %s » ne contient aucun message.\n%s", c->name, hint);
    else
        snprintf(text, sizeof(text), "« %s » : %u message%s effacé%s de cet appareil.\n%s", c->name,
                 (unsigned int)c->count, c->count > 1 ? "s" : "", c->count > 1 ? "s" : "", hint);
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

static void clear_asked(lv_event_t *e) { show_confirm(lv_event_get_user_data(e)); }
static void sheet_cancel(lv_event_t *e) { close_row_menu(lv_event_get_user_data(e)); }
static void list_scrolled(lv_event_t *e) { close_row_menu(lv_event_get_user_data(e)); }

static void erase_confirmed(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    size_t index = s->row_menu;
    close_row_menu(s); /* before the write: the list is rebuilt by it */
    if (s->model != NULL && !meshcore_model_clear_conversation(s->model, index))
        LV_LOG_WARN("Conversation history cannot be cleared");
}

/* ---- Conversation view -------------------------------------------------- */

static void close_menu(messages_t *s)
{
    if (s->menu == NULL || s->menu_id == 0)
        return;
    lv_obj_set_hidden(s->menu, true);
    lv_obj_set_hidden(s->scrim, true);
    if (s->menu_bubble != NULL)
        lv_obj_set_style_border_width(s->menu_bubble, 1, 0);
    s->menu_bubble = NULL;
    s->menu_id = 0;
}

static void show_keyboard(messages_t *s, bool shown)
{
    if (s->keyboard == NULL || lv_obj_is_hidden(s->keyboard) != shown)
        return;
    lv_obj_set_hidden(s->keyboard, !shown);
    /* The input shows its cursor and focus only while the keyboard is up. */
    lv_keyboard_set_textarea(s->keyboard, shown ? s->input : NULL);
    if (shown) {
        close_menu(s);
        scroll_to_end(s->history);
    } else {
        lv_obj_remove_state(s->input, LV_STATE_FOCUSED);
    }
}

static void open_menu(messages_t *s, lv_obj_t *bubble, uint32_t id)
{
    size_t index = 0;
    const meshcore_message_t *msg = meshcore_model_find_message(s->model, id, &index);
    if (msg == NULL || index != s->conversation || msg->status != MESHCORE_MESSAGE_FAILED)
        return;
    show_keyboard(s, false);
    close_menu(s);
    s->menu_id = id;
    s->menu_bubble = bubble;
    lv_obj_set_style_border_width(bubble, 2, 0);
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_set_hidden(s->menu, false);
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

static bool add_message(messages_t *s, const meshcore_conversation_t *c, const meshcore_message_t *msg,
                        const char *status, int32_t max_width)
{
    bool own = msg->status != MESHCORE_MESSAGE_RECEIVED, failed = msg->status == MESHCORE_MESSAGE_FAILED;
    lv_obj_t *item = box(s->history, false);
    if (item == NULL)
        return false;
    lv_obj_set_size(item, lv_pct(100), LV_SIZE_CONTENT);
    column(item, 4);
    lv_obj_set_flex_align(item, LV_FLEX_ALIGN_START, own ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START,
                          own ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START);
    if (!own && c->type != MESHCORE_CONVERSATION_DIRECT && text(item, msg->sender, meshcore_typography_mono(), 0xB49BE0) == NULL)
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
    if (failed && own) {
        /* Long press: the only action MeshCore allows on a message. */
        lv_obj_set_user_data(bubble, (void *)(uintptr_t)msg->id);
        lv_obj_set_style_shadow_color(bubble, lv_color_hex(0xFF7A8A), LV_STATE_PRESSED);
        lv_obj_set_style_shadow_width(bubble, 18, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_opa(bubble, 90, LV_STATE_PRESSED);
        if (lv_obj_add_event_cb(bubble, bubble_long_pressed, LV_EVENT_LONG_PRESSED, s) == NULL)
            return false;
    }
    ++s->bubbles;
    return true;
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
    for (size_t k = 0; k < c->count; ++k) {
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
    int32_t width = lv_obj_get_content_width(s->history);
    int32_t max_width = (width > 0 ? width : 600) * 62 / 100 - (s->compact ? 16 : 28);
    for (size_t k = 0; k < c->count; ++k) {
        const meshcore_message_t *msg = meshcore_model_message(s->model, s->conversation, k);
        meshcore_messages_status_text(s->model, s->conversation, msg, status);
        if (!add_message(s, c, msg, status, max_width)) {
            LV_LOG_ERROR("Cannot build the conversation");
            break;
        }
    }
    if (c->count == 0) {
        lv_obj_t *empty = text(s->history, "AUCUN MESSAGE", meshcore_typography_mono(), 0x7D7394);
        if (empty != NULL)
            lv_obj_set_align(empty, LV_ALIGN_CENTER);
    }
    if (newer || at_end)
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
        snprintf(meta, sizeof(meta), "%s • CLÉ PARTAGÉE • SANS ACCUSÉ", c->channel == 0 ? "CANAL PUBLIC" : "CANAL PRIVÉ");
    } else if (c->type == MESHCORE_CONVERSATION_ROOM) {
        snprintf(meta, sizeof(meta), "SALON • HISTORIQUE CONSERVÉ PAR LE SERVEUR");
    } else {
        const meshcore_node_t *node = meshcore_model_find_node(s->model, c->key);
        if (node != NULL && node->has_signal)
            snprintf(meta, sizeof(meta), "MESSAGE DIRECT • %d dBm • %d.%d dB", (int)node->rssi_dbm,
                     node->snr_tenth_db / 10, (node->snr_tenth_db < 0 ? -node->snr_tenth_db : node->snr_tenth_db) % 10);
        else
            snprintf(meta, sizeof(meta), "MESSAGE DIRECT • ACCUSÉ DE RÉCEPTION");
    }
    if (strcmp(lv_label_get_text(s->name), c->name) != 0)
        lv_label_set_text(s->name, c->name);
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
    lv_obj_set_style_text_color(s->count, lv_color_hex(used + 10U >= s->limit ? 0xFFC3CB : 0x7F7598), 0);
    bool empty = used == 0;
    if (lv_obj_has_state(s->send, LV_STATE_DISABLED) != empty)
        lv_obj_set_state(s->send, LV_STATE_DISABLED, empty);
}

/* Trimmed copy of the input; the model validates UTF-8 and the limit again. */
static void send_now(messages_t *s)
{
    if (!s->open || s->model == NULL)
        return;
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
static void scrim_pressed(lv_event_t *e) { close_menu(lv_event_get_user_data(e)); }

static void resend_clicked(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t id = s->menu_id;
    close_menu(s);
    if (s->model != NULL && id != 0 && !meshcore_model_resend_message(s->model, id, now_of(s->model)))
        LV_LOG_WARN("Message cannot be resent");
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

static void key_pressed(lv_event_t *e)
{
    messages_t *s = lv_event_get_user_data(e);
    uint32_t button = lv_buttonmatrix_get_selected_button(s->keyboard);
    const char *key = button == LV_BUTTONMATRIX_BUTTON_NONE ? NULL : lv_buttonmatrix_get_button_text(s->keyboard, button);
    if (key == NULL)
        return;
    if (strcmp(key, KEY_SHIFT) == 0) {
        s->upper = !s->upper;
        lv_keyboard_set_mode(s->keyboard, s->upper ? LV_KEYBOARD_MODE_USER_2 : LV_KEYBOARD_MODE_USER_1);
    } else if (strcmp(key, KEY_DIGITS) == 0) {
        s->upper = false;
        lv_keyboard_set_mode(s->keyboard, LV_KEYBOARD_MODE_USER_3);
    } else if (strcmp(key, KEY_LETTERS) == 0) {
        lv_keyboard_set_mode(s->keyboard, LV_KEYBOARD_MODE_USER_1);
    } else if (strcmp(key, KEY_BACK) == 0) {
        lv_textarea_delete_char(s->input);
    } else if (strcmp(key, KEY_HIDE) == 0) {
        show_keyboard(s, false);
    } else if (strcmp(key, KEY_SEND) == 0) {
        send_now(s);
    } else {
        lv_textarea_add_text(s->input, strcmp(key, KEY_SPACE) == 0 ? " " : key);
        if (s->upper) { /* one capital, then back to lower case */
            s->upper = false;
            lv_keyboard_set_mode(s->keyboard, LV_KEYBOARD_MODE_USER_1);
        }
    }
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
    lv_free(s);
}

/* ---- Construction --------------------------------------------------------- */

/* AZERTY maps: lower case, one capital, digits and accents. */
static const char *const map_lower[] = {
    "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "\n",
    KEY_SHIFT, "w", "x", "c", "v", "b", "n", "é", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_SEND, ""};
static const char *const map_upper[] = {
    "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "\n",
    KEY_SHIFT, "W", "X", "C", "V", "B", "N", "É", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_SEND, ""};
static const char *const map_digits[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "à", "â", "ç", "è", "ê", "ë", "î", "ï", "ô", "ù", "\n",
    "!", "@", "#", "€", "&", "-", "+", "(", ")", KEY_BACK, "\n",
    KEY_HIDE, KEY_LETTERS, ":", KEY_SPACE, "/", "«", "»", KEY_SEND, ""};
#define N LV_BUTTONMATRIX_CTRL_NO_REPEAT
#define A (LV_BUTTONMATRIX_CTRL_NO_REPEAT | LV_BUTTONMATRIX_CTRL_CHECKED) /* action key style */
#define W(width, flags) ((lv_buttonmatrix_ctrl_t)((width) | (flags)))
static const lv_buttonmatrix_ctrl_t ctrl_letters[] = {
    N, N, N, N, N, N, N, N, N, N,
    N, N, N, N, N, N, N, N, N, N,
    W(3, A), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N),
    W(3, LV_BUTTONMATRIX_CTRL_CHECKED), /* backspace repeats */
    W(2, A), W(2, A), W(1, N), W(7, N), W(1, N), W(1, N), W(3, A)};
static const lv_buttonmatrix_ctrl_t ctrl_digits[] = {
    N, N, N, N, N, N, N, N, N, N,
    N, N, N, N, N, N, N, N, N, N,
    W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N),
    W(3, LV_BUTTONMATRIX_CTRL_CHECKED),
    W(2, A), W(2, A), W(1, N), W(6, N), W(1, N), W(1, N), W(1, N), W(3, A)};
#undef N
#undef A
#undef W

static lv_obj_t *build_keyboard(messages_t *s)
{
    lv_obj_t *kb = lv_keyboard_create(s->chat);
    if (kb == NULL)
        return NULL;
    /* Keys are handled here: byte limit, one-shot capital, send. */
    lv_obj_remove_event_cb(kb, lv_keyboard_def_event_cb);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_1, map_lower, ctrl_letters);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_2, map_upper, ctrl_letters);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_3, map_digits, ctrl_digits);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_USER_1);
    lv_obj_set_size(kb, lv_pct(100), s->compact ? 150 : 236);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x0A0812), 0);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(kb, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(kb, 1, 0);
    lv_obj_set_style_border_color(kb, lv_color_hex(0x2F2540), 0);
    lv_obj_set_style_radius(kb, 0, 0);
    lv_obj_set_style_pad_all(kb, s->compact ? 4 : 8, 0);
    lv_obj_set_style_pad_gap(kb, s->compact ? 4 : 7, 0);
    lv_obj_set_style_text_font(kb, meshcore_typography_controls(), LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, lv_color_hex(0xECE4FB), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x1A1326), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_border_color(kb, lv_color_hex(0x3A2D52), LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 1, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x2A1C40), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, lv_color_hex(0xD9C4FF), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x3B2368), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(kb, lv_color_hex(0x9A6BE8), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_hidden(kb, true);
    if (lv_obj_add_event_cb(kb, key_pressed, LV_EVENT_VALUE_CHANGED, s) == NULL)
        return NULL;
    return kb;
}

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
    lv_obj_t *back = button(head, LV_SYMBOL_LEFT "  Retour", 0xE0CDFC, 0x1B1426, 0x514269);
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

    s->history = box(s->chat, true);
    if (s->history == NULL || !scroller(s->history))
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
    s->input = lv_textarea_create(composer);
    if (s->input == NULL)
        return false;
    lv_textarea_set_one_line(s->input, true);
    lv_textarea_set_placeholder_text(s->input, "Écrire un message…");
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
    lv_obj_set_style_border_color(s->input, lv_color_hex(0xC59BFF), LV_PART_CURSOR);
    s->count = text(composer, "0/0", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x7F7598);
    s->send = button(composer, "ENVOYER", 0xFFFFFF, 0x5B31A8, 0x9A6BE8);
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

    s->keyboard = build_keyboard(s);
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
    lv_obj_set_style_shadow_width(s->menu, 24, 0);
    lv_obj_set_style_shadow_color(s->menu, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(s->menu, 150, 0);
    lv_obj_t *resend = button(s->menu, LV_SYMBOL_REFRESH "  Renvoyer", 0xFFC3CB, 0x120C1E, 0);
    lv_obj_t *hint = text(s->menu, "Aucun accusé de réception du destinataire.", meshcore_typography_mono(), 0x7F7598);
    if (resend == NULL || hint == NULL || lv_obj_add_event_cb(resend, resend_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(resend, c ? 180 : 260, c ? 40 : 52);
    lv_obj_set_style_bg_color(resend, lv_color_hex(0x3A2554), LV_STATE_PRESSED);
    lv_obj_set_style_radius(resend, 8, 0);
    lv_obj_set_align(lv_obj_get_child(resend, 0), LV_ALIGN_LEFT_MID);
    lv_obj_set_x(lv_obj_get_child(resend, 0), 14);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(hint, c ? 180 : 260);
    lv_obj_set_style_pad_all(hint, 6, 0);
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
    lv_obj_set_style_shadow_width(p, 24, 0);
    lv_obj_set_style_shadow_color(p, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(p, 150, 0);
    lv_obj_set_hidden(p, true);
    return p;
}

static bool build_sheet(messages_t *s, lv_obj_t *body)
{
    bool c = s->compact;
    int32_t menu_width = c ? 220 : 300, confirm_width = c ? 250 : 440;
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
    lv_obj_t *clear = button(s->sheet_menu, LV_SYMBOL_TRASH "  Supprimer l’historique", 0xFF9AA6, 0x120C1E, 0);
    s->sheet_hint = text(s->sheet_menu, "", meshcore_typography_mono(), 0x7F7598);
    if (clear == NULL || s->sheet_hint == NULL || lv_obj_add_event_cb(clear, clear_asked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(clear, menu_width, c ? 40 : 52);
    lv_obj_set_style_radius(clear, 8, 0);
    lv_obj_set_style_bg_color(clear, lv_color_hex(0x3A2554), LV_STATE_PRESSED);
    lv_obj_set_align(lv_obj_get_child(clear, 0), LV_ALIGN_LEFT_MID);
    lv_obj_set_x(lv_obj_get_child(clear, 0), 14);
    lv_label_set_long_mode(s->sheet_hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->sheet_hint, menu_width);
    lv_obj_set_style_pad_all(s->sheet_hint, 6, 0);

    s->sheet_confirm = box(s->sheet, false);
    if (s->sheet_confirm == NULL)
        return false;
    lv_obj_set_size(s->sheet_confirm, confirm_width, LV_SIZE_CONTENT);
    column(s->sheet_confirm, c ? 6 : 12);
    lv_obj_set_style_pad_all(s->sheet_confirm, c ? 6 : 14, 0);
    lv_obj_set_hidden(s->sheet_confirm, true);
    lv_obj_t *title = text(s->sheet_confirm, "Supprimer l’historique ?", meshcore_typography_navigation(c ? 320 : 1280),
                           0xF3EFFF);
    s->confirm_text = text(s->sheet_confirm, "", meshcore_typography_mono(), 0xB4A7C8);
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
    lv_obj_t *cancel = button(actions, "Annuler", 0xE0CDFC, 0x1B1426, 0x514269);
    lv_obj_t *erase = button(actions, LV_SYMBOL_TRASH "  Effacer", 0xFFC3CB, 0x5A1E2C, 0xFF9AA6);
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
    if (s->list == NULL || !scroller(s->list))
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
    return NULL;
}

void meshcore_messages_bind_model(lv_obj_t *messages, meshcore_model_t *model)
{
    messages_t *s = state(messages);
    if (s == NULL)
        return;
    meshcore_messages_close(messages);
    s->model = model;
    build_list(s, true);
}

void meshcore_messages_update(lv_obj_t *messages)
{
    messages_t *s = state(messages);
    if (s == NULL)
        return;
    if (!s->open) {
        build_list(s, false);
        return;
    }
    const meshcore_conversation_t *c = meshcore_model_conversation(s->model, s->conversation);
    if (c == NULL)
        return;
    head_texts(s);
    size_t limit = meshcore_model_text_limit(s->model, s->conversation);
    if (limit != s->limit) {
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
    s->upper = false;
    lv_textarea_set_text(s->input, "");
    s->limit = meshcore_model_text_limit(s->model, conversation);
    update_counter(s);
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
    if (s != NULL)
        close_row_menu(s); /* closing also dismisses the list menu */
    if (s == NULL || !s->open)
        return;
    close_menu(s);
    show_keyboard(s, false);
    lv_timer_pause(s->read_timer);
    s->open = false;
    s->last_id = 0;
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
    out->keyboard = s->keyboard != NULL && !lv_obj_is_hidden(s->keyboard);
    out->menu = s->menu_id != 0;
    out->menu_message = s->menu_id;
    out->text_limit = s->limit;
    out->list_menu = s->row_menu != SIZE_MAX;
    out->list_confirm = s->row_menu != SIZE_MAX && s->confirming;
    out->list_menu_conversation = s->row_menu;
    return true;
}
