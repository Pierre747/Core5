/* Colour emoji: the table, the image font behind the text fonts, invisible
 * joiners, the keyboard's emoji pages (open, turn, type, back, wrap) and the
 * plain layout without them, and a message limit counted in bytes. */
#include "ui_test_helpers.h"
#include "ui/meshcore_emoji.h"
#include "ui/meshcore_keyboard.h"
#include "ui/meshcore_typography.h"
#include <string.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }

/* First code point of a UTF-8 string. */
static uint32_t first_code(const char *s)
{
    const unsigned char *u = (const unsigned char *)s;
    if (u[0] < 0x80)
        return u[0];
    if ((u[0] & 0xE0) == 0xC0)
        return ((uint32_t)(u[0] & 0x1F) << 6) | (u[1] & 0x3F);
    if ((u[0] & 0xF0) == 0xE0)
        return ((uint32_t)(u[0] & 0x0F) << 12) | ((uint32_t)(u[1] & 0x3F) << 6) | (u[2] & 0x3F);
    return ((uint32_t)(u[0] & 0x07) << 18) | ((uint32_t)(u[1] & 0x3F) << 12) | ((uint32_t)(u[2] & 0x3F) << 6) |
           (u[3] & 0x3F);
}

static int key_index(lv_obj_t *keyboard, const char *key)
{
    const char *const *map = lv_keyboard_get_map_array(keyboard);
    int id = 0;
    for (size_t i = 0; map[i][0] != '\0'; ++i) {
        if (strcmp(map[i], "\n") == 0)
            continue;
        if (strcmp(map[i], key) == 0)
            return id;
        ++id;
    }
    return -1;
}

