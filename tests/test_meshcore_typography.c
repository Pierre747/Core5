#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/meshcore_typography.h"
#include "font_samples.h"

#if LV_TXT_ENC != LV_TXT_ENC_UTF8
#error "MeshCore T5 requires UTF-8"
#endif

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

/* Bounded decoder for known test literals; do not depend on LVGL private APIs. */
static uint32_t next_codepoint(const char * text, size_t length, size_t * offset)
{
    CHECK(*offset < length);
    unsigned char first = (unsigned char)text[(*offset)++];
    if(first < 0x80) return first;
    unsigned int remaining = first < 0xE0 ? 1 : 2;
    CHECK(first >= 0xC2 && first < 0xF0);
    uint32_t codepoint = first & (remaining == 1 ? 0x1F : 0x0F);
    for(unsigned int i = 0; i < remaining; ++i) {
        CHECK(*offset < length);
        unsigned char byte = (unsigned char)text[(*offset)++];
        CHECK((byte & 0xC0) == 0x80);
        codepoint = (codepoint << 6) | (byte & 0x3F);
    }
    CHECK(codepoint >= (remaining == 1 ? 0x80U : 0x800U));
    CHECK(codepoint < 0xD800 || codepoint > 0xDFFF);
    return codepoint;
}

static void check_glyph(const lv_font_t * font, uint32_t codepoint)
{
    lv_font_glyph_dsc_t glyph;
    if(!lv_font_get_glyph_dsc(font, &glyph, codepoint, 0) || glyph.is_placeholder ||
       glyph.resolved_font != font) {
        fprintf(stderr, "Missing glyph U+%04X\n", (unsigned int)codepoint);
        exit(EXIT_FAILURE);
    }
    if(codepoint == 0x20 || codepoint == 0xA0) return;
    CHECK(glyph.format == LV_FONT_GLYPH_FORMAT_A4);
    CHECK(glyph.box_w > 0 && glyph.box_h > 0);
    const uint8_t * bitmap = lv_font_get_glyph_static_bitmap(&glyph);
    CHECK(bitmap != NULL);
    size_t bytes = ((size_t)glyph.box_w * glyph.box_h + 1) / 2;
    bool has_ink = false;
    for(size_t i = 0; i < bytes; ++i) has_ink |= bitmap[i] != 0;
    CHECK(has_ink);
    lv_font_glyph_release_draw_data(&glyph);
}

/* The large fonts (tools/fonts/large.py) carry ñ Ñ ¿ ¡ themselves. */
static bool own_spanish(const lv_font_t * font, bool big)
{
    return big && (font == meshcore_typography_body() || font == meshcore_typography_section() ||
                   font == meshcore_typography_navigation(1280) || font == meshcore_typography_mono() ||
                   font == meshcore_typography_terminal());
}

