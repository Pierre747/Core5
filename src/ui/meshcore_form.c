#include "meshcore_form.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

static const lv_font_t *note_font(bool compact) { return compact ? meshcore_typography_micro() : meshcore_typography_mono(); }

lv_obj_t *meshcore_form_section(lv_obj_t *column, const char *title, bool compact)
{
    lv_obj_t *p = meshcore_ui_panel(column);
    if (p == NULL)
        return NULL;
    lv_obj_set_size(p, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(p, compact ? 4 : 10, 0);
    lv_obj_set_style_pad_row(p, compact ? 2 : 5, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(0x352344), 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    if (title != NULL && meshcore_ui_label(p, title, meshcore_typography_brand(), 0xC4A1FF) == NULL) {
        lv_obj_delete(p);
        return NULL;
    }
    return p;
}

lv_obj_t *meshcore_form_row(lv_obj_t *parent, bool compact)
{
    lv_obj_t *r = lv_obj_create(parent);
    if (r == NULL)
        return NULL;
    meshcore_ui_surface(r);
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, compact ? 4 : 10, 0);
    lv_obj_set_style_pad_row(r, compact ? 3 : 6, 0);
    return r;
}

lv_obj_t *meshcore_form_text(lv_obj_t *parent, const char *text, bool small, uint32_t colour, bool wrap, bool compact)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, text != NULL ? text : "");
    lv_obj_set_style_text_font(l, small ? note_font(compact) : (compact ? meshcore_typography_mono() : meshcore_typography_controls()), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    if (wrap) {
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(l, lv_pct(100));
    }
    return l;
}

lv_obj_t *meshcore_form_button(lv_obj_t *parent, const char *label, bool primary, bool compact, lv_event_cb_t cb,
                               void *user_data)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_t *l = b != NULL ? lv_label_create(b) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user_data) == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_clickable(b, true);
    lv_label_set_text(l, label);
    bool symbol = (unsigned char)label[0] >= 0xEF; /* LVGL symbols: only in the controls font */
    lv_obj_set_style_text_font(l, compact && !symbol ? meshcore_typography_micro() : meshcore_typography_controls(), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_obj_set_size(b, LV_SIZE_CONTENT, compact ? 28 : 40);
    lv_obj_set_style_pad_hor(b, compact ? 8 : 16, 0);
    lv_obj_set_style_radius(b, 9, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x7B5BB0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, lv_color_hex(0xE2CCFF), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x4A2C80), LV_STATE_CHECKED);
    lv_obj_set_style_opa(b, 100, LV_STATE_DISABLED);
    lv_obj_center(l);
    return b;
}

lv_obj_t *meshcore_form_switch(lv_obj_t *parent, const char *label, bool compact, lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *r = meshcore_form_row(parent, compact);
    lv_obj_t *sw = r != NULL ? lv_switch_create(r) : NULL;
    lv_obj_t *l = sw != NULL ? meshcore_form_text(r, label, true, 0xE6DCF7, false, compact) : NULL;
    if (l == NULL || lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, user_data) == NULL)
        return NULL;
    lv_obj_set_size(sw, compact ? 34 : 50, compact ? 18 : 26);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x2A1F3D), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x9A5DFF), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0xF0E8FF), LV_PART_KNOB);
    lv_obj_set_style_opa(sw, 100, LV_STATE_DISABLED);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(l, 0);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    return sw;
}

void meshcore_form_choose(lv_obj_t *const *chips, unsigned int count, unsigned int chosen)
{
    for (unsigned int i = 0; i < count; ++i)
        if (chips[i] != NULL)
            lv_obj_set_state(chips[i], LV_STATE_CHECKED, i == chosen);
}

void meshcore_form_set(lv_obj_t *label, const char *text)
{
    if (label != NULL && text != NULL && strcmp(lv_label_get_text(label), text) != 0)
        lv_label_set_text(label, text);
}

bool meshcore_form_stepper(lv_obj_t *parent, const char *label, bool compact, lv_event_cb_t cb, void *user_data,
                           lv_obj_t **less, lv_obj_t **value, lv_obj_t **more)
{
    lv_obj_t *r = meshcore_form_row(parent, compact), *l = NULL;
    *less = *value = *more = NULL;
    if (r == NULL || (label != NULL && (l = meshcore_form_text(r, label, true, 0xE6DCF7, false, compact)) == NULL))
        return false;
    if (l != NULL && compact)
        lv_obj_set_width(l, lv_pct(100)); /* the buttons go to the next line, together */
    *less = meshcore_form_button(r, LV_SYMBOL_MINUS, false, compact, cb, user_data);
    *value = *less ? meshcore_form_text(r, "", false, 0xF0E8FF, compact, compact) : NULL;
    *more = *value ? meshcore_form_button(r, LV_SYMBOL_PLUS, false, compact, cb, user_data) : NULL;
    if (*more != NULL && compact) {
        lv_obj_set_width(*value, 1);
        lv_obj_set_flex_grow(*value, 1);
        lv_obj_set_style_text_align(*value, LV_TEXT_ALIGN_CENTER, 0);
    }
    return *more != NULL;
}

uint32_t meshcore_form_arm(void) { return lv_tick_get() | 1U; }

bool meshcore_form_armed(uint32_t armed_at, uint32_t window_ms)
{
    /* armed_at may be 1 ms ahead of the tick (| 1): count from one before it,
     * in unsigned arithmetic so the tick wrapping does not matter. */
    return armed_at != 0 && (uint32_t)(lv_tick_get() - armed_at + 1U) <= window_ms;
}

void meshcore_form_set_button(lv_obj_t *button, const char *text)
{
    meshcore_form_set(button != NULL ? lv_obj_get_child(button, 0) : NULL, text);
}

lv_obj_t *meshcore_form_slider(lv_obj_t *parent, int32_t min, int32_t max, bool compact, lv_event_cb_t cb,
                               void *user_data)
{
    lv_obj_t *s = lv_slider_create(parent);
    if (s == NULL || lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, user_data) == NULL)
        return NULL;
    lv_slider_set_range(s, min, max);
    /* 1.1.5 (Pierre: the knob was hard to catch with a finger): a longer,
     * thicker track, a 44 px knob (30 compact) and a wide touch margin; the
     * vertical margin keeps the knob clear of the rows around it. */
    lv_obj_set_size(s, compact ? lv_pct(50) : 420, compact ? 10 : 14);
    lv_obj_set_style_margin_hor(s, compact ? 10 : 18, 0);
    lv_obj_set_style_margin_ver(s, compact ? 10 : 16, 0);
    lv_obj_set_style_bg_color(s, lv_color_hex(0x2A1F3D), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s, lv_color_hex(0x9A5DFF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, lv_color_hex(0xF0E8FF), LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, compact ? 10 : 15, LV_PART_KNOB);
    lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_border_width(s, 2, LV_PART_KNOB);
    lv_obj_set_style_border_color(s, lv_color_hex(0x9A5DFF), LV_PART_KNOB);
    lv_obj_set_ext_click_area(s, compact ? 16 : 28);
    return s;
}
