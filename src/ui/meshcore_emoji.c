#include "meshcore_emoji.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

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

/* ---- Packed images (0.9.53) ------------------------------------------------ */

#define FLAG_BASE 0x200000U
#define RI_FIRST 0x1F1E6U
#define RI_LAST 0x1F1FFU
/* What the unpacked images may take in the PSRAM: beyond it, an emoji not
 * seen yet shows the placeholder (every image at every size: about 6 MB). */
#define UNPACKED_MAX (4U * 1024U * 1024U)
#define MAX_SIDE 36U

/* One unpacked image: its descriptor, then its pixels. */
typedef struct {
    lv_image_dsc_t dsc;
    uint8_t px[];
} unpacked_t;

static unpacked_t **cache[MESHCORE_EMOJI_SCALES];
static size_t unpacked_bytes;

static void *psram_alloc(size_t size)
{
#ifdef ESP_PLATFORM
    return heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    return calloc(1, size);
#endif
}

uint32_t meshcore_emoji_flag(uint32_t first, uint32_t second)
{
    if (first < RI_FIRST || first > RI_LAST || second < RI_FIRST || second > RI_LAST)
        return 0;
    return FLAG_BASE | (first - RI_FIRST) << 8 | (second - RI_FIRST);
}

uint32_t meshcore_emoji_code_at(size_t index) { return index < meshcore_emoji_total ? meshcore_emoji_packed[index].code : 0; }

size_t meshcore_emoji_unpacked_bytes(void) { return __atomic_load_n(&unpacked_bytes, __ATOMIC_RELAXED); }

static size_t find(uint32_t code)
{
    size_t lo = 0, hi = meshcore_emoji_total;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t c = meshcore_emoji_packed[mid].code;
        if (c == code)
            return mid;
        if (c < code)
            lo = mid + 1;
        else
            hi = mid;
    }
    return SIZE_MAX;
}

bool meshcore_emoji_unpack(const meshcore_emoji_packed_t *p, uint8_t *out)
{
    if (p == NULL || out == NULL || p->colors == 0 || p->colors > 0x80 || p->size == 0 || p->size > MAX_SIDE ||
        (size_t)p->colors * 4U > p->length)
        return false;
    const uint8_t *pal = meshcore_emoji_blob + p->offset;
    const uint8_t *at = pal + (size_t)p->colors * 4U, *end = meshcore_emoji_blob + p->offset + p->length;
    size_t n = (size_t)p->size * p->size, i = 0;
    while (i < n && at < end) {
        uint8_t b = *at++;
        size_t run = 1;
        if (b & 0x80U) {
            if (at >= end)
                return false;
            run = (size_t)(b & 0x7FU) + 2U;
            b = *at++;
        }
        if (b >= p->colors || run > n - i)
            return false;
        for (; run > 0; --run, ++i)
            memcpy(out + 4U * i, pal + 4U * b, 4U);
    }
    return i == n && at == end;
}

/* Area average of a straight-alpha B G R A image, src_side to dst_side
 * (either way), weighted by alpha so the edges keep their colour. */
