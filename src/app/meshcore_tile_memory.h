#ifndef MESHCORE_TILE_MEMORY_H
#define MESHCORE_TILE_MEMORY_H
/* Downloaded tiles kept in RAM (PSRAM on the Tab5), as received (PNG or
 * JPEG), so that a tile is shown as soon as it arrives, with or without a
 * microSD card: the downloader puts, the tile reader (meshcore_tiles.h)
 * reads, after the permanent maps and the card cache.
 *
 * Bounded (bytes and count), least recently read out first; nothing is
 * written anywhere and everything is forgotten at power off or on
 * meshcore_tile_memory_clear. Keyed by basemap id and z/x/y: basemaps never
 * mix. Thread-safe. */
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_TILE_MEMORY_ENTRIES 192
#define MESHCORE_TILE_MEMORY_DEFAULT_BYTES (6U * 1024U * 1024U)

typedef struct {
    unsigned int entries, puts, hits, misses, evictions, refused;
    size_t bytes;
} meshcore_tile_memory_stats_t;

typedef struct {
    char basemap[48];
    uint64_t key; /* z << 40 | x << 20 | y */
    uint8_t *data;
    size_t size;
    uint32_t used;
} meshcore_tile_memory_entry_t;

typedef struct {
    pthread_mutex_t lock;
    bool ready;
    size_t max_bytes;
    uint32_t clock;
    meshcore_tile_memory_entry_t entries[MESHCORE_TILE_MEMORY_ENTRIES];
    meshcore_tile_memory_stats_t stats;
} meshcore_tile_memory_t;

/* Once, before any use; max_bytes 0: the default. */
bool meshcore_tile_memory_init(meshcore_tile_memory_t *memory, size_t max_bytes);
/* Frees every tile; the object stays usable (empty). */
void meshcore_tile_memory_clear(meshcore_tile_memory_t *memory);
/* clear, then the lock goes: only once nobody else uses it. */
void meshcore_tile_memory_deinit(meshcore_tile_memory_t *memory);

/* Copies data (replacing an older copy); false when it cannot fit or no memory. */
bool meshcore_tile_memory_put(meshcore_tile_memory_t *memory, const char *basemap, unsigned int z, uint32_t x,
                              uint32_t y, const uint8_t *data, size_t size);
/* Copies the tile into out; its size, 0 when absent or larger than capacity. */
size_t meshcore_tile_memory_get(meshcore_tile_memory_t *memory, const char *basemap, unsigned int z, uint32_t x,
                                uint32_t y, uint8_t *out, size_t capacity);
bool meshcore_tile_memory_has(meshcore_tile_memory_t *memory, const char *basemap, unsigned int z, uint32_t x,
                              uint32_t y);
void meshcore_tile_memory_remove(meshcore_tile_memory_t *memory, const char *basemap, unsigned int z, uint32_t x,
                                 uint32_t y);
void meshcore_tile_memory_stats(meshcore_tile_memory_t *memory, meshcore_tile_memory_stats_t *stats);

#endif