static void press(lv_obj_t *keyboard, const char *key)
{
    int id = key_index(keyboard, key);
    if (id < 0)
        fprintf(stderr, "key not found: %s\n", key);
    CHECK(id >= 0);
    lv_buttonmatrix_set_selected_button(keyboard, (uint32_t)id);
    lv_obj_send_event(keyboard, LV_EVENT_VALUE_CHANGED, NULL);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    /* Table: sorted, every keyboard emoji has its image. */
    CHECK(meshcore_emoji_count() >= 350 && meshcore_emoji_size == 24);
    /* 0.9.53 (issue #5): every one-code-point emoji of Noto Color Emoji and
     * the flags, packed; each unpacks to exactly its size. */
    CHECK(meshcore_emoji_total >= 1600 && meshcore_emoji_code_at(meshcore_emoji_total) == 0);
    for (size_t i = 1; i < meshcore_emoji_total; ++i)
        CHECK(meshcore_emoji_packed[i - 1].code < meshcore_emoji_packed[i].code);
    {
        static uint8_t px[36 * 36 * 4];
        size_t keys = 0;
        for (size_t i = 0; i < meshcore_emoji_total; ++i) {
            const meshcore_emoji_packed_t *p = &meshcore_emoji_packed[i];
            CHECK((p->size == 24 || p->size == 36) && p->colors >= 1 && p->colors <= 64);
            CHECK(meshcore_emoji_unpack(p, px));
            keys += p->size == 36;
        }
        CHECK(keys == meshcore_emoji_count());
        meshcore_emoji_packed_t bad = meshcore_emoji_packed[0];
        bad.length = (uint16_t)(bad.length - 1U); /* cut short: refused */
        CHECK(!meshcore_emoji_unpack(&bad, px) && !meshcore_emoji_unpack(NULL, px));
        bad = meshcore_emoji_packed[0];
        bad.size = 37;
        CHECK(!meshcore_emoji_unpack(&bad, px));
    }
    /* The ones of issue #5, and a flag (🇵🇱) on its first indicator only. */
    static const uint32_t asked[] = {0x1F333, 0x2600, 0x1F50B, 0x1F5FC, 0x1F31E, 0x1FAE0};
    for (size_t i = 0; i < sizeof(asked) / sizeof(asked[0]); ++i)
        CHECK(meshcore_emoji_image(asked[i]) != NULL);
    CHECK(meshcore_emoji_flag(0x1F1F5, 0x1F1F1) != 0 && meshcore_emoji_image(meshcore_emoji_flag(0x1F1F5, 0x1F1F1)) != NULL);
    CHECK(meshcore_emoji_flag(0x1F1F5, 'L') == 0 && meshcore_emoji_image(meshcore_emoji_flag(0x1F1FD, 0x1F1FD)) == NULL);
    CHECK(meshcore_emoji_invisible(0x20E3) && meshcore_emoji_invisible(0xE0067)); /* keycap mark, tag */
    /* 1.0.1: a character no font draws is noted once, for the log. */
    {
        size_t before = meshcore_emoji_missing(NULL, 0);
        lv_font_glyph_dsc_t gm;
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x0416, 0); /* Ж: Cyrillic, not drawn */
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x0416, 0);
        uint32_t codes_missing[40];
        size_t n = meshcore_emoji_missing(codes_missing, 40);
        CHECK(n == before + 1 && codes_missing[n - 1] == 0x0416);
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x1F333, 0); /* drawn: not noted */
        CHECK(meshcore_emoji_missing(NULL, 0) == n);
        /* 1.0.1: a line break, a joiner, a variation selector are drawn as nothing on purpose */
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x000A, 0);
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x200D, 0);
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0xFE0F, 0);
        CHECK(meshcore_emoji_missing(NULL, 0) == n);
        /* 1.0.2: superscript digits of a name in ArtGateOne's 1.0.1 log are drawn */
        CHECK(lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x2076, 0) && gm.box_w > 0);
        CHECK(lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x2078, 0) && gm.box_w > 0);
        CHECK(lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x2085, 0) && gm.box_w > 0);
        /* 1.0.3: the arrow of ArtGateOne's 1.0.2 log */
        CHECK(lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0x2192, 0) && gm.box_w > 0);
        CHECK(meshcore_emoji_missing(NULL, 0) == n);
        /* 1.0.2: broken UTF-8 (read as 0 by LVGL) is noted as FFFD */
        lv_font_get_glyph_dsc(meshcore_typography_message(), &gm, 0, 0);
        n = meshcore_emoji_missing(codes_missing, 40);
        CHECK(codes_missing[n - 1] == 0xFFFD);
    }
    for (size_t i = 0; i < meshcore_emoji_count(); ++i) {
        const lv_image_dsc_t *img = meshcore_emoji_image(first_code(meshcore_emoji_text(i)));
        CHECK(img != NULL && img->header.w == 24 && img->header.h == 24 && img->data_size == 24U * 24U * 4U);
    }
    CHECK(meshcore_emoji_text(meshcore_emoji_count()) == NULL);
    /* 0.9.32: characters a text font sends on to the emoji are counted, the
     * last ones kept, oldest first. */
    uint32_t before = 0, after = 0, codes[40];
    int32_t line = 0;
    (void)meshcore_emoji_trace(NULL, 0, &before, NULL);
    lv_font_glyph_dsc_t gd;
    const lv_font_t *body = meshcore_typography_body();
    CHECK(lv_font_get_glyph_dsc(body, &gd, 0x1F4BB, 0)); /* 💻: from the emoji */
    CHECK(lv_font_get_glyph_dsc(body, &gd, 'A', 0));     /* in the font: not counted */
    (void)lv_font_get_glyph_dsc(body, &gd, 0xD55C, 0);   /* 한: in neither (中 is, since 1.0.7) */
    CHECK(meshcore_emoji_trace(codes, 40, &after, &line) >= 2 && after == before + 2 && line == body->line_height);
    size_t n = meshcore_emoji_trace(codes, 40, NULL, NULL);
    CHECK(n <= 32 && codes[n - 2] == 0x1F4BB && codes[n - 1] == 0xD55C);
    for (int i = 0; i < 40; ++i)
        (void)lv_font_get_glyph_dsc(body, &gd, 0x1F600 + (uint32_t)i, 0);
    CHECK(meshcore_emoji_trace(codes, 40, &after, NULL) == 32 && after == before + 42 && codes[31] == 0x1F600 + 39 &&
          codes[0] == 0x1F600 + 8);
    CHECK(meshcore_emoji_trace(codes, 3, NULL, NULL) == 3 && codes[2] == 0x1F600 + 39);
    CHECK(meshcore_emoji_image(0x1F600) != NULL && meshcore_emoji_image('A') == NULL);
    CHECK(meshcore_emoji_invisible(0xFE0F) && meshcore_emoji_invisible(0x200D) && meshcore_emoji_invisible(0x1F3FD));
    CHECK(!meshcore_emoji_invisible(0x1F600));

    /* Fonts: the message, body and control fonts find emoji through their fallback. */
    lv_font_glyph_dsc_t g;
    const lv_font_t *text = meshcore_typography_message();
    CHECK(lv_font_get_glyph_dsc(text, &g, 0x1F600, 0) && g.box_w == 24 && g.box_h == 24);
    CHECK(g.ofs_y >= -(int32_t)text->base_line - 2); /* not dropped below the line */
    CHECK(lv_font_get_glyph_dsc(meshcore_typography_body(), &g, 0x2764, 0xFE0F) && g.box_w == 24);
    CHECK(lv_font_get_glyph_dsc(meshcore_typography_controls(), &g, 0x1F44D, 0) && g.box_w == 24);
    CHECK(lv_font_get_glyph_dsc(text, &g, 0xFE0F, 0) && g.adv_w <= 1);
    /* Small size: every emoji at 16 px, centred on the 12 px monospaced line
     * (the node name at the top right, details). */
    CHECK(meshcore_emoji_small_size == 16 && meshcore_emoji_image_scaled(0x1F600, MESHCORE_EMOJI_SCALES) == NULL);
    for (size_t i = 0; i < meshcore_emoji_total; ++i) {
        const lv_image_dsc_t *img = meshcore_emoji_image_scaled(meshcore_emoji_code_at(i), MESHCORE_EMOJI_SMALL);
        CHECK(img != NULL && img->header.w == 16 && img->header.h == 16 && img->data_size == 16U * 16U * 4U);
        CHECK(meshcore_emoji_image_scaled(meshcore_emoji_code_at(i), MESHCORE_EMOJI_SMALL) == img); /* kept */
    }
    CHECK(meshcore_emoji_unpacked_bytes() > 0 && meshcore_emoji_unpacked_bytes() < 8U * 1024U * 1024U);
    /* Flags in a text: 🇵🇱 is one flag on the first indicator, the second
     * takes no room; 🇵🇱🇫🇷 two flags. */
    CHECK(lv_font_get_glyph_dsc(text, &g, 0x1F1F5, 0x1F1F1) && g.box_w == 24);
    CHECK(lv_font_get_glyph_dsc(text, &g, 0x1F1F1, 0x1F1EB) && g.adv_w <= 1);
    CHECK(lv_font_get_glyph_dsc(text, &g, 0x1F1EB, 0x1F1F7) && g.box_w == 24);
    CHECK(lv_font_get_glyph_dsc(text, &g, 0x1F1F7, 0) && g.adv_w <= 1);
    const lv_font_t *mono = meshcore_typography_mono();
    CHECK(lv_font_get_glyph_dsc(mono, &g, 0x1F4BB, 0) && g.box_w == 16 && g.box_h == 16); /* 💻 */
    CHECK(g.ofs_y == (int32_t)(mono->line_height - mono->base_line) - 16 - ((int32_t)mono->line_height - 16) / 2);
    CHECK(meshcore_emoji_font_scaled(mono, MESHCORE_EMOJI_SCALES) == NULL);
    /* The message field and contact names (navigation font). */
    CHECK(lv_font_get_glyph_dsc(meshcore_typography_navigation(1280), &g, 0x1F4BB, 0) && g.box_w == 24);
    CHECK(lv_font_get_glyph_dsc(meshcore_typography_navigation(320), &g, 0x1F4BB, 0) && g.box_w == 16);
    CHECK(meshcore_emoji_font_for(text != NULL ? &lv_font_montserrat_14 : NULL) != NULL);
    /* A label: "a😀b" is about an emoji wider than "ab". */
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    lv_point_t ab, aeb;
    lv_text_get_size(&ab, "ab", text, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_text_get_size(&aeb, "a\xF0\x9F\x98\x80" "b", text, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    CHECK(aeb.x - ab.x >= 20 && aeb.x - ab.x <= 28 && aeb.y == ab.y);

    /* Keyboard: emoji key, pages, typing, back to letters. */
    lv_obj_t *screen = lv_display_get_screen_active(display);
    lv_obj_t *box = lv_obj_create(screen), *ta = lv_textarea_create(box);
    lv_obj_t *kb = meshcore_keyboard_create(box, false, NULL, NULL);
    CHECK(kb && ta);
    meshcore_keyboard_set_target(kb, ta);
    meshcore_keyboard_set_layout(kb, MESHCORE_KEYBOARD_TEXT);
    int emoji_key = key_index(kb, "\xF0\x9F\x98\x80");
    CHECK(emoji_key >= 0 && !lv_buttonmatrix_has_button_ctrl(kb, (uint32_t)emoji_key, LV_BUTTONMATRIX_CTRL_HIDDEN));
    unsigned int pages = (unsigned int)((meshcore_emoji_count() + 29U) / 30U);
    char first_page[16], second_page[16], last_page[16];
    snprintf(first_page, sizeof(first_page), "1/%u", pages);
    snprintf(second_page, sizeof(second_page), "2/%u", pages);
    snprintf(last_page, sizeof(last_page), "%u/%u", pages, pages);
    press(kb, "\xF0\x9F\x98\x80");
    CHECK(lv_keyboard_get_mode(kb) == LV_KEYBOARD_MODE_SPECIAL && key_index(kb, first_page) >= 0);
    press(kb, meshcore_emoji_text(0));
    CHECK(strcmp(lv_textarea_get_text(ta), meshcore_emoji_text(0)) == 0);
    press(kb, LV_SYMBOL_RIGHT);
    CHECK(key_index(kb, second_page) >= 0 && key_index(kb, meshcore_emoji_text(30)) >= 0);
    press(kb, meshcore_emoji_text(31));
    press(kb, LV_SYMBOL_LEFT);
    press(kb, LV_SYMBOL_LEFT); /* wraps to the last page */
    CHECK(key_index(kb, last_page) >= 0 && key_index(kb, meshcore_emoji_text(meshcore_emoji_count() - 1U)) >= 0);
    press(kb, last_page); /* the page number types nothing */
    press(kb, LV_SYMBOL_BACKSPACE);
    char expect[32];
    snprintf(expect, sizeof(expect), "%s", meshcore_emoji_text(0));
    CHECK(strcmp(lv_textarea_get_text(ta), expect) == 0);
    press(kb, "abc");
    CHECK(lv_keyboard_get_mode(kb) == LV_KEYBOARD_MODE_USER_1);
    press(kb, "\xF0\x9F\x98\x80");
    CHECK(key_index(kb, last_page) >= 0); /* back on the page left */
    press(kb, "abc");
    /* 0.9.54, accents: a long press on a letter just typed shows its forms;
     * one touched replaces the letter; beside them, the letter stays. Every
     * form is drawn by the key font (no placeholder). */
    {
        static const char *const keys[] = {"a", "A", "c", "e", "E", "é", "i", "I", "l", "L", "n", "o", "O", "s", "S",
                                           "t", "u", "U", "y", "z", "Z", "?", ".", ",", "’"};
        const lv_font_t *key_font = meshcore_typography_controls();
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
            const char *const *forms = meshcore_keyboard_variants(keys[i]);
            CHECK(forms != NULL && forms[0] != NULL);
            size_t n = 0;
            for (; forms[n] != NULL; ++n) {
                lv_font_glyph_dsc_t fg;
                uint32_t code = first_code(forms[n]);
                CHECK(lv_font_get_glyph_dsc(key_font, &fg, code, 0) && !fg.is_placeholder && fg.adv_w > 0);
            }
            CHECK(n <= MESHCORE_KEYBOARD_VARIANTS_MAX);
        }
        CHECK(meshcore_keyboard_variants("b") == NULL && meshcore_keyboard_variants(NULL) == NULL);
        CHECK(strcmp(meshcore_keyboard_variants("l")[0], "\xC5\x82") == 0); /* ł first */
        lv_textarea_set_text(ta, "");
        press(kb, "z");
        press(kb, "a");
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL);
        lv_obj_t *forms = meshcore_keyboard_variants_shown(kb);
        CHECK(forms != NULL && strcmp(lv_buttonmatrix_get_button_text(forms, 9), "\xC4\x85") == 0); /* ą */
        lv_buttonmatrix_set_selected_button(forms, 9);
        lv_obj_send_event(forms, LV_EVENT_VALUE_CHANGED, NULL);
        CHECK(strcmp(lv_textarea_get_text(ta), "z\xC4\x85") == 0 && meshcore_keyboard_variants_shown(kb) == NULL);
        lv_timer_handler(); /* the forms go */
        /* A one-shot capital: the capital forms. */
        press(kb, LV_SYMBOL_UP);
        press(kb, "L");
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL);
        forms = meshcore_keyboard_variants_shown(kb);
        CHECK(forms != NULL && strcmp(lv_buttonmatrix_get_button_text(forms, 0), "\xC5\x81") == 0); /* Ł */
        lv_buttonmatrix_set_selected_button(forms, 0);
        lv_obj_send_event(forms, LV_EVENT_VALUE_CHANGED, NULL);
        CHECK(strcmp(lv_textarea_get_text(ta), "z\xC4\x85\xC5\x81") == 0);
        lv_timer_handler();
        /* Beside the forms: the letter stays; a key without forms, nothing. */
        press(kb, "o");
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL);
        forms = meshcore_keyboard_variants_shown(kb);
        CHECK(forms != NULL);
        lv_obj_send_event(lv_obj_get_parent(forms), LV_EVENT_CLICKED, NULL);
        CHECK(meshcore_keyboard_variants_shown(kb) == NULL && strcmp(lv_textarea_get_text(ta), "z\xC4\x85\xC5\x81o") == 0);
        lv_timer_handler();
        press(kb, "b");
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL);
        CHECK(meshcore_keyboard_variants_shown(kb) == NULL);
        /* Released: a late long press offers nothing; hidden keyboard: closed. */
        press(kb, "e");
        lv_obj_send_event(kb, LV_EVENT_RELEASED, NULL);
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL);
        CHECK(meshcore_keyboard_variants_shown(kb) == NULL);
        press(kb, "e");
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL);
        CHECK(meshcore_keyboard_variants_shown(kb) != NULL);
        meshcore_keyboard_show(kb, false);
        CHECK(meshcore_keyboard_variants_shown(kb) == NULL);
        lv_timer_handler();
        press(kb, "e");
        lv_obj_send_event(kb, LV_EVENT_LONG_PRESSED, NULL); /* left open: goes with the keyboard below */
        CHECK(meshcore_keyboard_variants_shown(kb) != NULL);
    }
    /* Plain layout (passwords): the key is hidden and does nothing. */
    meshcore_keyboard_set_layout(kb, MESHCORE_KEYBOARD_PLAIN);
    emoji_key = key_index(kb, "\xF0\x9F\x98\x80");
    CHECK(emoji_key >= 0 && lv_buttonmatrix_has_button_ctrl(kb, (uint32_t)emoji_key, LV_BUTTONMATRIX_CTRL_HIDDEN));
    meshcore_keyboard_set_layout(kb, MESHCORE_KEYBOARD_TEXT);
    CHECK(!lv_buttonmatrix_has_button_ctrl(kb, (uint32_t)emoji_key, LV_BUTTONMATRIX_CTRL_HIDDEN));
    /* Drawn without crash. */
    lv_obj_set_hidden(kb, false);
    lv_obj_update_layout(screen);
    lv_refr_now(display);
    lv_obj_delete(box);
    lv_display_delete(display);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    puts("emoji: table, fonts, label, keyboard pages, typing, wrap, plain layout passed");
    return EXIT_SUCCESS;
}
