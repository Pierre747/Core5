#include "meshcore_pinpad.h"
#include "app/meshcore_i18n.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define KEYS 12U

typedef struct {
    lv_obj_t *title, *dots, *dot[MESHCORE_PIN_MAX], *message, *keys[KEYS];
    char digits[MESHCORE_PIN_MAX + 1];
    unsigned int length;
    unsigned int need; /* 0.9.38: digits OK asks for (4, or 6 for a Bluetooth PIN) */
    meshcore_pinpad_cb_t cb;
    void *user_data;
} pinpad_t;

static const char key_chars[KEYS] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '<', '0', '>'};

static pinpad_t *state(lv_obj_t *pad) { return pad != NULL ? lv_obj_get_user_data(pad) : NULL; }

static void wipe(pinpad_t *p)
{
    volatile char *d = p->digits; /* not left in memory */
    for (size_t i = 0; i < sizeof(p->digits); ++i)
        d[i] = '\0';
    p->length = 0;
}

/* One round per digit: filled when typed, a ring for each digit still
 * needed (four, or six for a Bluetooth PIN), the others only once typed. */
static void show_dots(pinpad_t *p)
{
    for (unsigned int i = 0; i < MESHCORE_PIN_MAX; ++i) {
        lv_obj_t *d = p->dot[i];
        bool typed = i < p->length;
        lv_obj_set_hidden(d, !typed && i >= p->need);
        lv_obj_set_style_bg_opa(d, typed ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }
}

static void key_clicked(lv_event_t *e)
{
    lv_obj_t *key = lv_event_get_current_target(e);
    lv_obj_t *pad = lv_event_get_user_data(e);
    pinpad_t *p = state(pad);
    if (p == NULL)
        return;
    char c = (char)(uintptr_t)lv_obj_get_user_data(key);
    if (c >= '0' && c <= '9') {
        if (p->length < MESHCORE_PIN_MAX)
            p->digits[p->length++] = c;
    } else if (c == '<') {
        if (p->length > 0)
            p->digits[--p->length] = '\0';
    } else if (c == '>') {
        if (p->length < p->need) {
            meshcore_pinpad_set_message(pad, p->need == MESHCORE_PIN_MAX ? _("6 digits") : _("4 to 6 digits"), true);
            return;
        }
        char pin[MESHCORE_PIN_MAX + 1];
        memcpy(pin, p->digits, sizeof(pin));
        pin[p->length] = '\0';
        wipe(p);
        show_dots(p);
        meshcore_pinpad_cb_t cb = p->cb;
        void *ud = p->user_data;
        if (cb != NULL)
            cb(pad, pin, ud); /* may delete the pad */
        volatile char *v = pin;
        for (size_t i = 0; i < sizeof(pin); ++i)
            v[i] = '\0';
        return;
    }
    show_dots(p);
}

static void pad_deleted(lv_event_t *e)
{
    lv_obj_t *pad = lv_event_get_current_target(e);
    pinpad_t *p = state(pad);
    if (p != NULL) {
        wipe(p);
        lv_obj_set_user_data(pad, NULL);
        lv_free(p);
    }
}

static lv_obj_t *text_label(lv_obj_t *parent, const lv_font_t *font, uint32_t colour)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(l, lv_pct(100));
    return l;
}

