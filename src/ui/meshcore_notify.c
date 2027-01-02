#include "app/meshcore_radio_link.h"
#include "meshcore_notify.h"
#include "meshcore_motion.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_seen.h"
#include "meshcore_device.h"
#include "meshcore_typography.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    meshcore_notify_ops_t ops;
    const meshcore_model_t *model;
    lv_obj_t *banner, *title, *text;
    lv_timer_t *hide_timer;
    uint32_t last_id;      /* newest received message already announced or seen */
    size_t conversation;
    unsigned int count;
    bool mixed;            /* the banner covers several conversations */
    uint32_t contacts_seen; /* new-contact count already announced or seen */
    bool contact;          /* the banner shows a new contact */
    bool update;           /* the banner shows a new version */
    bool radio;            /* the banner warns of two radios (0.9.28) */
    bool system;           /* a note from the system: a tap only closes it (0.9.31) */
    uint8_t node[MESHCORE_MODEL_KEY_PREFIX];
} notify_t;

static notify_t *state(lv_obj_t *notify) { return notify ? lv_obj_get_user_data(notify) : NULL; }

static void slide_y(void *obj, int32_t v) { lv_obj_set_style_translate_y(obj, v, 0); }

static void hide(notify_t *n)
{
    if (n->hide_timer != NULL)
        lv_timer_delete(n->hide_timer);
    n->hide_timer = NULL;
    n->count = 0;
    n->mixed = false;
    n->contact = false;
    n->update = false;
    n->radio = false;
    n->system = false;
    lv_anim_delete(n->banner, slide_y);
    lv_obj_set_style_translate_y(n->banner, 0, 0);
    lv_obj_set_hidden(n->banner, true);
}

static void hide_due(lv_timer_t *t)
{
    notify_t *n = lv_timer_get_user_data(t);
    n->hide_timer = NULL; /* one-shot: LVGL deletes it after this call */
    hide(n);
}

static void clicked(lv_event_t *e)
{
    notify_t *n = lv_event_get_user_data(e);
    size_t conversation = n->conversation;
    bool contact = n->contact, update = n->update, radio = n->radio, system = n->system;
    uint8_t node[MESHCORE_MODEL_KEY_PREFIX];
    memcpy(node, n->node, sizeof(node));
    hide(n);
    if (system) {
        /* a note: read, closed */
    } else if (radio) {
        if (n->ops.open_radio != NULL)
            n->ops.open_radio(n->ops.user);
    } else if (update) {
        if (n->ops.open_update != NULL)
            n->ops.open_update(n->ops.user);
    } else if (contact) {
        if (n->ops.open_node != NULL)
            n->ops.open_node(n->ops.user, node);
    } else if (n->ops.open != NULL) {
        n->ops.open(n->ops.user, conversation);
    }
}

static void deleted(lv_event_t *e)
{
    notify_t *n = lv_event_get_user_data(e);
    if (n->hide_timer != NULL)
        lv_timer_delete(n->hide_timer);
    lv_obj_set_user_data(n->banner, NULL);
    lv_free(n);
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int32_t width)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, "");
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(l, width, lv_font_get_line_height(font)); /* one line, cut with "…" */
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

lv_obj_t *meshcore_notify_create(lv_obj_t *layer, const meshcore_notify_ops_t *ops)
{
    if (layer == NULL)
        return NULL;
    notify_t *n = lv_malloc_zeroed(sizeof(*n));
    if (n == NULL)
        return NULL;
    if (ops != NULL)
        n->ops = *ops;
    lv_display_t *display = lv_obj_get_display(layer);
    bool compact = display != NULL && lv_display_get_horizontal_resolution(display) < 640;
    int32_t width = compact ? 300 : 620, pad = compact ? 8 : 14;
    lv_obj_t *b = lv_obj_create(layer);
    if (b == NULL) {
        lv_free(n);
        return NULL;
    }
    n->banner = b;
    lv_obj_set_user_data(b, n);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, width, LV_SIZE_CONTENT);
    lv_obj_align(b, LV_ALIGN_TOP_MID, 0, compact ? 6 : 60);
    lv_obj_set_style_pad_all(b, pad, 0);
    lv_obj_set_style_pad_row(b, compact ? 2 : 4, 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0xC99AFF), 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollable(b, false);
    lv_obj_set_clickable(b, true);
    lv_obj_set_hidden(b, true);
    int32_t inner = width - 2 * pad - 4;
    n->title = label(b, compact ? meshcore_typography_micro() : meshcore_typography_controls(), 0xE2CCFF, inner);
    n->text = n->title ? label(b, compact ? meshcore_typography_micro() : meshcore_typography_message(), 0xB7A3CF, inner)
                       : NULL;
    if (n->text == NULL || lv_obj_add_event_cb(b, clicked, LV_EVENT_CLICKED, n) == NULL ||
        lv_obj_add_event_cb(b, deleted, LV_EVENT_DELETE, n) == NULL) {
        lv_obj_set_user_data(b, NULL);
        lv_obj_delete(b); /* the delete callback may not be attached: free here */
        lv_free(n);
        return NULL;
    }
    return b;
}

