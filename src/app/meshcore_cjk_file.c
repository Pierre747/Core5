#include "meshcore_cjk_file.h"
#include <stdio.h>
#include <string.h>

#define MAGIC "C5CJK1\0\0"
#define MAGIC_SIZE 8U
#define FONT_HEAD 20U

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
static uint32_t u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

uint32_t meshcore_cjk_file_crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; data != NULL && i < size; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k)
            crc = crc & 1U ? (crc >> 1) ^ 0xEDB88320U : crc >> 1;
    }
    return ~crc;
}

bool meshcore_cjk_file_glyph(const meshcore_cjk_file_font_t *font, uint32_t i, meshcore_cjk_file_glyph_t *out)
{
    if (font == NULL || out == NULL || font->records == NULL || i >= font->count)
        return false;
    const uint8_t *r = font->records + (size_t)i * MESHCORE_CJK_FILE_RECORD;
    out->bitmap_index = u32(r);
    out->adv_w = u16(r + 4);
    out->box_w = r[6];
    out->box_h = r[7];
    out->ofs_x = (int8_t)r[8];
    out->ofs_y = (int8_t)r[9];
    out->code = font->first + u16(r + 10);
    return true;
}

/* Every glyph inside the bitmap, code points strictly rising, sizes that
 * LVGL's glyph fields hold (bitmap index 20 bits, advance 12 bits). */
static bool font_valid(const meshcore_cjk_file_font_t *f)
{
    if (f->size < 8 || f->size > 64 || f->line_height < f->size || f->line_height > 96 || f->count == 0 ||
        f->count > 30000 || f->first < 0x2000 || f->bitmap_size >= (1U << 20))
        return false;
    uint32_t last = 0;
    for (uint32_t i = 0; i < f->count; ++i) {
        meshcore_cjk_file_glyph_t g;
        if (!meshcore_cjk_file_glyph(f, i, &g) || (i > 0 && g.code <= last) || g.adv_w >= 4096 || g.code > 0x10FFFF)
            return false;
        uint32_t bytes = ((uint32_t)g.box_w * g.box_h + 1U) / 2U;
        if (g.bitmap_index > f->bitmap_size || bytes > f->bitmap_size - g.bitmap_index)
            return false;
        last = g.code;
    }
    return true;
}

bool meshcore_cjk_file_parse(const uint8_t *data, size_t size, meshcore_cjk_file_t *out)
{
    if (out != NULL)
        memset(out, 0, sizeof(*out));
    if (data == NULL || out == NULL || size < MAGIC_SIZE + 4U + 4U || size > MESHCORE_CJK_FILE_MAX ||
        memcmp(data, MAGIC, MAGIC_SIZE) != 0)
        return false;
    if (meshcore_cjk_file_crc32(data, size - 4U) != u32(data + size - 4U))
        return false;
    unsigned int count = u16(data + MAGIC_SIZE);
    if (count == 0 || count > MESHCORE_CJK_FILE_FONTS)
        return false;
    size_t at = MAGIC_SIZE + 4U, end = size - 4U;
    if (at + (size_t)count * FONT_HEAD > end)
        return false;
    size_t body = at + (size_t)count * FONT_HEAD;
    for (unsigned int i = 0; i < count; ++i) {
        const uint8_t *h = data + at + (size_t)i * FONT_HEAD;
        meshcore_cjk_file_font_t *f = &out->fonts[i];
        f->size = u16(h);
        f->line_height = u16(h + 2);
        f->base_line = (int16_t)u16(h + 4);
        f->count = u32(h + 8);
        f->first = u32(h + 12);
        f->bitmap_size = u32(h + 16);
        if (f->count > 30000 || f->bitmap_size > MESHCORE_CJK_FILE_MAX)
            return false;
        size_t need = (size_t)f->count * MESHCORE_CJK_FILE_RECORD + f->bitmap_size;
        if (body > end || need > end - body)
            return false;
        f->records = data + body;
        f->bitmap = f->records + (size_t)f->count * MESHCORE_CJK_FILE_RECORD;
        body += need;
        if (!font_valid(f))
            return false;
    }
    if (body != end)
        return false;
    out->font_count = count;
    return true;
}

bool meshcore_cjk_file_dir(const char *root, char *out, size_t size)
{
    if (root == NULL || root[0] == '\0' || out == NULL)
        return false;
    int n = snprintf(out, size, "%s/core5/fonts", root);
    return n > 0 && (size_t)n < size;
}

bool meshcore_cjk_file_path(const char *root, char *out, size_t size)
{
    if (root == NULL || root[0] == '\0' || out == NULL)
        return false;
    int n = snprintf(out, size, "%s/core5/fonts/%s", root, MESHCORE_CJK_FILE_NAME);
    return n > 0 && (size_t)n < size;
}
