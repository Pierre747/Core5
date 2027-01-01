#ifndef MESHCORE_EMOJI_H
#define MESHCORE_EMOJI_H
/* Colour emoji of CORE5: Noto Color Emoji images (src/ui/emoji, generated
 * by tools/emoji/generate.py) in flash, shown through an LVGL image font
 * that the text fonts use as their fallback, so an emoji typed on the
 * keyboard or received from the mesh appears in any label or text area
 * using those fonts. Variation selector FE0F, zero-width joiner, skin
 * tones, the keycap mark (20E3) and tags take no room (a joined sequence
 * shows its parts side by side, 1️⃣ shows as 1). An emoji outside the set
 * shows LVGL's placeholder.
 *
 * 0.9.53 (issue #5): every one-code-point emoji of the font (about 1,400)
 * and the country flags, packed in flash (a 64-colour palette, run-length
 * coded: tools/emoji/generate.py); an image is unpacked the first time it
 * is shown, into the PSRAM, and kept. Unpacking may run in LVGL's draw
 * threads: the cache is filled with atomic operations, no lock. */
#include "lvgl/lvgl.h"
#include <stddef.h>
#include <stdint.h>

/* Image sizes, in the order of meshcore_emoji_entry_t.image. */
typedef enum {
    MESHCORE_EMOJI_TEXT,  /* 24 px: messages, menus */
    MESHCORE_EMOJI_KEY,   /* 36 px: the keyboard's emoji page */
    MESHCORE_EMOJI_SMALL, /* 16 px: small monospaced text, compact menus */
    MESHCORE_EMOJI_SCALES
} meshcore_emoji_scale_t;

/* One packed image (tools/emoji/generate.py): at offset in
 * meshcore_emoji_blob, length bytes, stored size x size (36: keyboard
 * emoji, 24: the others), colors palette entries. */
typedef struct {
    uint32_t code; /* code point, or a flag (meshcore_emoji_flag) */
    uint32_t offset;
    uint16_t length;
    uint8_t size;
    uint8_t colors;
} meshcore_emoji_packed_t;

extern const uint8_t meshcore_emoji_blob[];
extern const meshcore_emoji_packed_t meshcore_emoji_packed[];
extern const size_t meshcore_emoji_total;      /* packed images, flags included */
extern const char *const meshcore_emoji_typed[];
extern const size_t meshcore_emoji_keys_total; /* on the keyboard */
extern const unsigned int meshcore_emoji_size;     /* in text: 24 */
extern const unsigned int meshcore_emoji_key_size; /* on the keyboard's emoji page: 36 */
extern const unsigned int meshcore_emoji_small_size; /* small text: 16 */

/* The image of a code point (text size, or keyboard size when big), NULL
 * when not in the set. */
const lv_image_dsc_t *meshcore_emoji_image(uint32_t code);
const lv_image_dsc_t *meshcore_emoji_image_sized(uint32_t code, bool big);
const lv_image_dsc_t *meshcore_emoji_image_scaled(uint32_t code, meshcore_emoji_scale_t scale);
/* Code points that are drawn with no width (FE0F, ZWJ, skin tones, FE0E,
 * the keycap mark, tags). */
bool meshcore_emoji_invisible(uint32_t code);
/* 0.9.53: the code of the flag made of two regional indicators (U+1F1E6
 * ..U+1F1FF), 0 when either is not one. A flag shows on the first of its
 * two indicators, the second takes no room. */
uint32_t meshcore_emoji_flag(uint32_t first, uint32_t second);
/* 0.9.53: the code of the index-th packed image (tests), 0 past the end. */
uint32_t meshcore_emoji_code_at(size_t index);
/* 0.9.53: bytes of PSRAM taken by the images unpacked so far. */
size_t meshcore_emoji_unpacked_bytes(void);
/* Unpacks a packed image into out (size x size x 4 bytes, B G R A): false
 * when the data does not hold exactly that (tests: every image). */
bool meshcore_emoji_unpack(const meshcore_emoji_packed_t *p, uint8_t *out);
/* Image font centred on the lines of text (whose metrics it takes), with
 * emoji of the given size; made once per pair (up to 12), NULL when out of
 * memory or for a bad scale. _for: text size; _sized: keyboard size if big. */
const lv_font_t *meshcore_emoji_font_for(const lv_font_t *text);
const lv_font_t *meshcore_emoji_font_sized(const lv_font_t *text, bool big);
const lv_font_t *meshcore_emoji_font_scaled(const lv_font_t *text, meshcore_emoji_scale_t scale);
/* Keyboard: the emoji in page order, as they are typed. */
size_t meshcore_emoji_count(void);
/* 0.9.32, diagnosis: every character a text font sent on to the emoji (it
 * was not in the font) is counted and the last ones kept; the start-up
 * guard prints them when a start is stuck (14/12: a draw thread looped on
 * such characters with the large text). Fills codes (oldest first, at most
 * max) and returns how many; *count gets the total so far, *line the line
 * height of the text font of the last one. */
size_t meshcore_emoji_trace(uint32_t *codes, size_t max, uint32_t *count, int32_t *line);
/* 1.0.1, diagnosis: the characters no font could draw so far (each once, 32
 * at most, in the order met): their number; up to max of them in codes. */
size_t meshcore_emoji_missing(uint32_t *codes, size_t max);
const char *meshcore_emoji_text(size_t index);
#endif