static void resize(const uint8_t *src, unsigned int s, uint8_t *dst, unsigned int d)
{
    float step = (float)s / (float)d;
    for (unsigned int dy = 0; dy < d; ++dy)
        for (unsigned int dx = 0; dx < d; ++dx) {
            float y0 = dy * step, y1 = y0 + step, x0 = dx * step, x1 = x0 + step;
            if (step < 1.0f) { /* growing: the source pixel under the centre */
                y0 = (dy + 0.5f) * step - 0.5f;
                x0 = (dx + 0.5f) * step - 0.5f;
                y0 = y0 < 0 ? 0 : y0;
                x0 = x0 < 0 ? 0 : x0;
                y1 = y0 + 1.0f;
                x1 = x0 + 1.0f;
            }
            float acc[4] = {0, 0, 0, 0}, area = 0;
            for (unsigned int sy = (unsigned int)y0; sy < s && (float)sy < y1; ++sy) {
                float hy = ((float)sy + 1.0f < y1 ? (float)sy + 1.0f : y1) - ((float)sy > y0 ? (float)sy : y0);
                for (unsigned int sx = (unsigned int)x0; sx < s && (float)sx < x1; ++sx) {
                    float wx = ((float)sx + 1.0f < x1 ? (float)sx + 1.0f : x1) - ((float)sx > x0 ? (float)sx : x0);
                    float w = hy * wx;
                    const uint8_t *q = src + 4U * ((size_t)sy * s + sx);
                    float a = q[3] * w;
                    acc[0] += q[0] * a;
                    acc[1] += q[1] * a;
                    acc[2] += q[2] * a;
                    acc[3] += a;
                    area += w;
                }
            }
            uint8_t *o = dst + 4U * ((size_t)dy * d + dx);
            if (acc[3] <= 0.0f || area <= 0.0f) {
                memset(o, 0, 4);
                continue;
            }
            for (int c = 0; c < 3; ++c) {
                float v = acc[c] / acc[3] + 0.5f;
                o[c] = (uint8_t)(v > 255.0f ? 255.0f : v);
            }
            float alpha = acc[3] / area + 0.5f;
            o[3] = (uint8_t)(alpha > 255.0f ? 255.0f : alpha);
        }
}

static unsigned int side_of(meshcore_emoji_scale_t scale)
{
    return scale == MESHCORE_EMOJI_KEY ? meshcore_emoji_key_size
           : scale == MESHCORE_EMOJI_SMALL ? meshcore_emoji_small_size
                                           : meshcore_emoji_size;
}

/* The cache rows, made once (first use, UI thread: the fonts are made there
 * before any draw); NULL when out of memory. */