/* Newest received message id over the model (0 when none). */
static uint32_t newest_received(const meshcore_model_t *model)
{
    uint32_t newest = 0;
    size_t conversations = meshcore_model_conversation_count(model);
    for (size_t c = 0; c < conversations; ++c) {
        const meshcore_conversation_t *conv = meshcore_model_conversation(model, c);
        for (size_t i = 0; conv != NULL && i < conv->count; ++i) {
            const meshcore_message_t *m = meshcore_model_message(model, c, i);
            if (m != NULL && m->status == MESHCORE_MESSAGE_RECEIVED && m->id > newest)
                newest = m->id;
        }
    }
    return newest;
}

void meshcore_notify_bind_model(lv_obj_t *notify, const meshcore_model_t *model)
{
    notify_t *n = state(notify);
    if (n == NULL)
        return;
    n->model = model;
    n->last_id = model != NULL ? newest_received(model) : 0;
    n->contacts_seen = meshcore_model_new_contact_count(model);
    hide(n);
}

void meshcore_notify_hide(lv_obj_t *notify)
{
    notify_t *n = state(notify);
    if (n != NULL)
        hide(n);
}

#define SLIDE_MS 180U /* 0.9.42 */

/* 0.9.42: a banner that was hidden slides down from above the screen in
 * 180 ms: only its band is redrawn (about 6 frames on the Tab5). Without
 * light animations, it appears at once. */
