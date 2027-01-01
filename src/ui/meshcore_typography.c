#include "meshcore_typography.h"
#include "meshcore_cjk_font.h"
#include "meshcore_emoji.h"

/* Generated symbols stay private to this module. No PC font lookup or loading. */
LV_FONT_DECLARE(meshcore_display_32)
LV_FONT_DECLARE(meshcore_display_24)
LV_FONT_DECLARE(meshcore_text_24)
LV_FONT_DECLARE(meshcore_menu_22)
LV_FONT_DECLARE(meshcore_menu_14)
LV_FONT_DECLARE(meshcore_hero_52)
LV_FONT_DECLARE(meshcore_brand_20)
LV_FONT_DECLARE(meshcore_mono_11)
LV_FONT_DECLARE(meshcore_mono_15)
LV_FONT_DECLARE(meshcore_mono_9)
LV_FONT_DECLARE(meshcore_value_35)
LV_FONT_DECLARE(meshcore_clock_220)
LV_FONT_DECLARE(meshcore_clock_96)
/* 0.9.26, "large text": drawn at their size (tools/fonts/large.py), with the
 * Spanish letters inside. */
LV_FONT_DECLARE(meshcore_text_30)
LV_FONT_DECLARE(meshcore_menu_27)
LV_FONT_DECLARE(meshcore_display_29)
LV_FONT_DECLARE(meshcore_mono_13)
LV_FONT_DECLARE(meshcore_mono_18)

/* Chosen before the first font is asked for (the chains below are made
 * once): a change applies at the next start. */
static bool large;
static bool handed_out;

bool meshcore_typography_set_large(bool on)
{
    if(handed_out && on != large)
        return false;
    large = on;
    return true;
}

bool meshcore_typography_large(void)
{
    return large;
}
/* Spanish letters (ñ Ñ ¿ ¡, 0.9.9) of each text font: tools/fonts/supplement.py. */
LV_FONT_DECLARE(meshcore_display_32_es)
LV_FONT_DECLARE(meshcore_display_24_es)
LV_FONT_DECLARE(meshcore_text_24_es)
LV_FONT_DECLARE(meshcore_menu_22_es)
LV_FONT_DECLARE(meshcore_menu_14_es)
LV_FONT_DECLARE(meshcore_hero_52_es)
LV_FONT_DECLARE(meshcore_brand_20_es)
LV_FONT_DECLARE(meshcore_mono_11_es)
LV_FONT_DECLARE(meshcore_mono_15_es)
LV_FONT_DECLARE(meshcore_mono_9_es)
LV_FONT_DECLARE(meshcore_value_35_es)
/* 1.0.7: the Chinese of the interface, after every text font (tools/fonts/cjk.py). */
LV_FONT_DECLARE(meshcore_cjk_small)
LV_FONT_DECLARE(meshcore_cjk)
LV_FONT_DECLARE(meshcore_cjk_title)

/* Generated fonts are const: fallbacks go on copies, made once on the UI
 * thread. Every text font is followed by its Spanish supplement, by the
 * Chinese characters (1.0.7), then by what the use needs (colour emoji,
 * LVGL symbols, nothing). */
typedef struct {
    lv_font_t font, extra, cjk, cjk_more, common;
    bool ready;
} chain_t;

/* The Chinese size for a font: 13 px up to 16 px of line height, 40 px (the
 * page titles only, then 20 px) from 50 px, else 20 px. */
const lv_font_t * meshcore_typography_cjk_for(const lv_font_t * base)
{
    if(base == NULL)
        return &meshcore_cjk;
    return base->line_height <= 16 ? &meshcore_cjk_small : base->line_height >= 50 ? &meshcore_cjk_title : &meshcore_cjk;
}

static const lv_font_t * supplement_of(const lv_font_t * base)
{
    static const struct {
        const lv_font_t * base, * extra;
    } pairs[] = {
        {&meshcore_display_32, &meshcore_display_32_es}, {&meshcore_display_24, &meshcore_display_24_es},
        {&meshcore_text_24, &meshcore_text_24_es},       {&meshcore_menu_22, &meshcore_menu_22_es},
        {&meshcore_menu_14, &meshcore_menu_14_es},       {&meshcore_hero_52, &meshcore_hero_52_es},
        {&meshcore_brand_20, &meshcore_brand_20_es},     {&meshcore_mono_11, &meshcore_mono_11_es},
        {&meshcore_mono_15, &meshcore_mono_15_es},       {&meshcore_mono_9, &meshcore_mono_9_es},
        {&meshcore_value_35, &meshcore_value_35_es},
    };
    for(size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); ++i)
        if(pairs[i].base == base)
            return pairs[i].extra;
    return NULL;
}