int main(int argc, char ** argv)
{
    /* 0.9.26: "large", the fonts of the large text option. */
    bool big = argc == 2 && strcmp(argv[1], "large") == 0;
    CHECK(argc == 1 || big);
    lv_init();
    CHECK(meshcore_typography_set_large(big) && meshcore_typography_large() == big);
    const lv_font_t * fonts[] = {
        meshcore_typography_title(), meshcore_typography_section(),
        meshcore_typography_body(), meshcore_typography_navigation(1280),
        meshcore_typography_navigation(320),
        meshcore_typography_hero(false),meshcore_typography_brand(),
        meshcore_typography_mono(),meshcore_typography_terminal(),meshcore_typography_micro(),
        meshcore_typography_value(false),
    };
    /* Chosen once: the other size waits for a restart. */
    CHECK(!meshcore_typography_set_large(!big) && meshcore_typography_large() == big);
    /* Large: drawn at their size, not scaled (body 30, menus 27, sections
     * 29, mono 13 and 18, micro 11); the rest as in normal. */
    CHECK(meshcore_typography_body()->line_height == (big ? 30 : 24));
    CHECK(meshcore_typography_navigation(1280)->line_height == (big ? 27 : 22));
    CHECK(meshcore_typography_controls()->line_height == (big ? 27 : 22));
    CHECK(meshcore_typography_section()->line_height == (big ? 35 : 29));
    CHECK(meshcore_typography_title()->line_height < 50);
    CHECK(meshcore_typography_navigation(640) == meshcore_typography_navigation(1280));
    CHECK(meshcore_typography_navigation(639) == meshcore_typography_navigation(320));
    /* Names and typed text show emoji: the message field, contacts, node name. */
    CHECK(meshcore_typography_navigation(1280)->fallback != NULL && meshcore_typography_mono()->fallback != NULL);
    /* Every text font is followed by its Spanish letters (0.9.9), then the
     * Chinese characters (1.0.7); titles and values by nothing else. */
    CHECK(meshcore_typography_title()->fallback != NULL && meshcore_typography_title()->fallback->fallback != NULL &&
          meshcore_typography_title()->fallback->fallback->fallback == NULL);
    CHECK(meshcore_typography_value(false)->fallback != NULL && meshcore_typography_value(false)->fallback->fallback != NULL &&
          meshcore_typography_value(false)->fallback->fallback->fallback == NULL);
    /* 1.0.7: the Chinese of the interface in every text font, 13 px under
     * the small fonts, 20 px under the others. */
    for(size_t f = 0; f < sizeof(fonts) / sizeof(fonts[0]); ++f) {
        lv_font_glyph_dsc_t g;
        bool title = fonts[f]->line_height >= 50; /* the 52 px titles: their few characters at 40 px, then 20 px */
        CHECK(lv_font_get_glyph_dsc(fonts[f], &g, 0x4E3B, 0) && g.box_w > 0 && g.box_h > 0 && g.adv_w > 0); /* 主 */
        CHECK(g.resolved_font != NULL && g.resolved_font->line_height == meshcore_typography_cjk_for(fonts[f])->line_height);
        CHECK(lv_font_get_glyph_dsc(fonts[f], &g, 0x4E2D, 0) && g.box_w > 0 && g.box_h > 0 && g.adv_w > 0); /* 中 */
        CHECK(g.resolved_font != NULL &&
              g.resolved_font->line_height == (title ? 25 : meshcore_typography_cjk_for(fonts[f])->line_height));
        CHECK(lv_font_get_glyph_dsc(fonts[f], &g, 0xFF1A, 0) && g.adv_w > 0); /* ：the Chinese colon */
    }
    static const uint32_t spanish[] = {0xF1, 0xD1, 0xBF, 0xA1}; /* ñ Ñ ¿ ¡ */
    for(size_t f = 0; f < sizeof(fonts) / sizeof(fonts[0]); ++f)
        for(size_t k = 0; k < sizeof(spanish) / sizeof(spanish[0]); ++k) {
            lv_font_glyph_dsc_t g;
            CHECK(lv_font_get_glyph_dsc(fonts[f], &g, spanish[k], 0) && g.box_w > 0 && g.box_h > 0 && g.adv_w > 0);
            /* from the supplement; the large fonts hold them */
            CHECK(g.resolved_font != NULL && (g.resolved_font == fonts[f]) == own_spanish(fonts[f], big));
        }
    /* 0.9.53 (issue #5): the Polish letters ą ć ę ł ń ś ź ż and capitals, in
     * every text font; D-DIN (hero, brand) has none and shows none. */
    static const uint32_t polish[] = {0x104, 0x105, 0x106, 0x107, 0x118, 0x119, 0x141, 0x142,
                                      0x143, 0x144, 0x15A, 0x15B, 0x179, 0x17A, 0x17B, 0x17C};
    for(size_t f = 0; f < sizeof(fonts) / sizeof(fonts[0]); ++f) {
        bool ddin = fonts[f] == meshcore_typography_hero(false) || fonts[f] == meshcore_typography_brand();
        for(size_t k = 0; k < sizeof(polish) / sizeof(polish[0]); ++k) {
            lv_font_glyph_dsc_t g;
            bool found = lv_font_get_glyph_dsc(fonts[f], &g, polish[k], 0) && !g.is_placeholder && g.box_w > 0;
            CHECK(found != ddin);
            if(found)
                CHECK(g.adv_w > 0 && g.resolved_font != NULL && (g.resolved_font == fonts[f]) == own_spanish(fonts[f], big));
        }
    }
    /* 0.9.53: the rest of Latin-1 (² from the issue #5 log, ß, ©, ½...) in
     * every font, D-DIN included; Rajdhani's missing ones drawn from Oxanium. */
    static const uint32_t latin1[] = {0xB2, 0xB3, 0xB9, 0xBD, 0xDF, 0xA9, 0xAE, 0xA3, 0xE5, 0xF8, 0xD7, 0xF7};
    for(size_t f = 0; f < sizeof(fonts) / sizeof(fonts[0]); ++f)
        for(size_t k = 0; k < sizeof(latin1) / sizeof(latin1[0]); ++k) {
            lv_font_glyph_dsc_t g;
            CHECK(lv_font_get_glyph_dsc(fonts[f], &g, latin1[k], 0) && !g.is_placeholder && g.box_w > 0 && g.adv_w > 0);
            CHECK(g.resolved_font != NULL && (g.resolved_font == fonts[f]) == own_spanish(fonts[f], big));
        }
    static const char french[] =
        " §«°±·»ÀÁÂÄÆÇÈÉÊËÍÎÏÓÔÖÙÚÛÜàáâäæçèéêëíîïóôöùúûüÿŒœŸ–—‘’“”•…€−";
    for(size_t f = 0; f < sizeof(fonts) / sizeof(fonts[0]); ++f) {
        CHECK(fonts[f] != NULL && fonts[f]->static_bitmap);
        /* Text glyphs all come from the font itself (check_glyph), then its
         * Spanish letters (0.9.9), the Chinese characters (1.0.7); the only other fallback allowed is the
         * colour emoji, and nothing after it: 24 px for body text and large
         * menus, 16 px for monospaced text and compact menus. Titles and
         * figures have none. */
        bool own = own_spanish(fonts[f], big);
        CHECK(fonts[f]->fallback != NULL);
        /* 1.0.7: the Chinese characters come between them. */
        const lv_font_t * cjk = own ? fonts[f]->fallback : fonts[f]->fallback->fallback;
        CHECK(cjk != NULL && cjk->line_height == meshcore_typography_cjk_for(fonts[f])->line_height);
        if(cjk->line_height >= 50) /* the titles' characters, then the 20 px ones */
            CHECK((cjk = cjk->fallback) != NULL && cjk->line_height == 25);
        const lv_font_t * after = cjk->fallback;
        if(after != NULL) {
            lv_font_glyph_dsc_t emoji;
            bool large = fonts[f] == meshcore_typography_body() || fonts[f] == meshcore_typography_navigation(1280);
            bool small = fonts[f] == meshcore_typography_navigation(320) || fonts[f] == meshcore_typography_mono() ||
                         fonts[f] == meshcore_typography_terminal() || fonts[f] == meshcore_typography_micro();
            CHECK((large || small) && after->fallback == NULL);
            CHECK(lv_font_get_glyph_dsc(fonts[f], &emoji, 0x1F600, 0) && emoji.resolved_font == after);
            CHECK(emoji.box_w == (large ? 24 : 16) && emoji.box_h == emoji.box_w);
        }
        for(uint32_t codepoint = 0x20; codepoint <= 0x7E; ++codepoint) check_glyph(fonts[f], codepoint);
        size_t offset = 0;
        while(offset < strlen(french)) check_glyph(fonts[f], next_codepoint(french, strlen(french), &offset));
        for(size_t sample = 0; sample < sizeof(font_samples) / sizeof(font_samples[0]); ++sample) {
            offset = 0;
            size_t length = strlen(font_samples[sample]);
            while(offset < length) check_glyph(fonts[f], next_codepoint(font_samples[sample], length, &offset));
            lv_point_t size;
            lv_text_get_size(&size, font_samples[sample], fonts[f], 0, 0, 1280, LV_TEXT_FLAG_NONE);
            CHECK(size.x > 0 && size.x < 1280 && size.y > 0 && size.y < 720);
        }
    }
    lv_deinit();
    puts(big ? "Typography (large text):" : "Typography (normal text):");
    puts("Typography: every subset glyph, no placeholder, emoji fallback for names and typed text, bitmaps and French samples passed");
    return EXIT_SUCCESS;
}