lv_obj_t *meshcore_pinpad_create(lv_obj_t *parent, bool compact, meshcore_pinpad_cb_t cb, void *user_data)
{
    lv_obj_t *pad = parent != NULL ? lv_obj_create(parent) : NULL;
    pinpad_t *p = pad != NULL ? lv_zalloc(sizeof(*p)) : NULL;
    if (p == NULL) {
        if (pad != NULL)
            lv_obj_delete(pad);
        return NULL;
    }
    lv_obj_set_user_data(pad, p);
    if (lv_obj_add_event_cb(pad, pad_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(pad, NULL);
        lv_free(p);
        lv_obj_delete(pad);
        return NULL;
    }
    p->cb = cb;
    p->user_data = user_data;
    p->need = MESHCORE_PIN_MIN;
    meshcore_ui_surface(pad);
    lv_obj_set_clickable(pad, false);
    int32_t key = compact ? 52 : 76, gap = compact ? 8 : 14;
    lv_obj_set_size(pad, key * 3 + gap * 2 + 8, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pad, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(pad, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(pad, gap, 0);
    lv_obj_set_style_pad_row(pad, gap, 0);
    p->title = text_label(pad, compact ? meshcore_typography_mono() : meshcore_typography_controls(), 0xC4A1FF);
    p->dots = p->title ? lv_obj_create(pad) : NULL;
    p->message = p->dots ? text_label(pad, compact ? meshcore_typography_micro() : meshcore_typography_mono(), 0x8A7FA3)
                         : NULL;
    if (p->message == NULL) {
        lv_obj_delete(pad);
        return NULL;
    }
    lv_obj_set_style_text_letter_space(p->title, 2, 0);
    meshcore_ui_surface(p->dots);
    lv_obj_set_clickable(p->dots, false);
    lv_obj_set_size(p->dots, lv_pct(100), compact ? 22 : 30);
    lv_obj_set_flex_flow(p->dots, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p->dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p->dots, compact ? 10 : 16, 0);
    for (unsigned int i = 0; i < MESHCORE_PIN_MAX; ++i) {
        lv_obj_t *d = lv_obj_create(p->dots);
        if (d == NULL) {
            lv_obj_delete(pad);
            return NULL;
        }
        p->dot[i] = d;
        meshcore_ui_surface(d);
        lv_obj_set_clickable(d, false);
        lv_obj_set_size(d, compact ? 12 : 16, compact ? 12 : 16);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(d, 2, 0);
        lv_obj_set_style_border_color(d, lv_color_hex(0xC99AFF), 0);
        lv_obj_set_style_bg_color(d, lv_color_hex(0xF0E8FF), 0);
    }
    lv_label_set_long_mode(p->message, LV_LABEL_LONG_MODE_WRAP);
    for (unsigned int i = 0; i < KEYS; ++i) {
        lv_obj_t *b = lv_obj_create(pad);
        lv_obj_t *l = b != NULL ? lv_label_create(b) : NULL;
        if (l == NULL || lv_obj_add_event_cb(b, key_clicked, LV_EVENT_CLICKED, pad) == NULL) {
            lv_obj_delete(pad);
            return NULL;
        }
        p->keys[i] = b;
        meshcore_ui_surface(b);
        lv_obj_set_clickable(b, true);
        lv_obj_set_user_data(b, (void *)(uintptr_t)(unsigned char)key_chars[i]);
        lv_obj_set_size(b, key, compact ? 42 : 60);
        lv_obj_set_style_radius(b, 12, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(key_chars[i] == '>' ? 0xC99AFF : 0x7B5BB0), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(key_chars[i] == '>' ? 0x3B2368 : 0x1B1230), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x5A3A96), LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x120C20), LV_STATE_DISABLED);
        lv_obj_set_style_border_color(b, lv_color_hex(0x3A2D52), LV_STATE_DISABLED);
        char text[16];
        if (key_chars[i] == '<')
            strcpy(text, LV_SYMBOL_BACKSPACE);
        else if (key_chars[i] == '>')
            strcpy(text, "OK");
        else {
            text[0] = key_chars[i];
            text[1] = '\0';
        }
        lv_label_set_text(l, text);
        lv_obj_set_style_text_font(l, meshcore_typography_controls(), 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0xF0E8FF), 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0x5A4E70), LV_STATE_DISABLED);
        lv_obj_center(l);
    }
    show_dots(p);
    return pad;
}

void meshcore_pinpad_set_title(lv_obj_t *pad, const char *title)
{
    pinpad_t *p = state(pad);
    if (p != NULL && strcmp(lv_label_get_text(p->title), title != NULL ? title : "") != 0)
        lv_label_set_text(p->title, title != NULL ? title : "");
}

void meshcore_pinpad_set_message(lv_obj_t *pad, const char *message, bool error)
{
    pinpad_t *p = state(pad);
    if (p == NULL)
        return;
    if (strcmp(lv_label_get_text(p->message), message != NULL ? message : "") != 0)
        lv_label_set_text(p->message, message != NULL ? message : "");
    lv_obj_set_style_text_color(p->message, lv_color_hex(error ? 0xFF6B7A : 0x8A7FA3), 0);
}

void meshcore_pinpad_set_digits(lv_obj_t *pad, unsigned int need)
{
    pinpad_t *p = state(pad);
    if (p == NULL)
        return;
    p->need = need < MESHCORE_PIN_MIN ? MESHCORE_PIN_MIN : need > MESHCORE_PIN_MAX ? MESHCORE_PIN_MAX : need;
    show_dots(p);
}

void meshcore_pinpad_clear(lv_obj_t *pad)
{
    pinpad_t *p = state(pad);
    if (p != NULL) {
        wipe(p);
        show_dots(p);
    }
}

void meshcore_pinpad_set_enabled(lv_obj_t *pad, bool enabled)
{
    pinpad_t *p = state(pad);
    if (p == NULL)
        return;
    for (unsigned int i = 0; i < KEYS; ++i)
        lv_obj_set_state(p->keys[i], LV_STATE_DISABLED, !enabled);
}

lv_obj_t *meshcore_pinpad_key(lv_obj_t *pad, char key)
{
    pinpad_t *p = state(pad);
    for (unsigned int i = 0; p != NULL && i < KEYS; ++i)
        if (key_chars[i] == key)
            return p->keys[i];
    return NULL;
}

unsigned int meshcore_pinpad_rings(lv_obj_t *pad)
{
    pinpad_t *p = state(pad);
    unsigned int n = 0;
    for (unsigned int i = 0; p != NULL && i < MESHCORE_PIN_MAX; ++i)
        n += !lv_obj_is_hidden(p->dot[i]);
    return n;
}

unsigned int meshcore_pinpad_length(lv_obj_t *pad)
{
    pinpad_t *p = state(pad);
    return p != NULL ? p->length : 0;
}

const char *meshcore_pinpad_title(lv_obj_t *pad)
{
    pinpad_t *p = state(pad);
    return p != NULL ? lv_label_get_text(p->title) : "";
}

const char *meshcore_pinpad_message(lv_obj_t *pad)
{
    pinpad_t *p = state(pad);
    return p != NULL ? lv_label_get_text(p->message) : "";
}
