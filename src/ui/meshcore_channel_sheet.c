#include "meshcore_channel_sheet.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_channel.h"
#include "app/meshcore_random.h"
#include "meshcore_field.h"
#include "meshcore_keyboard.h"
#include "meshcore_scanner.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define CHOICES 5 /* Public, #hashtag, join, create, then scan (shown first) */
#define SCAN 4
#define ERROR_COLOR 0xFF9AA6
#define PROGRESS_COLOR 0xC9A8FF

typedef struct {
    lv_obj_t *workspace, *scrim, *panel, *title, *choices, *choice[CHOICES], *choice_hint[CHOICES];
    lv_obj_t *form, *name_label, *name, *key_label, *key, *note, *status, *back, *submit, *submit_label, *keyboard;
    meshcore_model_t *model; /* borrowed */
    meshcore_channel_sheet_done_t done;
    void *user_data;
    meshcore_channel_sheet_scan_t scan;
    void *scan_data;
    lv_timer_t *finish;      /* reports success outside the model listener */
    meshcore_channel_sheet_step_t step;
    uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE];
    size_t added;
    bool compact, waiting, created, failed;
} sheet_t;

static sheet_t *state(lv_obj_t *sheet) { return sheet ? lv_obj_get_user_data(sheet) : NULL; }

/* ---- Helpers ------------------------------------------------------------------ */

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

static lv_obj_t *button(lv_obj_t *parent, const char *label, bool primary, bool compact, lv_obj_t **word)
{
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, meshcore_typography_controls(), primary ? 0xFFFFFF : 0xE0CDFC) : NULL;
    if (l == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, compact ? 36 : 46);
    lv_obj_set_style_pad_hor(b, compact ? 12 : 22, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0x9A6BE8 : 0x4A3A66), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x5B31A8 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x7A48D0 : 0x3B2368), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_obj_set_style_text_letter_space(l, compact ? 0 : 2, 0);
    lv_obj_center(l);
    if (word != NULL)
        *word = l;
    return b;
}

static void trimmed(const char *in, char out[MESHCORE_MODEL_NAME_SIZE])
{
    while (*in == ' ')
        ++in;
    size_t n = strlen(in);
    while (n > 0 && in[n - 1] == ' ')
        --n;
    if (n >= MESHCORE_MODEL_NAME_SIZE)
        n = MESHCORE_MODEL_NAME_SIZE - 1U;
    memcpy(out, in, n);
    out[n] = '\0';
}

static void set_status(sheet_t *s, const char *message, bool error)
{
    lv_label_set_text(s->status, message ? message : "");
    lv_obj_set_style_text_color(s->status, lv_color_hex(error ? ERROR_COLOR : PROGRESS_COLOR), 0);
    lv_obj_set_hidden(s->status, message == NULL || message[0] == '\0');
    s->failed = error && message != NULL && message[0] != '\0';
}

static bool public_missing(const sheet_t *s)
{
    uint8_t pub[MESHCORE_CHANNEL_SECRET_SIZE];
    meshcore_channel_public_secret(pub);
    return s->model != NULL && !meshcore_model_find_channel(s->model, pub, NULL);
}

/* ---- Keyboard ------------------------------------------------------------------- */

static void place_panel(sheet_t *s)
{
    bool typing = !lv_obj_is_hidden(s->keyboard);
    if (typing) {
        /* Over the body, like the conversation keyboard: clear of the
         * navigation's bottom line. */
        lv_obj_t *body = meshcore_workspace_body(s->workspace);
        lv_obj_update_layout(s->scrim);
        lv_area_t b, w;
        lv_obj_get_coords(body, &b);
        lv_obj_get_coords(s->scrim, &w);
        if (!meshcore_keyboard_docked(s->keyboard)) { /* docked: across the screen's bottom already */
            lv_obj_set_width(s->keyboard, lv_area_get_width(&b));
            lv_obj_set_align(s->keyboard, LV_ALIGN_TOP_LEFT); /* lv_keyboard starts bottom-aligned */
            lv_obj_set_pos(s->keyboard, b.x1 - w.x1, b.y2 - w.y1 + 1 - lv_obj_get_height(s->keyboard));
        }
    }
    lv_obj_align(s->panel, typing ? LV_ALIGN_TOP_MID : LV_ALIGN_CENTER, 0, typing ? (s->compact ? 4 : 10) : 0);
}

