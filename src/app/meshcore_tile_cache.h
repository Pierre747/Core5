#ifndef MESHCORE_TILE_CACHE_H
#define MESHCORE_TILE_CACHE_H
/* Temporary tiles (core5/cache/<provider>/<style>/z/x/y.png): kept for the
 * provider's limit (CARTO: 30 days at most) and within a size budget
 * (512 MiB by default), oldest first out. Never used for core5/maps: tiles
 * there are permanent and only the user removes them.
 *
 * The age of a tile is its file time, set when it is written (always with a
 * trusted clock, see meshcore_clock.h). */
#include "meshcore_basemap.h"
#include "meshcore_clock.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_CACHE_DEFAULT_MIB 512U
#define MESHCORE_CACHE_RESERVE_BYTES (32ULL * 1024 * 1024) /* left free on the card */
/* 0.9.53: left free in the Tab5's memory (4 MB in all) for the settings,
 * the history and the keys. With the card's 32 MB reserve, the cache of
 * 0.9.51 and 0.9.52 never kept a single tile there. */
#define MESHCORE_CACHE_RESERVE_SMALL_BYTES (1024ULL * 1024)
/* 0.9.53: a small cache counts what its files really take on a FAT volume:
 * each file rounded up to this, each folder this. */
#define MESHCORE_CACHE_BLOCK_BYTES 4096U

/* Whether a tile written at `written` may still be shown. Strict providers
 * need a trusted clock; a file time in the future (clock set back) only
 * passes when the clock is not trusted and the provider is not strict. */
bool meshcore_tile_cache_fresh(int64_t written, meshcore_clock_reading_t now, unsigned int days, bool strict);

typedef enum {
    MESHCORE_CACHE_STORED = 0,
    MESHCORE_CACHE_NO_FOLDER,  /* the basemap has no cache (or no card) */
    MESHCORE_CACHE_NO_CLOCK,   /* the age could not be proven later */
    MESHCORE_CACHE_FULL,       /* the card would keep less than the reserve */
    MESHCORE_CACHE_ERROR,      /* write failed */
} meshcore_cache_store_t;

/* Keeps a downloaded tile (whole file as received) in the basemap's cache. */
meshcore_cache_store_t meshcore_tile_cache_store(const meshcore_basemap_t *base, unsigned int z, uint32_t x, uint32_t y,
                                                 const uint8_t *data, size_t size, meshcore_clock_reading_t now);

typedef struct {
    uint64_t bytes_before, bytes_after;
    unsigned int files, removed_expired, removed_size, removed_partial;
} meshcore_cache_purge_t;

/* Walks one cache folder: removes interrupted writes (*.part), expired
 * tiles, then the oldest until bytes ≤ 90 % of max_bytes when above it.
 * Without a trusted clock only tiles certainly too old go (lower bound). */
bool meshcore_tile_cache_purge(const char *dir, meshcore_clock_reading_t now, unsigned int days, uint64_t max_bytes,
                               meshcore_cache_purge_t *out);
/* 0.9.53: the same, sizes counted in blocks of block bytes (1: file sizes,
 * as above; MESHCORE_CACHE_BLOCK_BYTES for the Tab5's memory, where a
 * 300-byte tile takes 4 KB and each folder 4 KB). Emptied folders go. */
bool meshcore_tile_cache_purge_blocks(const char *dir, meshcore_clock_reading_t now, unsigned int days,
                                      uint64_t max_bytes, unsigned int block, meshcore_cache_purge_t *out);
/* Bytes used by a cache folder (0 when missing). */
uint64_t meshcore_tile_cache_bytes(const char *dir);
#endif
