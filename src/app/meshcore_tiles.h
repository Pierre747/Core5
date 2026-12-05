#ifndef MESHCORE_TILES_H
#define MESHCORE_TILES_H
/* Offline map tiles, read from the microSD card (or a folder of the host in
 * the simulator) and kept decoded in a small LRU cache.
 *
 * Layout: <root>/<z>/<x>/<y>.bin, slippy-map numbering (meshcore_geo.h).
 * File: 256 × 256 pixels, RGB565 little endian, row by row from the top,
 * either raw (131072 bytes) or after a 12-byte header:
 *   "C5T1" | width u16 LE = 256 | height u16 LE = 256 | format u8 = 1 (RGB565)
 *   | 3 bytes 0
 * tools/maps/ makes them from a dark OpenStreetMap rendering (docs/MAPS.md).
 * Anything else is refused: a damaged file never reaches the display.
 *
 * Reading blocks the caller (stdio): fine in the simulator and for a first
 * firmware; a background loader can come later. Not thread-safe. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_TILE_SIDE 256
#define MESHCORE_TILE_PIXELS (MESHCORE_TILE_SIDE * MESHCORE_TILE_SIDE)
#define MESHCORE_TILE_BYTES (MESHCORE_TILE_PIXELS * 2)
#define MESHCORE_TILE_HEADER 12
#define MESHCORE_TILES_ROOT_SIZE 192

typedef struct {
    uint16_t *pixels;     /* MESHCORE_TILE_PIXELS, owned by the store */
    uint64_t key;         /* z/x/y, packed exactly */
    uint32_t used;        /* last use, larger is newer */
    bool valid;
} meshcore_tile_slot_t;

typedef struct {
    char root[MESHCORE_TILES_ROOT_SIZE];
    meshcore_tile_slot_t *slots;
    size_t slot_count;
    uint32_t clock;
    /* Misses are remembered too, so a missing tile is not looked for at
     * every frame; meshcore_tiles_forget() clears them (card changed). */
    uint64_t missing[64];
    size_t missing_count, missing_next;
    unsigned int loads, failures; /* statistics, for tests */
} meshcore_tiles_t;

/* slot_count tiles of 128 KiB each are allocated (PSRAM on the Tab5);
 * false when root is too long or memory is short. */
bool meshcore_tiles_init(meshcore_tiles_t *tiles, const char *root, size_t slot_count);
void meshcore_tiles_free(meshcore_tiles_t *tiles);
/* Decoded pixels of the tile, NULL if absent or invalid. The pointer stays
 * valid until slot_count other tiles have been asked for. */
const uint16_t *meshcore_tiles_get(meshcore_tiles_t *tiles, unsigned int zoom, uint32_t x, uint32_t y);
/* Whether <root>/<zoom> exists, to know if a card holds that zoom at all. */
bool meshcore_tiles_has_zoom(const meshcore_tiles_t *tiles, unsigned int zoom);
/* Forgets cached tiles and known misses (new card, new files). */
void meshcore_tiles_forget(meshcore_tiles_t *tiles);
/* Parses one tile file already in memory into 65536 pixels. */
bool meshcore_tiles_decode(const uint8_t *data, size_t size, uint16_t pixels[MESHCORE_TILE_PIXELS]);
#endif
