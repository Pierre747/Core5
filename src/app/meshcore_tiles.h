#ifndef MESHCORE_TILES_H
#define MESHCORE_TILES_H
/* Map tiles of one basemap (meshcore_basemap.h), read from the microSD card
 * and decoded away from the user interface: the screen asks, a worker
 * thread reads and decodes, the screen polls and draws what is ready.
 *
 * For each tile z/x/y of the selected basemap, in order:
 *   1. its permanent folder (core5/maps/...);
 *   2. its temporary cache, while fresh (meshcore_tile_cache.h);
 *   3. the tiles downloaded in this session, in RAM (meshcore_tile_memory.h),
 *      card or no card;
 *   4. its server: the miss hook tells the downloader, which puts the tile
 *      in RAM, then meshcore_tiles_invalidate reads it from there;
 *   5. a lower zoom of the same basemap, the right quarter enlarged
 *      (bilinear), up to 6 levels: also how zooms beyond the data look;
 *   6. nothing: the map draws its graticule there.
 * Another basemap is never used to fill a hole.
 *
 * Formats, told by the content: PNG (meshcore_png.h), JPEG (decoder given
 * by the UI layer, LVGL's TJpgDec), and the first CORE5 format:
 * 256 × 256 RGB565 little endian, raw (131072 bytes) or after a 12-byte
 * header "C5T1" | width u16 LE = 256 | height u16 LE = 256 | format u8 = 1
 * | 3 bytes 0. A file that does not decode is refused (and removed if it
 * is a cached copy; permanent maps are never removed).
 *
 * The decoded tiles stay in slot_count slots of 128 KiB (PSRAM on the
 * Tab5), least recently drawn out first. Requests the screen no longer
 * needs (fast panning) are dropped before they are read. */
#include "meshcore_basemap.h"
#include "meshcore_clock.h"
#include "meshcore_tile_memory.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_TILE_SIDE 256
#define MESHCORE_TILE_PIXELS (MESHCORE_TILE_SIDE * MESHCORE_TILE_SIDE)
#define MESHCORE_TILE_BYTES (MESHCORE_TILE_PIXELS * 2)
#define MESHCORE_TILE_HEADER 12
#define MESHCORE_TILE_FILE_MAX (384U * 1024U) /* larger files are refused */
#define MESHCORE_TILE_PARENT_LEVELS 6
#define MESHCORE_TILE_GROUND 0x06060B /* under transparent pixels */

typedef enum {
    MESHCORE_TILE_STATE_NONE = 0, /* not asked yet, or no room this frame */
    MESHCORE_TILE_STATE_PENDING,  /* queued or being read */
    MESHCORE_TILE_STATE_READY,
    MESHCORE_TILE_STATE_MISSING,  /* nothing for it, not even a lower zoom */
} meshcore_tile_state_t;

typedef enum {
    MESHCORE_TILE_SOURCE_NONE = 0,
    MESHCORE_TILE_SOURCE_PERMANENT,
    MESHCORE_TILE_SOURCE_CACHE,
    MESHCORE_TILE_SOURCE_PARENT, /* enlarged from a lower zoom */
    MESHCORE_TILE_SOURCE_MEMORY, /* downloaded in this session, kept in RAM */
} meshcore_tile_source_t;

typedef struct {
    meshcore_tile_state_t state;
    meshcore_tile_source_t source;
    meshcore_tile_source_t parent_source; /* for SOURCE_PARENT */
    unsigned int parent_levels;
} meshcore_tile_info_t;

typedef struct {
    unsigned int requests, loaded, from_permanent, from_cache, from_memory, from_parent, missing, corrupt, cancelled,
        expired, removed_corrupt, misses_reported;
} meshcore_tiles_stats_t;

typedef struct meshcore_tiles meshcore_tiles_t;

/* JPEG (or other) decoder: whole file in, 256 × 256 RGB565 out. */
typedef bool (*meshcore_tile_decoder_t)(const uint8_t *data, size_t size, uint16_t *pixels);
/* Current time for the cache limits (meshcore_clock.h). */
typedef meshcore_clock_reading_t (*meshcore_tiles_clock_t)(void *user);
/* Called from the worker when a tile of the view is neither on the card
 * nor in the cache, for the downloader (phase 2). */
