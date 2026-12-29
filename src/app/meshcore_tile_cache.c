#define _POSIX_C_SOURCE 200809L
#include "meshcore_tile_cache.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <utime.h>

#define BUCKETS 64

bool meshcore_tile_cache_fresh(int64_t written, meshcore_clock_reading_t now, unsigned int days, bool strict)
{
    int64_t limit = (int64_t)days * 86400;
    if (!now.trusted && strict)
        return false;
    if (written > now.now + 86400) /* clock set back after writing */
        return !now.trusted && !strict;
    return now.now - written <= limit;
}

meshcore_cache_store_t meshcore_tile_cache_store(const meshcore_basemap_t *b, unsigned int z, uint32_t x, uint32_t y,
                                                 const uint8_t *data, size_t size, meshcore_clock_reading_t now)
{
    char path[MESHCORE_BASEMAP_DIR_SIZE + 48];
    if (b == NULL || b->cache[0] == '\0' || data == NULL || size == 0 ||
        snprintf(path, sizeof(path), "%s/%u/%lu/%lu.%s", b->cache, z, (unsigned long)x, (unsigned long)y,
                 meshcore_tile_format_extension(b->format)) >= (int)sizeof(path))
        return MESHCORE_CACHE_NO_FOLDER;
    if (!now.trusted)
        return MESHCORE_CACHE_NO_CLOCK;
    /* The card root holds the cache folder's file system; ask there, since
     * the folder may not exist yet. */
    char probe[MESHCORE_BASEMAP_DIR_SIZE];
    snprintf(probe, sizeof(probe), "%s", b->cache);
    while (!meshcore_storage_is_dir(probe)) {
        char *slash = strrchr(probe, '/');
        if (slash == NULL || slash == probe)
            return MESHCORE_CACHE_NO_FOLDER;
        *slash = '\0';
    }
    uint64_t reserve = b->small_cache ? MESHCORE_CACHE_RESERVE_SMALL_BYTES : MESHCORE_CACHE_RESERVE_BYTES;
    if (meshcore_storage_free_bytes(probe) < reserve + size)
        return MESHCORE_CACHE_FULL;
    if (!meshcore_storage_write_atomic(path, data, size))
        return MESHCORE_CACHE_ERROR;
    struct utimbuf times = {(time_t)now.now, (time_t)now.now};
    if (utime(path, &times) != 0) { /* without its date, the tile cannot stay */
        remove(path);
        return MESHCORE_CACHE_ERROR;
    }
    return MESHCORE_CACHE_STORED;
}

/* ---- Walking z/x/y ---------------------------------------------------------------- */

typedef struct {
    meshcore_clock_reading_t now;
    int64_t limit;
    bool second_pass;
    unsigned int threshold; /* second pass: remove buckets ≥ this */
    uint64_t block;         /* 0.9.53: sizes rounded up to this (1: as they are) */
    uint64_t bytes, bucket_bytes[BUCKETS];
    meshcore_cache_purge_t *out;
} purge_t;

static unsigned int bucket_of(const purge_t *p, int64_t written)
{
    int64_t age = p->now.now - written;
    if (age <= 0)
        return 0;
    int64_t b = age * BUCKETS / (p->limit > 0 ? p->limit : 1);
    return b >= BUCKETS ? BUCKETS - 1 : (unsigned int)b;
}

static bool ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcmp(s + a - b, suffix) == 0;
}

static uint64_t taken(const purge_t *p, uint64_t size)
{
    return p->block <= 1 ? size : (size + p->block - 1) / p->block * p->block;
}

static void visit(purge_t *p, const char *path, const struct stat *st, const char *name)
{
    if (ends_with(name, ".part")) {
        if (!p->second_pass && remove(path) == 0)
            p->out->removed_partial++;
        return;
    }
    int64_t written = (int64_t)st->st_mtime;
    /* Certainly too old: with a lower bound, the real age is even larger. */
    bool expired = p->now.now - written > p->limit;
    if (!p->second_pass) {
        if (expired && remove(path) == 0) {
            p->out->removed_expired++;
            return;
        }
        p->bytes += taken(p, (uint64_t)st->st_size);
        p->bucket_bytes[bucket_of(p, written)] += taken(p, (uint64_t)st->st_size);
        p->out->files++;
    } else if (bucket_of(p, written) >= p->threshold && remove(path) == 0) {
        p->out->removed_size++;
        p->bytes -= taken(p, (uint64_t)st->st_size);
    }
}

static void walk(purge_t *p, const char *dir, int depth)
{
    DIR *d = opendir(dir);
    if (d == NULL)
        return;
    struct dirent *e;
    char path[MESHCORE_BASEMAP_DIR_SIZE + 64];
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path))
            continue;
        struct stat st;
        if (stat(path, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 3)
                walk(p, path, depth + 1);
            /* 0.9.53: a folder takes a block of its own; once emptied by
             * the second pass, it goes (rmdir fails on a folder in use). */
            if (p->block > 1 && !p->second_pass)
                p->bytes += p->block;
            else if (p->second_pass && rmdir(path) == 0 && p->block > 1)
                p->bytes -= p->block;
        } else if (S_ISREG(st.st_mode)) {
            visit(p, path, &st, e->d_name);
        }
    }
    closedir(d);
}

bool meshcore_tile_cache_purge(const char *dir, meshcore_clock_reading_t now, unsigned int days, uint64_t max_bytes,
                               meshcore_cache_purge_t *out)
{
    return meshcore_tile_cache_purge_blocks(dir, now, days, max_bytes, 1U, out);
}

bool meshcore_tile_cache_purge_blocks(const char *dir, meshcore_clock_reading_t now, unsigned int days,
                                      uint64_t max_bytes, unsigned int block, meshcore_cache_purge_t *out)
{
    meshcore_cache_purge_t ignored;
    if (out == NULL)
        out = &ignored;
    memset(out, 0, sizeof(*out));
    if (dir == NULL || dir[0] == '\0' || !meshcore_storage_is_dir(dir))
        return false;
    purge_t p;
    memset(&p, 0, sizeof(p));
    p.now = now;
    p.limit = (int64_t)days * 86400;
    p.block = block > 1 ? block : 1;
    p.out = out;
    walk(&p, dir, 0);
    out->bytes_before = p.bytes;
    if (p.bytes > max_bytes) {
        uint64_t target = max_bytes / 10U * 9U, kept = p.bytes;
        unsigned int threshold = BUCKETS;
        while (threshold > 0 && kept > target) {
            --threshold;
            kept -= p.bucket_bytes[threshold];
        }
        p.second_pass = true;
        p.threshold = threshold;
        walk(&p, dir, 0);
    }
    out->bytes_after = p.bytes;
    return true;
}

static void sum(const char *dir, int depth, uint64_t *total)
{
    DIR *d = opendir(dir);
    if (d == NULL)
        return;
    struct dirent *e;
    char path[MESHCORE_BASEMAP_DIR_SIZE + 64];
    while ((e = readdir(d)) != NULL) {
        struct stat st;
        if (e->d_name[0] == '.' || snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path) ||
            stat(path, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode) && depth < 4)
            sum(path, depth + 1, total);
        else if (S_ISREG(st.st_mode))
            *total += (uint64_t)st.st_size;
    }
    closedir(d);
}

uint64_t meshcore_tile_cache_bytes(const char *dir)
{
    uint64_t total = 0;
    if (dir != NULL && dir[0] != '\0')
        sum(dir, 0, &total);
    return total;
}
