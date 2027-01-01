#include "meshcore_qr_reader.h"
#include "meshcore_attr.h"
#include "quirc.h"
#include <string.h>

bool meshcore_qr_reader_init(meshcore_qr_reader_t *r, int width, int height)
{
    if (r == NULL || width <= 0 || height <= 0)
        return false;
    memset(r, 0, sizeof(*r));
    r->q = quirc_new();
    if (r->q == NULL)
        return false;
    if (quirc_resize(r->q, width, height) < 0) {
        quirc_destroy(r->q);
        r->q = NULL;
        return false;
    }
    r->width = width;
    r->height = height;
    return true;
}

void meshcore_qr_reader_free(meshcore_qr_reader_t *r)
{
    if (r != NULL && r->q != NULL) {
        quirc_destroy(r->q);
        r->q = NULL;
    }
}

uint8_t *meshcore_qr_reader_picture(meshcore_qr_reader_t *r)
{
    return r != NULL && r->q != NULL ? quirc_begin(r->q, NULL, NULL) : NULL;
}

/* MeshCore links are URLs: printable ASCII, UTF-8 allowed, no control bytes. */
static bool printable(const uint8_t *p, int n)
{
    for (int i = 0; i < n; ++i)
        if (p[i] < 0x20 || p[i] == 0x7F)
            return false;
    return n > 0;
}

/* Light of the picture: quirc_end() thresholds it in place, so before. */
static void measure(meshcore_qr_reader_t *r)
{
    uint8_t *img = quirc_begin(r->q, NULL, NULL); /* the same picture, not cleared */
    size_t n = (size_t)r->width * (size_t)r->height;
    uint32_t hist[256] = {0};
    uint64_t sum = 0;
    for (size_t i = 0; i < n; ++i) {
        ++hist[img[i]];
        sum += img[i];
    }
    size_t cut = n / 50, seen = 0; /* 2 % */
    int low = 0, high = 255;
    for (; low < 255 && seen + hist[low] <= cut; ++low)
        seen += hist[low];
    for (seen = 0; high > 0 && seen + hist[high] <= cut; --high)
        seen += hist[high];
    r->look.low = (uint8_t)low;
    r->look.high = (uint8_t)high;
    r->look.mean = (uint8_t)(n ? sum / n : 0);
}

const char *meshcore_qr_error_name(int error)
{
    return error == 0 ? "" : quirc_strerror((quirc_decode_error_t)error);
}

bool meshcore_qr_reader_decode(meshcore_qr_reader_t *r, char *text, size_t size)
{
    if (r == NULL || r->q == NULL || text == NULL || size == 0)
        return false;
    text[0] = '\0';
    memset(&r->look, 0, sizeof(r->look));
    measure(r);
    quirc_end(r->q);
    int count = quirc_count(r->q);
    r->look.located = count > 0 ? (unsigned int)count : 0U;
    for (int i = 0; i < count; ++i) {
        /* About 4 and 9 KB: not on the stack, not in internal RAM. */
        static struct quirc_code code MESHCORE_PSRAM_BSS;
        static struct quirc_data data MESHCORE_PSRAM_BSS;
        quirc_extract(r->q, i, &code);
        quirc_decode_error_t err = quirc_decode(&code, &data);
        if (err == QUIRC_ERROR_DATA_ECC) { /* seen in a mirror */
            quirc_flip(&code);
            err = quirc_decode(&code, &data);
        }
        if (err != QUIRC_SUCCESS)
            r->look.error = (int)err;
        if (err != QUIRC_SUCCESS)
            continue;
        if (data.payload_len <= 0 || (size_t)data.payload_len >= size || !printable(data.payload, data.payload_len)) {
            ++r->look.rejected;
            continue;
        }
        memcpy(text, data.payload, (size_t)data.payload_len);
        text[data.payload_len] = '\0';
        return true;
    }
    return false;
}

void meshcore_qr_rgb565_to_grey(const uint16_t *src, size_t stride, int x, int y, int w, int h, int step,
                                uint8_t *out)
{
    if (src == NULL || out == NULL || step <= 0)
        return;
    for (int row = 0; row + step <= h; row += step) {
        const uint16_t *line = src + (size_t)(y + row) * stride + (size_t)x;
        for (int col = 0; col + step <= w; col += step) {
            uint16_t p = line[col];
            unsigned r5 = p >> 11, g6 = (p >> 5) & 0x3F, b5 = p & 0x1F;
            /* Rec. 601 luma on 8-bit channels, integer only. */
            unsigned r8 = (r5 * 527U + 23U) >> 6, g8 = (g6 * 259U + 33U) >> 6, b8 = (b5 * 527U + 23U) >> 6;
            *out++ = (uint8_t)((r8 * 77U + g8 * 150U + b8 * 29U) >> 8);
        }
    }
}

/* BMP: 14-byte file header, 40-byte info header, 256 grey entries, rows
 * bottom-up padded to 4 bytes. */
size_t meshcore_qr_bmp_size(int w, int h)
{
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
        return 0;
    size_t row = ((size_t)w + 3U) & ~(size_t)3U;
    return 14U + 40U + 1024U + row * (size_t)h;
}

static void le16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void le32w(uint8_t *p, uint32_t v)
{
    le16(p, v);
    le16(p + 2, v >> 16);
}

size_t meshcore_qr_grey_bmp(const uint8_t *grey, int w, int h, uint8_t *out, size_t size)
{
    size_t total = meshcore_qr_bmp_size(w, h);
    if (grey == NULL || out == NULL || total == 0 || size < total)
        return 0;
    size_t row = ((size_t)w + 3U) & ~(size_t)3U, data = 14U + 40U + 1024U;
    memset(out, 0, data);
    out[0] = 'B';
    out[1] = 'M';
    le32w(out + 2, (uint32_t)total);
    le32w(out + 10, (uint32_t)data);
    le32w(out + 14, 40);
    le32w(out + 18, (uint32_t)w);
    le32w(out + 22, (uint32_t)h); /* positive: bottom-up */
    le16(out + 26, 1);
    le16(out + 28, 8);
    le32w(out + 34, (uint32_t)(row * (size_t)h));
    le32w(out + 46, 256);
    for (int i = 0; i < 256; ++i) {
        uint8_t *e = out + 54 + i * 4;
        e[0] = e[1] = e[2] = (uint8_t)i;
    }
    for (int y = 0; y < h; ++y) {
        uint8_t *dst = out + data + (size_t)(h - 1 - y) * row;
        memcpy(dst, grey + (size_t)y * (size_t)w, (size_t)w);
        memset(dst + w, 0, row - (size_t)w);
    }
    return total;
}