typedef void (*meshcore_tiles_miss_t)(void *user, const meshcore_basemap_t *base, unsigned int z, uint32_t x, uint32_t y);

/* threaded: a worker thread reads the tiles; otherwise the caller runs
 * meshcore_tiles_work() (tests, single-threaded builds). NULL when memory
 * is short (slot_count × 128 KiB plus about 1 MiB of buffers). */
meshcore_tiles_t *meshcore_tiles_create(size_t slot_count, bool threaded);
void meshcore_tiles_destroy(meshcore_tiles_t *tiles);

/* Copies the basemap and forgets everything (NULL: none, nothing drawn). */
void meshcore_tiles_set_basemap(meshcore_tiles_t *tiles, const meshcore_basemap_t *base);
void meshcore_tiles_set_clock(meshcore_tiles_t *tiles, meshcore_tiles_clock_t clock, void *user);
void meshcore_tiles_set_decoder(meshcore_tiles_t *tiles, meshcore_tile_decoder_t jpeg);
void meshcore_tiles_set_miss_hook(meshcore_tiles_t *tiles, meshcore_tiles_miss_t hook, void *user);
/* Downloaded tiles in RAM (borrowed; NULL: none). */
void meshcore_tiles_set_memory(meshcore_tiles_t *tiles, meshcore_tile_memory_t *memory);

/* One frame: begin, ask for each tile of the view (centre first), end.
 * get never blocks: the pixels when ready (valid until the next
 * begin_frame), else NULL with the state in info (may be NULL). */
void meshcore_tiles_begin_frame(meshcore_tiles_t *tiles);
const uint16_t *meshcore_tiles_get(meshcore_tiles_t *tiles, unsigned int z, uint32_t x, uint32_t y,
                                   meshcore_tile_info_t *info);
void meshcore_tiles_end_frame(meshcore_tiles_t *tiles);
/* UI thread: takes the finished work; true when the map should be drawn
 * again. */
bool meshcore_tiles_poll(meshcore_tiles_t *tiles);
/* Whether requests are queued or being read. */
bool meshcore_tiles_busy(meshcore_tiles_t *tiles);
/* Runs one queued request in the calling thread; false when none. */
bool meshcore_tiles_work(meshcore_tiles_t *tiles);

/* Tiles found missing are asked again (a download may bring them). */
void meshcore_tiles_forget_missing(meshcore_tiles_t *tiles);
/* The card changed (removed, inserted): forget every tile and miss. */
void meshcore_tiles_forget(meshcore_tiles_t *tiles);
/* A file for z/x/y appeared (download): read it again when asked. */
void meshcore_tiles_invalidate(meshcore_tiles_t *tiles, unsigned int z, uint32_t x, uint32_t y);
/* Changes every time a slot gets new pixels (LVGL image cache). */
uint32_t meshcore_tiles_generation(meshcore_tiles_t *tiles);
void meshcore_tiles_stats(meshcore_tiles_t *tiles, meshcore_tiles_stats_t *stats);

/* Parses one first-format (.bin) tile already in memory. */
bool meshcore_tiles_decode(const uint8_t *data, size_t size, uint16_t pixels[MESHCORE_TILE_PIXELS]);
/* Any supported tile file (PNG, JPEG with a decoder, BIN). */
/* Light tiles turned dark in place (OpenStreetMap sombre, 0.9.4): the
 * lightness inverted on a curve that keeps roads light over a dark ground,
 * text light, colours (water, woods, main roads) dimmed but kept, a violet
 * cast. RGB565. */
void meshcore_tiles_darken(uint16_t *pixels, size_t count);
/* 1.0.11: the DAY theme. Each pixel's lightness turned over, hue and
 * saturation kept (c + 255 - max - min per channel): a dark map becomes a
 * light one with dark roads and text, and night vision, which turns the DAY
 * theme over again, gives back the dark map in red. */
void meshcore_tiles_lighten(uint16_t *pixels, size_t count);
/* Whether the tiles of dark maps (meshcore_basemap_t.dark) are lightened
 * when decoded: set at start with the palette (DAY). */
void meshcore_tiles_set_light_theme(bool light);
bool meshcore_tiles_light_theme(void);
bool meshcore_tiles_decode_any(const uint8_t *data, size_t size, uint16_t *pixels, uint8_t *png_work,
                               size_t png_work_size, meshcore_tile_decoder_t jpeg);
#endif
