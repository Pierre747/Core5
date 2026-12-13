#include "meshcore_tile_jpeg.h"
#include "lvgl/src/libs/tjpgd/tjpgd.h"
#include <string.h>

/* TJpgDec (bundled with LVGL) decodes from a caller-given work area, with
 * no heap and no global state: safe in the tile worker thread. Its output
 * here is 24-bit (JD_FORMAT 0), in blue, green, red order in LVGL's copy
 * (its native order), packed to RGB565 block by block. */

#define POOL_SIZE 4096U

typedef struct {
    const uint8_t *data;
    size_t size, pos;
    uint16_t *pixels;
} source_t;

static size_t input(JDEC *jd, uint8_t *buffer, size_t n)
{
    source_t *s = jd->device;
    size_t left = s->size - s->pos;
    if (n > left)
        n = left;
    if (buffer != NULL)
        memcpy(buffer, s->data + s->pos, n);
    s->pos += n;
    return n;
}

static int output(JDEC *jd, void *bitmap, JRECT *rect)
{
    source_t *s = jd->device;
    const uint8_t *rgb = bitmap;
    if (rect->right >= MESHCORE_TILE_SIDE || rect->bottom >= MESHCORE_TILE_SIDE)
        return 0;
    for (unsigned int y = rect->top; y <= rect->bottom; ++y)
        for (unsigned int x = rect->left; x <= rect->right; ++x, rgb += 3)
            s->pixels[y * MESHCORE_TILE_SIDE + x] =
                (uint16_t)(((rgb[2] & 0xF8U) << 8) | ((rgb[1] & 0xFCU) << 3) | (rgb[0] >> 3));
    return 1;
}

bool meshcore_tile_jpeg_decode(const uint8_t *data, size_t size, uint16_t *pixels)
{
    if (data == NULL || pixels == NULL || size < 4)
        return false;
    uint32_t pool[POOL_SIZE / sizeof(uint32_t)]; /* aligned work area */
    source_t s = {data, size, 0, pixels};
    JDEC jd;
    if (jd_prepare(&jd, input, pool, sizeof(pool), &s) != JDR_OK || jd.width != MESHCORE_TILE_SIDE ||
        jd.height != MESHCORE_TILE_SIDE)
        return false;
    return jd_decomp(&jd, output, 0) == JDR_OK;
}