static void slide_in(notify_t *n)
{
    lv_anim_delete(n->banner, slide_y);
    lv_obj_set_style_translate_y(n->banner, 0, 0);
    if (!meshcore_motion_light())
        return;
    /* From just above the screen: its place when laid out, else a quarter of
     * the screen (no layout forced here). */
    int32_t from = -(lv_obj_get_y(n->banner) + lv_obj_get_height(n->banner) + 4);
    if (lv_obj_get_height(n->banner) <= 0) {
        lv_display_t *d = lv_obj_get_display(n->banner);
        from = -(d != NULL ? lv_display_get_vertical_resolution(d) / 4 : 180);
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, n->banner);
    lv_anim_set_exec_cb(&a, slide_y);
    lv_anim_set_values(&a, from, 0);
    lv_anim_set_duration(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    slide_y(n->banner, from);
    if (lv_anim_start(&a) == NULL)
        slide_y(n->banner, 0);
}

static void show(notify_t *n)
{
    bool was_hidden = lv_obj_is_hidden(n->banner);
    lv_obj_set_hidden(n->banner, false);
    lv_obj_move_foreground(n->banner);
    if (was_hidden)
        slide_in(n);
    uint32_t period = n->radio ? MESHCORE_NOTIFY_WARN_MS : MESHCORE_NOTIFY_SHOW_MS;
    if (n->hide_timer != NULL) {
        lv_timer_set_period(n->hide_timer, period);
        lv_timer_reset(n->hide_timer);
    } else {
        n->hide_timer = lv_timer_create(hide_due, period, n);
        if (n->hide_timer != NULL)
            lv_timer_set_repeat_count(n->hide_timer, 1);
    }
}

static const char *kind_text(meshcore_node_type_t t)
{
    switch (t) {
    case MESHCORE_NODE_CHAT: return _("Companion");
    case MESHCORE_NODE_REPEATER: return _("Repeater");
    case MESHCORE_NODE_ROOM: return _("Room");
    case MESHCORE_NODE_SENSOR: return _("Sensor");
    default: return _("Node");
    }
}

/* A node heard for the first time (0.8.0). Messages win: a message banner
 * on screen is not replaced. */
static void new_contact(notify_t *n)
{
    uint32_t count = meshcore_model_new_contact_count(n->model);
    if (count < n->contacts_seen) /* data cleared: start again from here */
        n->contacts_seen = count;
    if (count == n->contacts_seen)
        return;
    n->contacts_seen = count;
    const meshcore_prefs_t *p = meshcore_device_prefs();
    const uint8_t *key = meshcore_model_last_new_contact(n->model);
    const meshcore_node_t *node = key ? meshcore_model_find_node(n->model, key) : NULL;
    /* Announced once per node, restarts included (0.8.2): a node the radio
     * does not keep (not added) comes back as "new" after each start. */
    if (node == NULL || meshcore_seen_check_and_add(node->key))
        return;
    if (!p->new_contact_alert || meshcore_device_dnd() || ((!lv_obj_is_hidden(n->banner) && !n->contact && !n->update) || n->radio))
        return;
    char title[96], text[96];
    const char *shown = meshcore_model_node_name(n->model, node);
    snprintf(title, sizeof(title), _("New contact • %s"), shown[0] ? shown : _("unnamed"));
    snprintf(text, sizeof(text), _("%s heard for the first time%s"), kind_text(node->type),
             node->pending ? _(" (not in the radio contacts yet)") : "");
    lv_label_set_text(n->title, title);
    lv_label_set_text(n->text, text);
    n->contact = true;
    n->update = false;
    n->radio = false;
    n->system = false;
    n->count = 0;
    memcpy(n->node, node->key, sizeof(n->node));
    show(n);
    meshcore_device_play(MESHCORE_SOUND_CONTACT, false); /* 0.9.0: heard with its banner */
}

void meshcore_notify_update(lv_obj_t *notify)
{
    notify_t *n = state(notify);
    if (n == NULL || n->model == NULL)
        return;
    new_contact(n);
    const meshcore_model_t *model = n->model;
    uint32_t newest = newest_received(model);
    if (newest < n->last_id) /* data cleared or reloaded: start again from here */
        n->last_id = newest;
    if (newest == n->last_id)
        return;
    /* What came in since the last look: how many, where, the newest one. */
    unsigned int fresh = 0;
    bool one_place = true;
    size_t where = 0, first_place = 0;
    const meshcore_message_t *latest = NULL;
    size_t conversations = meshcore_model_conversation_count(model);
    for (size_t c = 0; c < conversations; ++c) {
        const meshcore_conversation_t *conv = meshcore_model_conversation(model, c);
        for (size_t i = 0; conv != NULL && i < conv->count; ++i) {
            const meshcore_message_t *m = meshcore_model_message(model, c, i);
            if (m == NULL || m->status != MESHCORE_MESSAGE_RECEIVED || m->id <= n->last_id)
                continue;
            if (m->restored)
                continue; /* 0.9.19: put back from the history, not new */
            if (fresh == 0)
                first_place = c;
            else if (c != first_place)
                one_place = false;
            if (latest == NULL || m->id > latest->id) {
                latest = m;
                where = c;
            }
            ++fresh;
        }
    }
    n->last_id = newest;
    if (latest == NULL)
        return;
    if (n->ops.reading != NULL && n->ops.reading(n->ops.user, where))
        return; /* the user is reading it */
    if (meshcore_device_dnd())
        return; /* Ne pas déranger: the messages wait in Messages, unread */
    if (n->radio && !lv_obj_is_hidden(n->banner))
        return; /* 0.9.28: the two-radios warning stays; the messages wait, unread */
    /* Messages still on a banner shown for the same place add up. */
    bool same = !lv_obj_is_hidden(n->banner) && !n->contact && !n->update;
    unsigned int total = fresh + (same ? n->count : 0);
    bool together = one_place && !(same && (n->mixed || n->conversation != where));
    const meshcore_conversation_t *conv = meshcore_model_conversation(model, where);
    char title[96], text[MESHCORE_MODEL_NAME_SIZE + MESHCORE_MODEL_TEXT_SIZE + 4];
    const char *place = meshcore_model_conversation_name(model, conv); /* 0.9.44: the user's name first */
    if (total == 1)
        snprintf(title, sizeof(title), _("New message • %s"), place);
    else if (together)
        snprintf(title, sizeof(title), _("%u new messages • %s"), total, place);
    else
        snprintf(title, sizeof(title), _("%u new messages • last: %s"), total, place);
    if (conv->type != MESHCORE_CONVERSATION_DIRECT && latest->sender[0] != '\0')
        snprintf(text, sizeof(text), _("%s: %s"), meshcore_model_sender_name(model, latest->sender), latest->text);
    else
        snprintf(text, sizeof(text), "%s", latest->text);
    for (char *p = text; *p != '\0'; ++p) /* one line: no line breaks */
        if (*p == '\n' || *p == '\r' || *p == '\t')
            *p = ' ';
    lv_label_set_text(n->title, title);
    lv_label_set_text(n->text, text);
    n->conversation = where;
    n->count = total;
    n->mixed = !together;
    n->contact = false;
    n->update = false;
    n->radio = false;
    n->system = false;
    show(n);
    meshcore_device_play(MESHCORE_SOUND_MESSAGE, false); /* 0.9.0: one chime per banner update */
}

bool meshcore_notify_show_update(lv_obj_t *notify, const char *version, bool beta)
{
    notify_t *n = state(notify);
    if (n == NULL || version == NULL || meshcore_device_dnd() ||
        ((!lv_obj_is_hidden(n->banner) && !n->contact && !n->update) || n->radio))
        return false; /* Ne pas déranger, or a message banner on screen */
    char title[96];
    snprintf(title, sizeof(title), _("New version available • CORE5 %s%s"), version, beta ? _(" (beta)") : "");
    lv_label_set_text(n->title, title);
    lv_label_set_text(n->text, _("Touch to open Update and about: INSTALL brings it over Wi-Fi."));
    n->contact = false;
    n->update = true;
    n->radio = false;
    n->system = false;
    n->count = 0;
    show(n);
    meshcore_device_play(MESHCORE_SOUND_UPDATE, false);
    return true;
}

void meshcore_notify_show_radio(lv_obj_t *notify, const char *usb, bool bluetooth)
{
    notify_t *n = state(notify);
    if (n == NULL)
        return;
    lv_label_set_text(n->title, _("Two radios plugged in"));
    char text[320];
    if (bluetooth) /* 0.9.36 */
        snprintf(text, sizeof(text),
                 _("The %s, by Bluetooth, is used; the radio on the Grove port stays on but is no longer followed. "
                   "Unplug it."),
                 usb != NULL && usb[0] != '\0' ? usb : _("Bluetooth radio"));
    else
        snprintf(text, sizeof(text),
                 _("The %s on the USB-A port is used; the radio on the Grove port stays on but is no longer followed. "
                   "Unplug it."),
                 usb != NULL && usb[0] != '\0' ? usb : _("USB radio"));
    lv_label_set_text(n->text, text);
    n->contact = false;
    n->update = false;
    n->radio = true;
    n->system = false;
    n->count = 0;
    show(n);
    meshcore_device_play(MESHCORE_SOUND_CONTACT, false); /* silent in Ne pas déranger */
}

void meshcore_notify_show_ble(lv_obj_t *notify, bool back, const char *name)
{
    notify_t *n = state(notify);
    if (n == NULL)
        return;
    const char *who = name != NULL && name[0] != '\0' ? name : _("The Bluetooth companion");
    char text[200];
    if (back) {
        lv_label_set_text(n->title, _("Bluetooth companion back"));
        snprintf(text, sizeof(text), _("%s answers again: messages go through it."), who);
    } else {
        lv_label_set_text(n->title, _("Bluetooth companion lost"));
        snprintf(text, sizeof(text),
                 _("%s does not answer any more (off, out of reach or connected to a phone). CORE5 tries again by "
                   "itself."),
                 who);
    }
    lv_label_set_text(n->text, text);
    n->contact = false;
    n->update = false;
    n->radio = true;
    n->system = false;
    n->count = 0;
    show(n);
    meshcore_device_play(MESHCORE_SOUND_CONTACT, false); /* silent in Ne pas déranger */
}

void meshcore_notify_show_hardware(lv_obj_t *notify, int problem, const char *ids)
{
    notify_t *n = state(notify);
    char text[320];
    meshcore_radio_link_problem_text((meshcore_usb_problem_t)problem, ids, text, sizeof(text));
    if (n == NULL || text[0] == '\0')
        return;
    lv_label_set_text(n->title, _("Hardware not compatible with CORE5"));
    lv_label_set_text(n->text, text);
    n->contact = false;
    n->update = false;
    n->radio = true;
    n->system = false;
    n->count = 0;
    show(n);
    meshcore_device_play(MESHCORE_SOUND_CONTACT, false); /* silent in Ne pas déranger */
}

static void show_system(lv_obj_t *notify, const char *title, const char *text, bool sound)
{
    notify_t *n = state(notify);
    if (n == NULL || title == NULL || text == NULL)
        return;
    lv_label_set_text(n->title, title);
    lv_label_set_text(n->text, text);
    n->contact = false;
    n->update = false;
    n->radio = true; /* the warnings' priority and time on screen */
    n->system = true;
    n->count = 0;
    show(n);
    if (sound)
        meshcore_device_play(MESHCORE_SOUND_CONTACT, false);
}

void meshcore_notify_show_system(lv_obj_t *notify, const char *title, const char *text)
{
    show_system(notify, title, text, true);
}

void meshcore_notify_show_system_silent(lv_obj_t *notify, const char *title, const char *text)
{
    show_system(notify, title, text, false);
}

bool meshcore_notify_snapshot(lv_obj_t *notify, meshcore_notify_snapshot_t *out)
{
    notify_t *n = state(notify);
    if (n == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->visible = !lv_obj_is_hidden(n->banner);
    out->contact = n->contact;
    out->update = n->update;
    out->radio = n->radio;
    out->conversation = n->conversation;
    out->count = n->count;
    snprintf(out->title, sizeof(out->title), "%s", lv_label_get_text(n->title));
    snprintf(out->text, sizeof(out->text), "%s", lv_label_get_text(n->text));
    return true;
}
