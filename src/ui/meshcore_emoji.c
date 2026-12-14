#include "meshcore_emoji.h"

#define FONTS 12

/* One image font per (text font, size). */
static struct made {
    const lv_font_t *text;
    meshcore_emoji_scale_t scale;
    lv_font_t *emoji;
} made[FONTS];

/* No width at all: a 1 x 1 transparent pixel (an image font needs a width). */
static const uint8_t blank_px[4] = {0, 0, 0, 0};
static const lv_image_dsc_t blank = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_ARGB8888, .w = 1, .h = 1, .stride = 4},
    .data_size = sizeof(blank_px),
    .data = blank_px,
};

const lv_image_dsc_t *meshcore_emoji_image(uint32_t code) { return meshcore_emoji_image_scaled(code, MESHCORE_EMOJI_TEXT); }

const lv_image_dsc_t *meshcore_emoji_image_sized(uint32_t code, bool big)
{
    return meshcore_emoji_image_scaled(code, big ? MESHCORE_EMOJI_KEY : MESHCORE_EMOJI_TEXT);
}

const lv_image_dsc_t *meshcore_emoji_image_scaled(uint32_t code, meshcore_emoji_scale_t scale)
{
    if ((unsigned int)scale >= MESHCORE_EMOJI_SCALES)
        return NULL;
    size_t lo = 0, hi = meshcore_emoji_total;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t c = meshcore_emoji_by_code[mid].code;
        if (c == code)
            return meshcore_emoji_by_code[mid].image[scale];
        if (c < code)
            lo = mid + 1;
        else
            hi = mid;
    }
    return NULL;
}

bool meshcore_emoji_invisible(uint32_t code)
{
    return code == 0xFE0F || code == 0xFE0E || code == 0x200D || (code >= 0x1F3FB && code <= 0x1F3FF);
}

size_t meshcore_emoji_count(void) { return meshcore_emoji_total; }
const char *meshcore_emoji_text(size_t index) { return index < meshcore_emoji_total ? meshcore_emoji_typed[index] : NULL; }

/* Diagnosis (0.9.32): written by the draw threads, read by the start-up
 * guard; a torn value only spoils a log line. */
#define TRACE 32U
static volatile uint32_t trace_codes[TRACE];
static volatile uint32_t trace_count;
static volatile int32_t trace_line;

size_t meshcore_emoji_trace(uint32_t *codes, size_t max, uint32_t *count, int32_t *line)
{
    uint32_t total = trace_count;
    if (count != NULL)
        *count = total;
    if (line != NULL)
        *line = trace_line;
    size_t n = total < TRACE ? total : TRACE;
    if (codes == NULL || max == 0)
        return 0;
    if (n > max)
        n = max;
    for (size_t i = 0; i < n; ++i)
        codes[i] = trace_codes[(total - n + i) % TRACE];
    return n;
}

/* Glyph images. LVGL puts a glyph's top at line top + (line height -
 * baseline) - height - ofs_y, with the text font's metrics: ofs_y centres
 * the emoji on the line. */
static const void *path_cb(const lv_font_t *font, uint32_t unicode, uint32_t unicode_next, int32_t *offset_y,
                           void *user_data)
{
    (void)font;
    (void)unicode_next;
    const struct made *m = user_data;
    const lv_font_t *text = m->text;
    uint32_t at = trace_count;
    trace_codes[at % TRACE] = unicode;
    trace_line = text != NULL ? text->line_height : 0;
    trace_count = at + 1U;
    if (meshcore_emoji_invisible(unicode))
        return &blank;
    const lv_image_dsc_t *img = meshcore_emoji_image_scaled(unicode, m->scale);
    if (img != NULL && text != NULL) {
        int32_t lh = text->line_height, h = (int32_t)img->header.h;
        *offset_y = (lh - text->base_line) - h - (lh - h) / 2;
    }
    return img;
}

static unsigned int scale_px(meshcore_emoji_scale_t scale)
{
    return scale == MESHCORE_EMOJI_KEY ? meshcore_emoji_key_size
           : scale == MESHCORE_EMOJI_SMALL ? meshcore_emoji_small_size
                                           : meshcore_emoji_size;
}

const lv_font_t *meshcore_emoji_font_scaled(const lv_font_t *text, meshcore_emoji_scale_t scale)
{
    if ((unsigned int)scale >= MESHCORE_EMOJI_SCALES)
        return NULL;
    for (size_t i = 0; i < FONTS; ++i)
        if (made[i].emoji != NULL && made[i].text == text && made[i].scale == scale)
            return made[i].emoji;
    for (size_t i = 0; i < FONTS; ++i)
        if (made[i].emoji == NULL) {
            unsigned int size = scale_px(scale);
            unsigned int line = text != NULL && (unsigned int)text->line_height > size ? (unsigned int)text->line_height : size;
            made[i].text = text;
            made[i].scale = scale;
            lv_font_t *f = lv_imgfont_create((uint16_t)line, path_cb, &made[i]);
            if (f == NULL)
                return NULL;
            if (text != NULL && (unsigned int)text->line_height >= size) {
                f->line_height = text->line_height;
                f->base_line = text->base_line;
            }
            made[i].emoji = f;
            return f;
        }
    return NULL;
}

const lv_font_t *meshcore_emoji_font_sized(const lv_font_t *text, bool big)
{
    return meshcore_emoji_font_scaled(text, big ? MESHCORE_EMOJI_KEY : MESHCORE_EMOJI_TEXT);
}

const lv_font_t *meshcore_emoji_font_for(const lv_font_t *text) { return meshcore_emoji_font_scaled(text, MESHCORE_EMOJI_TEXT); }
