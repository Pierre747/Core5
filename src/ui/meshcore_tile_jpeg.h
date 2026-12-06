#ifndef MESHCORE_TILE_JPEG_H
#define MESHCORE_TILE_JPEG_H
/* JPEG map tiles (baseline, 256 × 256) through LVGL's TJpgDec, for
 * meshcore_tiles_set_decoder(). Thread-safe: no heap, no global state;
 * needs about 5 KiB of stack in the calling thread. Progressive JPEG is
 * refused (TJpgDec decodes baseline only). */
#include "app/meshcore_tiles.h"

bool meshcore_tile_jpeg_decode(const uint8_t *data, size_t size, uint16_t *pixels);
#endif