static void show_keyboard(sheet_t *s, lv_obj_t *field)
{
    if (field == NULL) {
        meshcore_keyboard_show(s->keyboard, false);
        lv_keyboard_set_textarea(s->keyboard, NULL);
        meshcore_keyboard_set_target(s->keyboard, NULL);
        lv_obj_remove_state(s->name, LV_STATE_FOCUSED);
        lv_obj_remove_state(s->key, LV_STATE_FOCUSED);
    } else {
        lv_obj_remove_state(field == s->name ? s->key : s->name, LV_STATE_FOCUSED);
        meshcore_keyboard_show(s->keyboard, true);
        lv_keyboard_set_textarea(s->keyboard, field); /* cursor and focus */
        meshcore_keyboard_set_target(s->keyboard, field);
        meshcore_keyboard_set_layout(s->keyboard, field == s->key ? MESHCORE_KEYBOARD_HEX : MESHCORE_KEYBOARD_TEXT);
        lv_obj_move_foreground(s->keyboard);
    }
    place_panel(s);
}

/* ---- Steps ---------------------------------------------------------------------- */

static void refresh_buttons(sheet_t *s)
{
    lv_obj_set_state(s->submit, LV_STATE_DISABLED, s->waiting);
    lv_obj_set_state(s->back, LV_STATE_DISABLED, s->waiting);
    bool offered = public_missing(s) && !s->waiting;
    lv_obj_set_state(s->choice[0], LV_STATE_DISABLED, !offered);
    lv_label_set_text(s->choice_hint[0], public_missing(s) ? _("The channel open to all") : _("Already in your list"));
    for (int i = 1; i < CHOICES; ++i)
        lv_obj_set_state(s->choice[i], LV_STATE_DISABLED, s->waiting);
}

static void show_step(sheet_t *s, meshcore_channel_sheet_step_t step)
{
    s->step = step;
    bool choose = step == MESHCORE_CHANNEL_SHEET_CHOOSE;
    lv_obj_set_hidden(s->choices, !choose);
    lv_obj_set_hidden(s->form, choose);
    set_status(s, NULL, false);
    show_keyboard(s, NULL);
    lv_textarea_set_text(s->name, "");
    lv_textarea_set_text(s->key, "");
    meshcore_field_mask(s->name);
    meshcore_field_mask(s->key);
    bool join = step == MESHCORE_CHANNEL_SHEET_JOIN_PRIVATE;
    lv_obj_set_hidden(s->key_label, !join);
    lv_obj_set_hidden(s->key, !join);
    switch (step) {
    case MESHCORE_CHANNEL_SHEET_CHOOSE:
        lv_label_set_text(s->title, _("ADD A CHANNEL"));
        break;
    case MESHCORE_CHANNEL_SHEET_HASHTAG:
        lv_label_set_text(s->title, _("#HASHTAG CHANNEL"));
        lv_label_set_text(s->name_label, _("CHANNEL NAME"));
        lv_textarea_set_placeholder_text(s->name, "#marmande");
        lv_label_set_text(s->note, _("The key comes from the name: anyone who knows this name can read the channel. Letters, digits "
                                     "and dashes, no spaces."));
        lv_label_set_text(s->submit_label, _("JOIN"));
        break;
    case MESHCORE_CHANNEL_SHEET_JOIN_PRIVATE:
        lv_label_set_text(s->title, _("JOIN A PRIVATE CHANNEL"));
        lv_label_set_text(s->name_label, _("CHANNEL NAME"));
        lv_textarea_set_placeholder_text(s->name, _("Rescue team"));
        lv_label_set_text(s->note, _("The key is given by the person who created the channel: 32 characters, digits and letters from "
                                     "a to f."));
        lv_label_set_text(s->submit_label, _("JOIN"));
        break;
    case MESHCORE_CHANNEL_SHEET_CREATE_PRIVATE:
        lv_label_set_text(s->title, _("CREATE A PRIVATE CHANNEL"));
        lv_label_set_text(s->name_label, _("CHANNEL NAME"));
        lv_textarea_set_placeholder_text(s->name, _("My group"));
        lv_label_set_text(s->note, _("A secret key is generated on this device. Then share it with the members by QR code."));
        lv_label_set_text(s->submit_label, _("CREATE"));
        break;
    }
    refresh_buttons(s);
    place_panel(s);
}

