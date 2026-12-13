#ifndef MESHCORE_PNG_H
#define MESHCORE_PNG_H
/* Small PNG decoder for map tiles, written for a background thread: no heap,
 * no global state, every byte of the file checked (chunk CRC, zlib Adler-32,
 * exact sizes), so a damaged file is refused rather than half drawn.
 *
 * Supports what tile servers and tools produce: grey, RGB, palette, grey +
 * alpha, RGBA; bit depths 1, 2, 4, 8 and 16; tRNS transparency. Not
 * supported (refused): interlaced (Adam7) images. Transparent pixels are
 * blended over a ground colour, since tiles are drawn opaque. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MESHCORE_PNG_OK = 0,
    MESHCORE_PNG_NOT_PNG,      /* no PNG signature */
    MESHCORE_PNG_DAMAGED,      /* truncated, bad CRC or bad compressed data */
    MESHCORE_PNG_UNSUPPORTED,  /* interlaced or unknown colour type */
    MESHCORE_PNG_WRONG_SIZE,   /* not the width × height asked for */
    MESHCORE_PNG_NO_ROOM,      /* work buffer too small */
} meshcore_png_result_t;

/* Work buffer needed for a width × height image (worst case: RGBA 16 bits). */
#define MESHCORE_PNG_WORK_SIZE(width, height) ((size_t)(height) * ((size_t)(width) * 8U + 1U))

/* Decodes data (a whole .png file) into width × height RGB565 pixels, row by
 * row from the top. work holds the inflated rows (MESHCORE_PNG_WORK_SIZE).
 * ground is the 0xRRGGBB colour under transparent pixels. */
meshcore_png_result_t meshcore_png_decode_rgb565(const uint8_t *data, size_t size, unsigned int width,
                                                 unsigned int height, uint16_t *pixels, uint8_t *work,
                                                 size_t work_size, uint32_t ground);
/* Whether data starts with the PNG signature. */
bool meshcore_png_is_png(const uint8_t *data, size_t size);
/* CRC-32 (PNG, zip), exposed for tests and tools. */
uint32_t meshcore_png_crc32(uint32_t crc, const uint8_t *data, size_t size);
#endif