/* base, its Spanish letters, the Chinese characters, then after (may be NULL). */
static const lv_font_t * chain(chain_t * c, const lv_font_t * base, const lv_font_t * after)
{
    handed_out = true;
    if(!c->ready) {
        const lv_font_t * extra = supplement_of(base);
        c->font = *base;
        c->cjk = *meshcore_typography_cjk_for(base);
        /* 1.0.9: the full set of common characters when it was downloaded
         * (meshcore_cjk_font.c), after the firmware's at the same size. */
        const lv_font_t * common = meshcore_cjk_font_common(c->cjk.dsc == meshcore_cjk_small.dsc ? 13U : 20U);
        const lv_font_t * next = after;
        if(common != NULL) {
            c->common = *common;
            c->common.fallback = after;
            next = &c->common;
        }
        c->cjk.fallback = next;
        if(c->cjk.dsc == meshcore_cjk_title.dsc) { /* the titles' few characters, then the 20 px ones */
            c->cjk_more = meshcore_cjk;
            c->cjk_more.fallback = next;
            c->cjk.fallback = &c->cjk_more;
        }
        if(extra != NULL) {
            c->extra = *extra;
            c->extra.fallback = &c->cjk;
            c->font.fallback = &c->extra;
        }
        else {
            c->font.fallback = &c->cjk;
        }
        c->ready = true;
    }
    return &c->font;
}

/* Fonts that can show names and typed text (contacts, channels, node name,
 * the message field) get the colour emoji after the Spanish letters. */
static const lv_font_t * with_emoji(chain_t * c, const lv_font_t * base, meshcore_emoji_scale_t scale)
{
    return c->ready ? &c->font : chain(c, base, meshcore_emoji_font_scaled(base, scale));
}

const lv_font_t * meshcore_typography_title(void)
{
    static chain_t c;
    return chain(&c, &meshcore_display_32, NULL);
}

const lv_font_t * meshcore_typography_section(void)
{
    static chain_t c;
    return chain(&c, large ? &meshcore_display_29 : &meshcore_display_24, NULL);
}

static const lv_font_t * text_with_emoji(void)
{
    static chain_t c;
    return with_emoji(&c, large ? &meshcore_text_30 : &meshcore_text_24, MESHCORE_EMOJI_TEXT);
}
const lv_font_t * meshcore_typography_body(void)
{
    return text_with_emoji();
}

const lv_font_t * meshcore_typography_navigation(int32_t viewport_width)
{
    static chain_t small, big;
    return viewport_width < 640 ? with_emoji(&small, &meshcore_menu_14, MESHCORE_EMOJI_SMALL)
           : with_emoji(&big, large ? &meshcore_menu_27 : &meshcore_menu_22, MESHCORE_EMOJI_TEXT);
}

const lv_font_t * meshcore_typography_hero(bool compact)
{
    static chain_t small, big;
    return compact ? chain(&small, &meshcore_display_24, NULL) : chain(&big, &meshcore_hero_52, NULL);
}
const lv_font_t * meshcore_typography_brand(void)
{
    static chain_t c;
    return chain(&c, &meshcore_brand_20, NULL);
}
const lv_font_t * meshcore_typography_mono(void)
{
    static chain_t c;
    return with_emoji(&c, large ? &meshcore_mono_13 : &meshcore_mono_11, MESHCORE_EMOJI_SMALL);
}
const lv_font_t * meshcore_typography_terminal(void)
{
    static chain_t c;
    return with_emoji(&c, large ? &meshcore_mono_18 : &meshcore_mono_15, MESHCORE_EMOJI_SMALL);
}
const lv_font_t * meshcore_typography_micro(void)
{
    static chain_t c;
    return with_emoji(&c, large ? &meshcore_mono_11 : &meshcore_mono_9, MESHCORE_EMOJI_SMALL);
}
/* Digits only (tools/fonts/clock_font.py): nothing to add. */
const lv_font_t * meshcore_typography_clock(bool compact) { return compact ? &meshcore_clock_96 : &meshcore_clock_220; }
const lv_font_t * meshcore_typography_value(bool compact)
{
    static chain_t small, big;
    return compact ? chain(&small, &meshcore_display_24, NULL) : chain(&big, &meshcore_value_35, NULL);
}
const lv_font_t * meshcore_typography_message(void) { return text_with_emoji(); }

/* LVGL symbols come from its built-in Montserrat. */
const lv_font_t * meshcore_typography_controls(void)
{
    static chain_t c;
    static lv_font_t symbols; /* LVGL symbols, then emoji */
    const lv_font_t * base = large ? &meshcore_menu_27 : &meshcore_menu_22;
    if(!c.ready) {
        symbols = lv_font_montserrat_22; /* the Tab5 build has no 26 px Montserrat */
        symbols.fallback = meshcore_emoji_font_for(base);
    }
    return chain(&c, base, &symbols);
}

const lv_font_t * meshcore_typography_status(void)
{
    static chain_t c;
    return large ? chain(&c, &meshcore_mono_13, &lv_font_montserrat_14) : chain(&c, &meshcore_mono_11, &lv_font_montserrat_12);
}

/* The keyboard's emoji page: the control font, LVGL symbols, then emoji at
 * key size. */
const lv_font_t * meshcore_typography_emoji_keys(void)
{
    static chain_t c;
    static lv_font_t symbols;
    if(!c.ready) {
        symbols = lv_font_montserrat_22;
        symbols.fallback = meshcore_emoji_font_sized(&meshcore_menu_22, true);
    }
    return chain(&c, &meshcore_menu_22, &symbols);
}