static void request(sheet_t *s, const char *name, const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE])
{
    const char *error = NULL;
    if (s->model == NULL)
        error = _("No radio module: cannot add a channel.");
    else if (meshcore_model_find_channel(s->model, secret, NULL))
        error = _("This channel is already in your list.");
    else if (meshcore_model_conversation_count(s->model) >= MESHCORE_MODEL_MAX_CONVERSATIONS)
        error = _("List full: 10 conversations at most.");
    else if (!meshcore_model_request_channel(s->model, name, secret))
        error = _("An addition is already running, try again in a moment.");
    if (error != NULL) {
        set_status(s, error, true);
        return;
    }
    memcpy(s->secret, secret, MESHCORE_CHANNEL_SECRET_SIZE);
    s->created = s->step == MESHCORE_CHANNEL_SHEET_CREATE_PRIVATE;
    s->waiting = true;
    show_keyboard(s, NULL);
    set_status(s, _("Adding to the radio module…"), false);
    refresh_buttons(s);
}

static void submit(sheet_t *s)
{
    if (s->waiting)
        return;
    char name[MESHCORE_MODEL_NAME_SIZE];
    uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE];
    trimmed(lv_textarea_get_text(s->name), name);
    switch (s->step) {
    case MESHCORE_CHANNEL_SHEET_HASHTAG: {
        char tag[MESHCORE_MODEL_NAME_SIZE];
        if (!meshcore_channel_hashtag_name(name, tag) || !meshcore_channel_hashtag_secret(tag, secret)) {
            set_status(s, _("Invalid name: letters, digits and dashes, no spaces (30 at most)."), true);
            return;
        }
        request(s, tag, secret);
        return;
    }
    case MESHCORE_CHANNEL_SHEET_JOIN_PRIVATE:
        if (!meshcore_channel_name_valid(name)) {
            set_status(s, _("Give the channel a name (31 bytes at most)."), true);
            return;
        }
        if (!meshcore_channel_parse_secret(lv_textarea_get_text(s->key), secret)) {
            set_status(s, _("Invalid key: it takes 32 characters, from 0 to 9 and from a to f."), true);
            return;
        }
        request(s, name, secret);
        return;
    case MESHCORE_CHANNEL_SHEET_CREATE_PRIVATE: {
        if (!meshcore_channel_name_valid(name)) {
            set_status(s, _("Give the channel a name (31 bytes at most)."), true);
            return;
        }
        bool drawn = meshcore_random_fill(secret, sizeof(secret));
        bool any = false;
        for (size_t i = 0; i < sizeof(secret); ++i)
            any = any || secret[i] != 0;
        if (!drawn || !any) {
            set_status(s, _("Cannot generate a key on this device."), true);
            return;
        }
        request(s, name, secret);
        return;
    }
    case MESHCORE_CHANNEL_SHEET_CHOOSE:
        return;
    }
}

/* ---- Events --------------------------------------------------------------------- */

static void choice_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_current_target(e);
    if (s->waiting)
        return;
    if (target == s->choice[0]) {
        uint8_t pub[MESHCORE_CHANNEL_SECRET_SIZE];
        meshcore_channel_public_secret(pub);
        request(s, "Public", pub);
    } else if (target == s->choice[1])
        show_step(s, MESHCORE_CHANNEL_SHEET_HASHTAG);
    else if (target == s->choice[2])
        show_step(s, MESHCORE_CHANNEL_SHEET_JOIN_PRIVATE);
    else if (target == s->choice[3])
        show_step(s, MESHCORE_CHANNEL_SHEET_CREATE_PRIVATE);
    else if (target == s->choice[SCAN] && s->scan != NULL) {
        meshcore_channel_sheet_close(s->scrim);
        s->scan(s->scan_data); /* the owner opens its camera viewfinder */
    }
}

static void draw_camera(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_current_target(e), &a);
    meshcore_scanner_draw_camera(lv_event_get_layer(e), a.x1 + (s->compact ? 22 : 30), (a.y1 + a.y2) / 2,
                                 s->compact ? 1 : 2, 0xD9C4FF, LV_OPA_COVER);
}

static void back_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (!s->waiting)
        show_step(s, MESHCORE_CHANNEL_SHEET_CHOOSE);
}

static void submit_clicked(lv_event_t *e) { submit(lv_event_get_user_data(e)); }
static void close_clicked(lv_event_t *e) { meshcore_channel_sheet_close(((sheet_t *)lv_event_get_user_data(e))->scrim); }