static unpacked_t **row(meshcore_emoji_scale_t scale)
{
    unpacked_t **r = __atomic_load_n(&cache[scale], __ATOMIC_ACQUIRE);
    if (r != NULL)
        return r;
    unpacked_t **made = psram_alloc(meshcore_emoji_total * sizeof(*made));
    if (made == NULL)
        return NULL;
    unpacked_t **expected = NULL;
    if (!__atomic_compare_exchange_n(&cache[scale], &expected, made, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        free(made);
        return expected;
    }
    return made;
}

static const lv_image_dsc_t *unpacked(size_t index, meshcore_emoji_scale_t scale)
{
    unpacked_t **r = row(scale);
    if (r == NULL)
        return NULL;
    unpacked_t *u = __atomic_load_n(&r[index], __ATOMIC_ACQUIRE);
    if (u != NULL)
        return &u->dsc;
    const meshcore_emoji_packed_t *p = &meshcore_emoji_packed[index];
    unsigned int side = side_of(scale);
    size_t bytes = (size_t)side * side * 4U;
    if (__atomic_load_n(&unpacked_bytes, __ATOMIC_RELAXED) + bytes > UNPACKED_MAX)
        return NULL;
    u = psram_alloc(sizeof(*u) + bytes);
    if (u == NULL)
        return NULL;
    bool ok;
    if (p->size == side) {
        ok = meshcore_emoji_unpack(p, u->px);
    } else {
        uint8_t *stored = psram_alloc((size_t)p->size * p->size * 4U);
        ok = stored != NULL && meshcore_emoji_unpack(p, stored);
        if (ok)
            resize(stored, p->size, u->px, side);
        free(stored);
    }
    if (!ok) {
        free(u);
        return NULL;
    }
    u->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    u->dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
    u->dsc.header.w = side;
    u->dsc.header.h = side;
    u->dsc.header.stride = side * 4U;
    u->dsc.data_size = (uint32_t)bytes;
    u->dsc.data = u->px;
    unpacked_t *expected = NULL;
    if (!__atomic_compare_exchange_n(&r[index], &expected, u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        free(u); /* another draw thread was quicker */
        return &expected->dsc;
    }
    __atomic_add_fetch(&unpacked_bytes, sizeof(*u) + bytes, __ATOMIC_RELAXED);
    return &u->dsc;
}

const lv_image_dsc_t *meshcore_emoji_image_scaled(uint32_t code, meshcore_emoji_scale_t scale)
{
    if ((unsigned int)scale >= MESHCORE_EMOJI_SCALES)
        return NULL;
    size_t index = find(code);
    return index == SIZE_MAX ? NULL : unpacked(index, scale);
}

bool meshcore_emoji_invisible(uint32_t code)
{
    return code == 0xFE0F || code == 0xFE0E || code == 0x200D || code == 0x20E3 || (code >= 0x1F3FB && code <= 0x1F3FF) ||
           (code >= 0xE0020 && code <= 0xE007F);
}

size_t meshcore_emoji_count(void) { return meshcore_emoji_keys_total; }
const char *meshcore_emoji_text(size_t index) { return index < meshcore_emoji_keys_total ? meshcore_emoji_typed[index] : NULL; }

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

/* 1.0.1, diagnosis: the characters no font could draw (LVGL's box), each
 * once, for the serial log (meshcore_emoji_missing). Filled from the draw
 * threads: a slot is taken with an atomic compare-and-swap, no lock. */
#define MISSING 32
static uint32_t missing[MISSING];

/* 1.0.1: characters drawn as nothing on purpose (line breaks, joiners,
 * variation selectors, tags) are not missing glyphs: Pierre's log said
 * "no glyph for 000A" for a line break. */
static bool invisible(uint32_t code)
{
    return code < 0x20U || (code >= 0x7FU && code <= 0x9FU) || code == 0xADU || (code >= 0x200BU && code <= 0x200FU) ||
           (code >= 0x2028U && code <= 0x202EU) || (code >= 0x2060U && code <= 0x206FU) ||
           (code >= 0xFE00U && code <= 0xFE0FU) || code == 0xFEFFU || (code >= 0xE0000U && code <= 0xE01EFU);
}

static void note_missing(uint32_t code)
{
    /* 1.0.2: LVGL reads broken UTF-8 (a byte that starts nothing, a cut
     * sequence) as 0 and draws a box: noted as FFFD, the replacement
     * character (ArtGateOne's photo: a box in a repeater's name, nothing in
     * the log). */
    if (code == 0)
        code = 0xFFFDU;
    if (invisible(code))
        return;
    for (size_t i = 0; i < MISSING; ++i) {
        uint32_t seen = __atomic_load_n(&missing[i], __ATOMIC_RELAXED);
        if (seen == code)
            return;
        if (seen == 0) {
            uint32_t expected = 0;
            if (__atomic_compare_exchange_n(&missing[i], &expected, code, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED) ||
                expected == code)
                return;
        }
    }
}

size_t meshcore_emoji_missing(uint32_t *codes, size_t max)
{
    size_t n = 0;
    for (size_t i = 0; i < MISSING; ++i) {
        uint32_t c = __atomic_load_n(&missing[i], __ATOMIC_RELAXED);
        if (c == 0)
            break;
        if (codes != NULL && n < max)
            codes[n] = c;
        ++n;
    }
    return n;
}

/* Glyph images. LVGL puts a glyph's top at line top + (line height -
 * baseline) - height - ofs_y, with the text font's metrics: ofs_y centres
 * the emoji on the line. */
static const void *path_cb(const lv_font_t *font, uint32_t unicode, uint32_t unicode_next, int32_t *offset_y,
                           void *user_data)
{
    (void)font;
    const struct made *m = user_data;
    const lv_font_t *text = m->text;
    uint32_t at = trace_count;
    trace_codes[at % TRACE] = unicode;
    trace_line = text != NULL ? text->line_height : 0;
    trace_count = at + 1U;
    if (meshcore_emoji_invisible(unicode))
        return &blank;
    /* 0.9.53: a flag is two regional indicators: shown on the first, the
     * second (or a lone one) takes no room. */
    const lv_image_dsc_t *img;
    if (unicode >= RI_FIRST && unicode <= RI_LAST) {
        uint32_t flag = meshcore_emoji_flag(unicode, unicode_next);
        img = flag != 0 ? meshcore_emoji_image_scaled(flag, m->scale) : NULL;
        if (img == NULL)
            return &blank;
    } else {
        img = meshcore_emoji_image_scaled(unicode, m->scale);
        if (img == NULL)
            note_missing(unicode);
    }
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
