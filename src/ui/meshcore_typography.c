#include "meshcore_typography.h"
#include "meshcore_emoji.h"

/* Generated symbols stay private to this module. No PC font lookup or loading. */
LV_FONT_DECLARE(meshcore_display_32)
LV_FONT_DECLARE(meshcore_display_24)
LV_FONT_DECLARE(meshcore_text_24)
LV_FONT_DECLARE(meshcore_menu_22)
LV_FONT_DECLARE(meshcore_menu_14)

const lv_font_t * meshcore_typography_title(void)
{
    return &meshcore_display_32;
}

const lv_font_t * meshcore_typography_section(void)
{
    return &meshcore_display_24;
}

/* Fonts that can show names and typed text (contacts, channels, node name,
 * the message field) get the colour emoji as their fallback: a copy made once
 * on the UI thread, the generated font staying const. */
typedef struct {
    lv_font_t font;
    bool ready;
} emoji_copy_t;

static const lv_font_t * with_emoji(emoji_copy_t * copy, const lv_font_t * base, meshcore_emoji_scale_t scale)
{
    if(!copy->ready) {
        copy->font = *base;
        copy->font.fallback = meshcore_emoji_font_scaled(base, scale);
        copy->ready = true;
    }
    return &copy->font;
}

static const lv_font_t * text_with_emoji(void)
{
    static emoji_copy_t copy;
    return with_emoji(&copy, &meshcore_text_24, MESHCORE_EMOJI_TEXT);
}
const lv_font_t * meshcore_typography_body(void)
{
    return text_with_emoji();
}

const lv_font_t * meshcore_typography_navigation(int32_t viewport_width)
{
    static emoji_copy_t small, large;
    return viewport_width < 640 ? with_emoji(&small, &meshcore_menu_14, MESHCORE_EMOJI_SMALL)
                                : with_emoji(&large, &meshcore_menu_22, MESHCORE_EMOJI_TEXT);
}

LV_FONT_DECLARE(meshcore_hero_52)
LV_FONT_DECLARE(meshcore_brand_20)
LV_FONT_DECLARE(meshcore_mono_11)
LV_FONT_DECLARE(meshcore_mono_15)
LV_FONT_DECLARE(meshcore_mono_9)
LV_FONT_DECLARE(meshcore_value_35)
const lv_font_t * meshcore_typography_hero(bool compact) { return compact ? &meshcore_display_24 : &meshcore_hero_52; }
const lv_font_t * meshcore_typography_brand(void) { return &meshcore_brand_20; }
const lv_font_t * meshcore_typography_mono(void)
{
    static emoji_copy_t copy;
    return with_emoji(&copy, &meshcore_mono_11, MESHCORE_EMOJI_SMALL);
}
const lv_font_t * meshcore_typography_terminal(void)
{
    static emoji_copy_t copy;
    return with_emoji(&copy, &meshcore_mono_15, MESHCORE_EMOJI_SMALL);
}
const lv_font_t * meshcore_typography_micro(void)
{
    static emoji_copy_t copy;
    return with_emoji(&copy, &meshcore_mono_9, MESHCORE_EMOJI_SMALL);
}
LV_FONT_DECLARE(meshcore_clock_220)
LV_FONT_DECLARE(meshcore_clock_96)
const lv_font_t * meshcore_typography_clock(bool compact) { return compact ? &meshcore_clock_96 : &meshcore_clock_220; }
const lv_font_t * meshcore_typography_value(bool compact) { return compact ? &meshcore_display_24 : &meshcore_value_35; }
const lv_font_t * meshcore_typography_message(void) { return text_with_emoji(); }

/* Generated fonts are const: the fallback goes on a copy, made once on the
 * UI thread. LVGL symbols come from its built-in Montserrat. */
const lv_font_t * meshcore_typography_controls(void)
{
    static lv_font_t font;
    static bool ready;
    static lv_font_t symbols; /* LVGL symbols, then emoji */
    if(!ready) {
        symbols = lv_font_montserrat_22;
        symbols.fallback = meshcore_emoji_font_for(&meshcore_menu_22);
        font = meshcore_menu_22;
        font.fallback = &symbols;
        ready = true;
    }
    return &font;
}

const lv_font_t * meshcore_typography_status(void)
{
    static lv_font_t font;
    static bool ready;
    if(!ready) {
        font = meshcore_mono_11;
        font.fallback = &lv_font_montserrat_12;
        ready = true;
    }
    return &font;
}

/* The keyboard's emoji page: the control font, LVGL symbols, then emoji at
 * key size. */
const lv_font_t * meshcore_typography_emoji_keys(void)
{
    static lv_font_t font, symbols;
    static bool ready;
    if(!ready) {
        symbols = lv_font_montserrat_22;
        symbols.fallback = meshcore_emoji_font_sized(&meshcore_menu_22, true);
        font = meshcore_menu_22;
        font.fallback = &symbols;
        ready = true;
    }
    return &font;
}