static void scrim_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) == s->scrim)
        meshcore_overlay_request_close(s->scrim);
}

static void field_event(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_obj_t *field = lv_event_get_current_target(e);
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (!s->waiting)
            show_keyboard(s, field);
    } else if (lv_event_get_code(e) == LV_EVENT_INSERT && field == s->name) {
        /* The radio keeps 31 bytes of name: refuse anything longer. */
        const char *added = lv_event_get_param(e);
        if (added != NULL && strlen(lv_textarea_get_text(field)) + strlen(added) > MESHCORE_CHANNEL_NAME_MAX)
            lv_textarea_set_insert_replace(field, "");
    } else if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && s->failed) {
        set_status(s, NULL, false); /* the user is fixing it */
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    sheet_t *s = user_data;
    lv_obj_t *field = meshcore_keyboard_target(keyboard);
    if (action == MESHCORE_KEYBOARD_HIDE)
        show_keyboard(s, NULL);
    else if (field == s->name && s->step == MESHCORE_CHANNEL_SHEET_JOIN_PRIVATE)
        show_keyboard(s, s->key); /* next field */
    else
        submit(s);
}

static void finish(lv_timer_t *t)
{
    sheet_t *s = lv_timer_get_user_data(t);
    lv_timer_pause(t);
    bool created = s->created;
    size_t added = s->added;
    meshcore_channel_sheet_close(s->scrim);
    if (s->done != NULL)
        s->done(added, created, s->user_data); /* may open the conversation */
}

static void sheet_deleted(lv_event_t *e)
{
    lv_obj_t *scrim = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != scrim)
        return;
    sheet_t *s = lv_obj_get_user_data(scrim);
    lv_obj_set_user_data(scrim, NULL);
    if (s != NULL) {
        if (s->finish != NULL)
            lv_timer_delete(s->finish);
        lv_free(s);
    }
}

/* ---- Construction ------------------------------------------------------------------ */

static lv_obj_t *field(sheet_t *s, lv_obj_t *parent)
{
    bool c = s->compact;
    lv_obj_t *t = lv_textarea_create(parent);
    if (t == NULL)
        return NULL;
    lv_textarea_set_one_line(t, true);
    lv_obj_set_size(t, lv_pct(100), c ? 34 : 46);
    lv_obj_set_scroll_on_focus(t, false);
    lv_obj_set_style_text_font(t, meshcore_typography_navigation(c ? 320 : 1280), 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0x7F7598), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(t, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(t, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(t, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(t, 1, 0);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_pad_hor(t, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(t, c ? 5 : 10, 0);
    meshcore_ui_text_cursor(t);
    if (!meshcore_field_setup(t, false) || lv_obj_add_event_cb(t, field_event, LV_EVENT_ALL, s) == NULL)
        return NULL;
    return t;
}

static lv_obj_t *caption(sheet_t *s, lv_obj_t *parent, const char *value)
{
    lv_obj_t *l = text(parent, value, s->compact ? meshcore_typography_micro() : meshcore_typography_mono(), 0x9D8CBD);
    if (l != NULL)
        lv_obj_set_style_text_letter_space(l, 2, 0);
    return l;
}

static bool build_choices(sheet_t *s)
{
    static const char *const titles[CHOICES] = {"Public", "#hashtag", N_("Join a private channel"),
                                                N_("Create a private channel"), N_("Scan a QR code")};
    static const char *const hints[CHOICES] = {N_("The channel open to all"), N_("By its name • readable by whoever knows it"),
                                               N_("With its name and its 32-character key"),
                                               N_("Key generated here, to share by QR code"),
                                               N_("With the Tab5 camera")};
    bool c = s->compact;
    s->choices = box(s->panel, false);
    if (s->choices == NULL)
        return false;
    lv_obj_set_size(s->choices, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->choices, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->choices, c ? 4 : 6, 0);
    for (int i = 0; i < CHOICES; ++i) {
        lv_obj_t *row = box(s->choices, true);
        lv_obj_t *t = row ? text(row, _(titles[i]), meshcore_typography_navigation(c ? 320 : 1280), 0xEFE6FF) : NULL;
        s->choice_hint[i] = row ? text(row, _(hints[i]), c ? meshcore_typography_micro() : meshcore_typography_mono(),
                                       0x9D96B3) : NULL;
        /* Symbols live in the controls font's fallback, not in mono. */
        lv_obj_t *arrow = row ? text(row, LV_SYMBOL_RIGHT, meshcore_typography_controls(), 0x9A6BE8) : NULL;
        if (t == NULL || s->choice_hint[i] == NULL || arrow == NULL ||
            lv_obj_add_event_cb(row, choice_clicked, LV_EVENT_CLICKED, s) == NULL)
            return false;
        s->choice[i] = row;
        lv_obj_set_size(row, lv_pct(100), c ? 48 : 62);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x2F2540), 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x170F24), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x2A1C44), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(row, lv_color_hex(0x9A6BE8), LV_STATE_PRESSED);
        lv_obj_set_style_opa(row, 120, LV_STATE_DISABLED);
        /* Scan: first, with a camera; hidden until the owner offers it. */
        int32_t x = i == SCAN ? (c ? 44 : 64) : (c ? 10 : 18);
        lv_obj_set_pos(t, x, c ? 4 : 8);
        lv_obj_set_pos(s->choice_hint[i], x, c ? 28 : 37);
        lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, c ? -10 : -18, 0);
        if (i == SCAN) {
            if (lv_obj_add_event_cb(row, draw_camera, LV_EVENT_DRAW_MAIN_END, s) == NULL)
                return false;
            lv_obj_move_to_index(row, 0);
            lv_obj_set_style_border_color(row, lv_color_hex(0x6F55A0), 0);
            lv_obj_set_hidden(row, true);
        }
    }
    return true;
}

