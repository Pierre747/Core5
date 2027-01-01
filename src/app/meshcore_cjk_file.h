#ifndef MESHCORE_CJK_FILE_H
#define MESHCORE_CJK_FILE_H

/* Full set of common Chinese characters (1.0.9): the file
 * <root>/core5/fonts/zh-common.font, made by tools/fonts/cjk_common.py and
 * downloaded from the CORE5 repository (fonts/zh-common.font) by Options >
 * Keyboard and language. It adds what the firmware's Chinese fonts lack (GB
 * 2312 level 1), at their two sizes (13 and 20 px). This part only checks
 * and reads the file (no LVGL); src/ui/meshcore_cjk_font.c turns it into
 * fonts. The whole file is checked before anything is used: sizes, bounds,
 * code points in order and its CRC-32. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_CJK_FILE_NAME "zh-common.font"
#define MESHCORE_CJK_FILE_MAX (2U * 1024U * 1024U) /* about 0.9 MB now */
#define MESHCORE_CJK_FILE_FONTS 2U
#define MESHCORE_CJK_FILE_RECORD 12U

typedef struct {
    uint16_t size, line_height;
    int16_t base_line;
    uint32_t count, first;  /* glyphs; code point of the first */
    const uint8_t *records; /* count x MESHCORE_CJK_FILE_RECORD bytes */
    const uint8_t *bitmap;  /* 4 bits a pixel */
    uint32_t bitmap_size;
} meshcore_cjk_file_font_t;

typedef struct {
    unsigned int font_count;
    meshcore_cjk_file_font_t fonts[MESHCORE_CJK_FILE_FONTS];
} meshcore_cjk_file_t;

typedef struct {
    uint32_t bitmap_index;
    uint16_t adv_w; /* 1/16 px */
    uint8_t box_w, box_h;
    int8_t ofs_x, ofs_y;
    uint32_t code; /* code point */
} meshcore_cjk_file_glyph_t;

/* Checks a whole file in memory; out points into data (keep it). */
bool meshcore_cjk_file_parse(const uint8_t *data, size_t size, meshcore_cjk_file_t *out);
/* Glyph i (0 .. count-1) of a font from meshcore_cjk_file_parse. */
bool meshcore_cjk_file_glyph(const meshcore_cjk_file_font_t *font, uint32_t i, meshcore_cjk_file_glyph_t *out);
/* <root>/core5/fonts and <root>/core5/fonts/zh-common.font. */
bool meshcore_cjk_file_dir(const char *root, char *out, size_t size);
bool meshcore_cjk_file_path(const char *root, char *out, size_t size);
/* CRC-32 (IEEE, as zlib) of data. */
uint32_t meshcore_cjk_file_crc32(const uint8_t *data, size_t size);

#endif
