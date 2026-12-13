#include "meshcore_tile_memory.h"
#include <stdlib.h>
#include <string.h>

#ifndef MESHCORE_TILES_ALLOC /* the firmware routes it to PSRAM */
#define MESHCORE_TILES_ALLOC(size) malloc(size)
#define MESHCORE_TILES_FREE(pointer) free(pointer)
#endif

static uint64_t pack(unsigned int z, uint32_t x, uint32_t y)
{
    return ((uint64_t)z << 40) | ((uint64_t)(x & 0xFFFFF) << 20) | (uint64_t)(y & 0xFFFFF);
}

static void drop(meshcore_tile_memory_t *m, meshcore_tile_memory_entry_t *e)
{
    if (e->data != NULL) {
        MESHCORE_TILES_FREE(e->data);
        m->stats.bytes -= e->size;
        --m->stats.entries;
    }
    memset(e, 0, sizeof(*e));
}

static meshcore_tile_memory_entry_t *find(meshcore_tile_memory_t *m, const char *basemap, uint64_t key)
{
    for (size_t i = 0; i < MESHCORE_TILE_MEMORY_ENTRIES; ++i) {
        meshcore_tile_memory_entry_t *e = &m->entries[i];
        if (e->data != NULL && e->key == key && strcmp(e->basemap, basemap) == 0)
            return e;
    }
    return NULL;
}

bool meshcore_tile_memory_init(meshcore_tile_memory_t *m, size_t max_bytes)
{
    if (m == NULL)
        return false;
    memset(m, 0, sizeof(*m));
    if (pthread_mutex_init(&m->lock, NULL) != 0)
        return false;
    m->max_bytes = max_bytes ? max_bytes : MESHCORE_TILE_MEMORY_DEFAULT_BYTES;
    m->ready = true;
    return true;
}

void meshcore_tile_memory_clear(meshcore_tile_memory_t *m)
{
    if (m == NULL || !m->ready)
        return;
    pthread_mutex_lock(&m->lock);
    for (size_t i = 0; i < MESHCORE_TILE_MEMORY_ENTRIES; ++i)
        drop(m, &m->entries[i]);
    pthread_mutex_unlock(&m->lock);
}

void meshcore_tile_memory_deinit(meshcore_tile_memory_t *m)
{
    if (m == NULL || !m->ready)
        return;
    meshcore_tile_memory_clear(m);
    m->ready = false;
    pthread_mutex_destroy(&m->lock);
}

bool meshcore_tile_memory_put(meshcore_tile_memory_t *m, const char *basemap, unsigned int z, uint32_t x, uint32_t y,
                              const uint8_t *data, size_t size)
{
    if (m == NULL || !m->ready || basemap == NULL || data == NULL || size == 0 || strlen(basemap) >= 48)
        return false;
    uint64_t key = pack(z, x, y);
    pthread_mutex_lock(&m->lock);
    if (size > m->max_bytes) {
        ++m->stats.refused;
        pthread_mutex_unlock(&m->lock);
        return false;
    }
    meshcore_tile_memory_entry_t *old = find(m, basemap, key);
    if (old != NULL)
        drop(m, old);
    /* Room: the least recently read go first, until it fits. */
    meshcore_tile_memory_entry_t *slot = NULL;
    for (;;) {
        meshcore_tile_memory_entry_t *empty = NULL, *oldest = NULL;
        for (size_t i = 0; i < MESHCORE_TILE_MEMORY_ENTRIES; ++i) {
            meshcore_tile_memory_entry_t *e = &m->entries[i];
            if (e->data == NULL) {
                if (empty == NULL)
                    empty = e;
            } else if (oldest == NULL || e->used < oldest->used) {
                oldest = e;
            }
        }
        if (empty != NULL && m->stats.bytes + size <= m->max_bytes) {
            slot = empty;
            break;
        }
        if (oldest == NULL)
            break;
        drop(m, oldest);
        ++m->stats.evictions;
    }
    uint8_t *copy = slot != NULL ? MESHCORE_TILES_ALLOC(size) : NULL;
    if (copy == NULL) {
        ++m->stats.refused;
        pthread_mutex_unlock(&m->lock);
        return false;
    }
    memcpy(copy, data, size);
    memcpy(slot->basemap, basemap, strlen(basemap) + 1);
    slot->key = key;
    slot->data = copy;
    slot->size = size;
    slot->used = ++m->clock;
    m->stats.bytes += size;
    ++m->stats.entries;
    ++m->stats.puts;
    pthread_mutex_unlock(&m->lock);
    return true;
}

size_t meshcore_tile_memory_get(meshcore_tile_memory_t *m, const char *basemap, unsigned int z, uint32_t x,
                                uint32_t y, uint8_t *out, size_t capacity)
{
    if (m == NULL || !m->ready || basemap == NULL || out == NULL)
        return 0;
    pthread_mutex_lock(&m->lock);
    meshcore_tile_memory_entry_t *e = find(m, basemap, pack(z, x, y));
    size_t n = 0;
    if (e != NULL && e->size <= capacity) {
        memcpy(out, e->data, e->size);
        n = e->size;
        e->used = ++m->clock;
        ++m->stats.hits;
    } else {
        ++m->stats.misses;
    }
    pthread_mutex_unlock(&m->lock);
    return n;
}

bool meshcore_tile_memory_has(meshcore_tile_memory_t *m, const char *basemap, unsigned int z, uint32_t x, uint32_t y)
{
    if (m == NULL || !m->ready || basemap == NULL)
        return false;
    pthread_mutex_lock(&m->lock);
    bool found = find(m, basemap, pack(z, x, y)) != NULL;
    pthread_mutex_unlock(&m->lock);
    return found;
}

void meshcore_tile_memory_remove(meshcore_tile_memory_t *m, const char *basemap, unsigned int z, uint32_t x,
                                 uint32_t y)
{
    if (m == NULL || !m->ready || basemap == NULL)
        return;
    pthread_mutex_lock(&m->lock);
    meshcore_tile_memory_entry_t *e = find(m, basemap, pack(z, x, y));
    if (e != NULL)
        drop(m, e);
    pthread_mutex_unlock(&m->lock);
}

void meshcore_tile_memory_stats(meshcore_tile_memory_t *m, meshcore_tile_memory_stats_t *out)
{
    if (out == NULL)
        return;
    memset(out, 0, sizeof(*out));
    if (m == NULL || !m->ready)
        return;
    pthread_mutex_lock(&m->lock);
    *out = m->stats;
    pthread_mutex_unlock(&m->lock);
}