static bool build_form(sheet_t *s)
{
    bool c = s->compact;
    s->form = box(s->panel, false);
    if (s->form == NULL)
        return false;
    lv_obj_set_size(s->form, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->form, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->form, c ? 4 : 7, 0);
    s->name_label = caption(s, s->form, _("CHANNEL NAME"));
    s->name = field(s, s->form);
    s->key_label = caption(s, s->form, _("KEY (32 HEX CHARACTERS)"));
    s->key = field(s, s->form);
    s->note = text(s->form, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x8A82A0);
    if (s->name_label == NULL || s->name == NULL || s->key_label == NULL || s->key == NULL || s->note == NULL)
        return false;
    lv_textarea_set_accepted_chars(s->key, "0123456789abcdefABCDEF");
    lv_textarea_set_max_length(s->key, 32);
    lv_textarea_set_placeholder_text(s->key, "8b3387e9c5cdea6a…");
    lv_obj_set_style_text_font(s->key, meshcore_typography_mono(), 0);
    /* A private channel key reads its channel: masked, eye, no copy. */
    lv_textarea_set_password_show_time(s->key, 0);
    meshcore_field_set_sensitive(s->key, true);
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->note, lv_pct(100));
    lv_obj_t *buttons = box(s->form, false);
    s->back = buttons ? button(buttons, _("BACK"), false, c, NULL) : NULL;
    s->submit = buttons ? button(buttons, _("JOIN"), true, c, &s->submit_label) : NULL;
    if (s->back == NULL || s->submit == NULL || lv_obj_add_event_cb(s->back, back_clicked, LV_EVENT_CLICKED, s) == NULL ||
        lv_obj_add_event_cb(s->submit, submit_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_size(buttons, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (c) { /* narrow: two equal buttons across the panel */
        lv_obj_set_flex_grow(s->back, 1);
        lv_obj_set_flex_grow(s->submit, 1);
        lv_obj_set_style_pad_hor(s->back, 4, 0);
        lv_obj_set_style_pad_hor(s->submit, 4, 0);
    }
    lv_obj_set_style_pad_column(buttons, c ? 6 : 10, 0);
    lv_obj_set_style_margin_top(buttons, c ? 2 : 6, 0);
    return true;
}

lv_obj_t *meshcore_channel_sheet_create(lv_obj_t *workspace, bool compact, meshcore_channel_sheet_done_t done,
                                        void *user_data)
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
    s->done = done;
    s->user_data = user_data;
    bool c = compact;
    lv_obj_set_floating(scrim, true);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 150, 0);
    s->finish = lv_timer_create(finish, 0, s);
    s->panel = box(scrim, true);
    if (s->finish == NULL || s->panel == NULL || lv_obj_add_event_cb(scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;
    lv_timer_pause(s->finish);
    lv_obj_set_size(s->panel, c ? lv_pct(96) : 600, LV_SIZE_CONTENT);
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

    lv_obj_t *head = box(s->panel, false);
    s->title = head ? text(head, _("ADD A CHANNEL"), meshcore_typography_controls(), 0xE2CCFF) : NULL;
    lv_obj_t *close = head ? button(head, LV_SYMBOL_CLOSE, false, c, NULL) : NULL;
    if (s->title == NULL || close == NULL || lv_obj_add_event_cb(close, close_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;
    lv_obj_set_size(head, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_text_letter_space(s->title, 2, 0);
    lv_obj_align(s->title, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_pad_hor(close, c ? 8 : 12, 0);
    lv_obj_align(close, LV_ALIGN_RIGHT_MID, 0, 0);
    if (!build_choices(s) || !build_form(s))
        goto fail;
    s->status = text(s->panel, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), PROGRESS_COLOR);
    s->keyboard = meshcore_keyboard_create(scrim, c, keyboard_action, s);
    if (s->status == NULL || s->keyboard == NULL)
        goto fail;
    lv_label_set_long_mode(s->status, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->status, lv_pct(100));
    lv_obj_set_floating(s->keyboard, true);
    show_step(s, MESHCORE_CHANNEL_SHEET_CHOOSE);
    lv_obj_set_hidden(scrim, true);
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the channel sheet");
    lv_obj_delete(scrim); /* frees s and its timer */
    return NULL;
}

void meshcore_channel_sheet_set_scan(lv_obj_t *sheet, meshcore_channel_sheet_scan_t scan, void *user_data)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    s->scan = scan;
    s->scan_data = user_data;
    lv_obj_set_hidden(s->choice[SCAN], scan == NULL);
}

void meshcore_channel_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    s->model = model;
    s->waiting = false;
    lv_timer_pause(s->finish);
    refresh_buttons(s);
}

static void close_overlay(void *user) { meshcore_channel_sheet_close(user); }
/* A name or a key typed and not submitted yet. */
static bool typed(void *user)
{
    sheet_t *s = state(user);
    return s != NULL && !s->waiting && s->step != MESHCORE_CHANNEL_SHEET_CHOOSE &&
           (lv_textarea_get_text(s->name)[0] != '\0' || lv_textarea_get_text(s->key)[0] != '\0');
}
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, typed};

void meshcore_channel_sheet_open(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    if (!s->waiting)
        show_step(s, MESHCORE_CHANNEL_SHEET_CHOOSE);
    lv_obj_set_hidden(sheet, false);
    lv_obj_move_foreground(sheet);
    meshcore_overlay_shown(sheet, &overlay_ops, sheet);
}

void meshcore_channel_sheet_close(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    show_keyboard(s, NULL);
    meshcore_field_mask(s->key); /* a key shown in clear is masked again */
    lv_obj_set_hidden(sheet, true);
    meshcore_overlay_hidden(sheet);
}

void meshcore_channel_sheet_update(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    if (s->waiting && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_channel_state(s->model);
        size_t index = 0;
        if (st == MESHCORE_ACTION_IDLE && meshcore_model_find_channel(s->model, s->secret, &index)) {
            s->waiting = false;
            s->added = index;
            set_status(s, NULL, false);
            lv_timer_resume(s->finish); /* not from here: we may be in a listener */
            lv_timer_reset(s->finish);
        } else if (st == MESHCORE_ACTION_FAILED || st == MESHCORE_ACTION_IDLE) {
            s->waiting = false;
            set_status(s, _("Failed: the radio module did not save the channel. Check the connection."), true);
        }
    }
    refresh_buttons(s);
}

bool meshcore_channel_sheet_snapshot(lv_obj_t *sheet, meshcore_channel_sheet_snapshot_t *out)
{
    sheet_t *s = state(sheet);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->shown = !lv_obj_is_hidden(sheet);
    out->step = s->step;
    out->waiting = s->waiting;
    out->keyboard = !lv_obj_is_hidden(s->keyboard);
    out->public_offered = !lv_obj_has_state(s->choice[0], LV_STATE_DISABLED);
    out->scan_choice = lv_obj_is_hidden(s->choice[SCAN]) ? NULL : s->choice[SCAN];
    if (s->failed)
        snprintf(out->error, sizeof(out->error), "%s", lv_label_get_text(s->status));
    return true;
}
