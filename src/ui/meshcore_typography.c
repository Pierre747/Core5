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

/* Text of messages and bodies: colour emoji as its fallback (copy made once
 * on the UI thread; the generated font stays const). */
static const lv_font_t * text_with_emoji(void)
{
    static lv_font_t font;
    static bool ready;
    if(!ready) {
        font = meshcore_text_24;
        font.fallback = meshcore_emoji_font_for(&meshcore_text_24);
        ready = true;
    }
    return &font;
}
const lv_font_t * meshcore_typography_body(void)
{
    return text_with_emoji();
}

const lv_font_t * meshcore_typography_navigation(int32_t viewport_width)
{
    return viewport_width < 640 ? &meshcore_menu_14 : &meshcore_menu_22;
}

LV_FONT_DECLARE(meshcore_hero_52)
LV_FONT_DECLARE(meshcore_brand_20)
LV_FONT_DECLARE(meshcore_mono_11)
LV_FONT_DECLARE(meshcore_mono_15)
LV_FONT_DECLARE(meshcore_mono_9)
LV_FONT_DECLARE(meshcore_value_35)
const lv_font_t * meshcore_typography_hero(bool compact) { return compact ? &meshcore_display_24 : &meshcore_hero_52; }
const lv_font_t * meshcore_typography_brand(void) { return &meshcore_brand_20; }
const lv_font_t * meshcore_typography_mono(void) { return &meshcore_mono_11; }
const lv_font_t * meshcore_typography_terminal(void) { return &meshcore_mono_15; }
const lv_font_t * meshcore_typography_micro(void) { return &meshcore_mono_9; }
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
