#define _POSIX_C_SOURCE 200809L
#include "meshcore_tiles.h"
#include "meshcore_png.h"
#include "meshcore_storage.h"
#include "meshcore_tile_cache.h"
#include "meshcore_trace.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#ifndef MESHCORE_TILES_ALLOC /* the firmware routes it to PSRAM */
#define MESHCORE_TILES_ALLOC(size) malloc(size)
#define MESHCORE_TILES_FREE(pointer) free(pointer)
#endif

#define MISSING_KEYS 128
#define PNG_WORK MESHCORE_PNG_WORK_SIZE(MESHCORE_TILE_SIDE, MESHCORE_TILE_SIDE)

typedef enum { SLOT_EMPTY = 0, SLOT_QUEUED, SLOT_LOADING, SLOT_DONE, SLOT_READY } slot_state_t;

typedef struct {
    uint16_t *pixels;
    uint64_t key;
    uint32_t serial; /* basemap serial when asked: older results are dropped */
    slot_state_t state;
    bool stale; /* invalidated while being read: read again */
    meshcore_tile_source_t source, parent_source;
    unsigned int levels;
    uint32_t used, frame, queued_at;
} slot_t;

struct meshcore_tiles {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pthread_t thread;
    bool threaded, running;
    /* Shared, under lock. */
    meshcore_basemap_t base;
    bool has_base;
    uint32_t serial, frame, clock, order, generation;
    slot_t *slots;
    size_t slot_count;
    uint64_t missing[MISSING_KEYS];
    size_t missing_count, missing_next;
    bool changed;
    meshcore_tiles_stats_t stats;
    meshcore_tiles_clock_t clock_cb;
    void *clock_user;
    meshcore_tile_decoder_t jpeg;
    meshcore_tiles_miss_t miss_cb;
    void *miss_user;
    meshcore_tile_memory_t *memory;
    /* Worker only. */
    uint8_t *file, *png_work;
    uint16_t *parent;
    uint64_t parent_key;
    uint32_t parent_serial;
    bool parent_valid;      /* worker only */
    bool parent_stale;      /* under lock: set by invalidate */
    meshcore_tile_source_t parent_from;
};

static uint64_t pack(unsigned int z, uint32_t x, uint32_t y)
{
    return ((uint64_t)z << 40) | ((uint64_t)x << 20) | (uint64_t)y;
}

static void unpack(uint64_t key, unsigned int *z, uint32_t *x, uint32_t *y)
{
    *z = (unsigned int)(key >> 40);
    *x = (uint32_t)((key >> 20) & 0xFFFFF);
    *y = (uint32_t)(key & 0xFFFFF);
}

/* ---- Decoding ------------------------------------------------------------------- */

bool meshcore_tiles_decode(const uint8_t *data, size_t size, uint16_t pixels[MESHCORE_TILE_PIXELS])
{
    if (data == NULL || pixels == NULL)
        return false;
    const uint8_t *body = data;
    if (size == MESHCORE_TILE_HEADER + MESHCORE_TILE_BYTES) {
        static const uint8_t expected[MESHCORE_TILE_HEADER] = {'C', '5', 'T', '1', 0x00, 0x01, 0x00, 0x01, 1, 0, 0, 0};
        if (memcmp(data, expected, sizeof(expected)) != 0)
            return false;
        body = data + MESHCORE_TILE_HEADER;
    } else if (size != MESHCORE_TILE_BYTES) {
        return false;
    }
    for (size_t i = 0; i < MESHCORE_TILE_PIXELS; ++i)
        pixels[i] = (uint16_t)(body[2 * i] | (body[2 * i + 1] << 8));
    return true;
}

/* Lightness 0..255 -> lightness: dark text becomes light, the light ground
 * dark, the white roads light again above it (OSM's land is about 239,
 * its roads 255). */
static const uint8_t dark_curve[][2] = {{0, 228}, {80, 185}, {150, 95}, {200, 58}, {235, 30}, {246, 24}, {252, 70},
                                        {255, 120}};

static int dark_level(int y)
{
    for (size_t i = 1; i < sizeof(dark_curve) / sizeof(dark_curve[0]); ++i)
        if (y <= dark_curve[i][0]) {
            int x0 = dark_curve[i - 1][0], y0 = dark_curve[i - 1][1], x1 = dark_curve[i][0], y1 = dark_curve[i][1];
            return y0 + (y1 - y0) * (y - x0) / (x1 - x0);
        }
    return dark_curve[sizeof(dark_curve) / sizeof(dark_curve[0]) - 1][1];
}

static int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static bool light_theme;
void meshcore_tiles_set_light_theme(bool light) { light_theme = light; }
bool meshcore_tiles_light_theme(void) { return light_theme; }

void meshcore_tiles_lighten(uint16_t *pixels, size_t count)
{
    for (size_t i = 0; pixels != NULL && i < count; ++i) {
        uint16_t p = pixels[i];
        int r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
        r = (r << 3) | (r >> 2);
        g = (g << 2) | (g >> 4);
        b = (b << 3) | (b >> 2);
        int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
        int shift = 255 - mx - mn;
        r = clamp255(r + shift);
        g = clamp255(g + shift);
        b = clamp255(b + shift);
        pixels[i] = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
    }
}

void meshcore_tiles_darken(uint16_t *pixels, size_t count)
{
    static uint8_t level[256];
    static bool ready;
    if (!ready) { /* the same table whoever builds it first: no lock needed */
        for (int y = 0; y < 256; ++y)
            level[y] = (uint8_t)dark_level(y);
        ready = true;
    }
    for (size_t i = 0; pixels != NULL && i < count; ++i) {
        uint16_t p = pixels[i];
        int r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
        r = (r << 3) | (r >> 2);
        g = (g << 2) | (g >> 4);
        b = (b << 3) | (b >> 2);
        int y = (77 * r + 150 * g + 29 * b) >> 8, base = level[y];
        /* Colour kept at 55 %, then the violet cast of CORE5. */
        int ro = base + ((r - y) * 141 >> 8), go = base + ((g - y) * 141 >> 8), bo = base + ((b - y) * 141 >> 8);
        ro = clamp255((ro * 243 >> 8) + 6);
        go = clamp255((go * 230 >> 8) + 3);
        bo = clamp255(bo + 14);
        pixels[i] = (uint16_t)(((ro >> 3) << 11) | ((go >> 2) << 5) | (bo >> 3));
    }
}

bool meshcore_tiles_decode_any(const uint8_t *data, size_t size, uint16_t *pixels, uint8_t *png_work,
                               size_t png_work_size, meshcore_tile_decoder_t jpeg)
{
    if (data == NULL || pixels == NULL)
        return false;
    if (meshcore_png_is_png(data, size))
        return meshcore_png_decode_rgb565(data, size, MESHCORE_TILE_SIDE, MESHCORE_TILE_SIDE, pixels, png_work,
                                          png_work_size, MESHCORE_TILE_GROUND) == MESHCORE_PNG_OK;
    if (size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF)
        return jpeg != NULL && jpeg(data, size, pixels);
    return meshcore_tiles_decode(data, size, pixels);
}

/* ---- Creation ------------------------------------------------------------------- */

static void *worker(void *arg);

meshcore_tiles_t *meshcore_tiles_create(size_t slot_count, bool threaded)
{
    if (slot_count == 0 || slot_count > 256)
        return NULL;
    meshcore_tiles_t *t = calloc(1, sizeof(*t));
    if (t == NULL)
        return NULL;
    t->slots = calloc(slot_count, sizeof(*t->slots));
    t->file = MESHCORE_TILES_ALLOC(MESHCORE_TILE_FILE_MAX);
    t->png_work = MESHCORE_TILES_ALLOC(PNG_WORK);
    t->parent = MESHCORE_TILES_ALLOC(MESHCORE_TILE_BYTES);
    bool ok = t->slots != NULL && t->file != NULL && t->png_work != NULL && t->parent != NULL;
    for (size_t i = 0; ok && i < slot_count; ++i) {
        t->slots[i].pixels = MESHCORE_TILES_ALLOC(MESHCORE_TILE_BYTES);
        ok = t->slots[i].pixels != NULL;
        t->slot_count = i + 1;
    }
    bool locked = ok && pthread_mutex_init(&t->lock, NULL) == 0;
    bool cond = locked && pthread_cond_init(&t->wake, NULL) == 0;
    t->running = true;
    t->threaded = threaded;
    if (cond && threaded && pthread_create(&t->thread, NULL, worker, t) != 0)
        t->threaded = false, cond = false;
    if (!cond) {
        if (locked)
            pthread_mutex_destroy(&t->lock);
        for (size_t i = 0; t->slots != NULL && i < t->slot_count; ++i)
            MESHCORE_TILES_FREE(t->slots[i].pixels);
        free(t->slots);
        MESHCORE_TILES_FREE(t->file);
        MESHCORE_TILES_FREE(t->png_work);
        MESHCORE_TILES_FREE(t->parent);
        free(t);
        return NULL;
    }
    return t;
}

void meshcore_tiles_destroy(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->running = false;
    pthread_cond_broadcast(&t->wake);
    pthread_mutex_unlock(&t->lock);
    if (t->threaded)
        pthread_join(t->thread, NULL);
    pthread_cond_destroy(&t->wake);
    pthread_mutex_destroy(&t->lock);
    for (size_t i = 0; i < t->slot_count; ++i)
        MESHCORE_TILES_FREE(t->slots[i].pixels);
    free(t->slots);
    MESHCORE_TILES_FREE(t->file);
    MESHCORE_TILES_FREE(t->png_work);
    MESHCORE_TILES_FREE(t->parent);
    free(t);
}

/* Under lock: drop everything (queued work is dropped, work being read is
 * dropped when it comes back: its serial is old). */
static void reset_locked(meshcore_tiles_t *t)
{
    ++t->serial;
    for (size_t i = 0; i < t->slot_count; ++i)
        if (t->slots[i].state != SLOT_LOADING)
            t->slots[i].state = SLOT_EMPTY;
    t->missing_count = t->missing_next = 0;
    t->changed = true;
}

void meshcore_tiles_set_basemap(meshcore_tiles_t *t, const meshcore_basemap_t *base)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->has_base = base != NULL && base->usable;
    if (t->has_base)
        t->base = *base;
    reset_locked(t);
    pthread_mutex_unlock(&t->lock);
}

void meshcore_tiles_set_clock(meshcore_tiles_t *t, meshcore_tiles_clock_t clock, void *user)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->clock_cb = clock;
    t->clock_user = user;
    pthread_mutex_unlock(&t->lock);
}

void meshcore_tiles_set_decoder(meshcore_tiles_t *t, meshcore_tile_decoder_t jpeg)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->jpeg = jpeg;
    pthread_mutex_unlock(&t->lock);
}

void meshcore_tiles_set_miss_hook(meshcore_tiles_t *t, meshcore_tiles_miss_t hook, void *user)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->miss_cb = hook;
    t->miss_user = user;
    pthread_mutex_unlock(&t->lock);
}

void meshcore_tiles_set_memory(meshcore_tiles_t *t, meshcore_tile_memory_t *memory)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->memory = memory;
    pthread_mutex_unlock(&t->lock);
}

void meshcore_tiles_forget(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    reset_locked(t);
    pthread_mutex_unlock(&t->lock);
}

void meshcore_tiles_forget_missing(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    t->missing_count = t->missing_next = 0;
    pthread_mutex_unlock(&t->lock);
}

static bool missing_locked(const meshcore_tiles_t *t, uint64_t key)
{
    for (size_t i = 0; i < t->missing_count; ++i)
        if (t->missing[i] == key)
            return true;
    return false;
}

void meshcore_tiles_invalidate(meshcore_tiles_t *t, unsigned int z, uint32_t x, uint32_t y)
{
    if (t == NULL)
        return;
    uint64_t key = pack(z, x, y);
    pthread_mutex_lock(&t->lock);
    for (size_t i = 0; i < t->missing_count; ++i)
        if (t->missing[i] == key)
            t->missing[i] = UINT64_MAX; /* never a real key */
    /* The tile, and children drawn from it as a parent, come again. */
    for (size_t i = 0; i < t->slot_count; ++i) {
        slot_t *s = &t->slots[i];
        unsigned int sz;
        uint32_t sx, sy;
        unpack(s->key, &sz, &sx, &sy);
        bool child = sz > z && sz - z <= MESHCORE_TILE_PARENT_LEVELS && (sx >> (sz - z)) == x && (sy >> (sz - z)) == y;
        bool concerned = s->key == key || child;
        /* A tile read before the download finished (an enlarged lower zoom
         * most often) is read again, whatever stage it is at. */
        if ((s->state == SLOT_READY || s->state == SLOT_DONE) &&
            (s->key == key || (child && s->source == MESHCORE_TILE_SOURCE_PARENT)))
            s->state = SLOT_EMPTY;
        else if (s->state == SLOT_LOADING && concerned)
            s->stale = true;
    }
    for (size_t i = 0; i < t->missing_count; ++i) { /* children that had nothing */
        unsigned int mz;
        uint32_t mx, my;
        if (t->missing[i] == UINT64_MAX)
            continue;
        unpack(t->missing[i], &mz, &mx, &my);
        if (mz > z && mz - z <= MESHCORE_TILE_PARENT_LEVELS && (mx >> (mz - z)) == x && (my >> (mz - z)) == y)
            t->missing[i] = UINT64_MAX;
    }
    t->parent_stale = true;
    t->changed = true;
    pthread_mutex_unlock(&t->lock);
}

/* ---- Frames (UI thread) ----------------------------------------------------------- */

void meshcore_tiles_begin_frame(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    ++t->frame;
    pthread_mutex_unlock(&t->lock);
}

static void info_of(const slot_t *s, meshcore_tile_info_t *info, meshcore_tile_state_t state)
{
    if (info == NULL)
        return;
    memset(info, 0, sizeof(*info));
    info->state = state;
    if (s != NULL && state == MESHCORE_TILE_STATE_READY) {
        info->source = s->source;
        info->parent_source = s->parent_source;
        info->parent_levels = s->levels;
    }
}

const uint16_t *meshcore_tiles_get(meshcore_tiles_t *t, unsigned int z, uint32_t x, uint32_t y,
                                   meshcore_tile_info_t *info)
{
    info_of(NULL, info, MESHCORE_TILE_STATE_NONE);
    if (t == NULL || z > MESHCORE_BASEMAP_MAX_ZOOM)
        return NULL;
    uint32_t n = 1U << z;
    if (x >= n || y >= n)
        return NULL;
    uint64_t key = pack(z, x, y);
    const uint16_t *found = NULL;
    pthread_mutex_lock(&t->lock);
    if (!t->has_base) {
        pthread_mutex_unlock(&t->lock);
        return NULL;
    }
    slot_t *victim = NULL;
    for (size_t i = 0; i < t->slot_count; ++i) {
        slot_t *s = &t->slots[i];
        if (s->key == key && s->serial == t->serial && s->state != SLOT_EMPTY) {
            s->frame = t->frame;
            if (s->state == SLOT_READY) {
                s->used = ++t->clock;
                info_of(s, info, MESHCORE_TILE_STATE_READY);
                found = s->pixels;
            } else {
                info_of(s, info, MESHCORE_TILE_STATE_PENDING);
            }
            pthread_mutex_unlock(&t->lock);
            return found;
        }
        /* Room: an empty slot, else the least recently drawn tile that is
         * not part of this frame. */
        if (s->state == SLOT_EMPTY) {
            if (victim == NULL || victim->state != SLOT_EMPTY)
                victim = s;
        } else if (s->state == SLOT_READY && s->frame != t->frame &&
                   (victim == NULL || (victim->state != SLOT_EMPTY && s->used < victim->used))) {
            victim = s;
        }
    }
    if (missing_locked(t, key)) {
        info_of(NULL, info, MESHCORE_TILE_STATE_MISSING);
    } else if (victim != NULL) {
        victim->key = key;
        victim->serial = t->serial;
        victim->state = SLOT_QUEUED;
        victim->frame = t->frame;
        victim->queued_at = ++t->order;
        ++t->stats.requests;
        info_of(NULL, info, MESHCORE_TILE_STATE_PENDING);
        pthread_cond_signal(&t->wake);
    }
    pthread_mutex_unlock(&t->lock);
    return NULL;
}

void meshcore_tiles_end_frame(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    for (size_t i = 0; i < t->slot_count; ++i)
        if (t->slots[i].state == SLOT_QUEUED && t->slots[i].frame != t->frame) {
            t->slots[i].state = SLOT_EMPTY; /* scrolled away before being read */
            ++t->stats.cancelled;
        }
    pthread_mutex_unlock(&t->lock);
}

bool meshcore_tiles_poll(meshcore_tiles_t *t)
{
    if (t == NULL)
        return false;
    pthread_mutex_lock(&t->lock);
    bool changed = t->changed;
    for (size_t i = 0; i < t->slot_count; ++i)
        if (t->slots[i].state == SLOT_DONE) {
            t->slots[i].state = SLOT_READY;
            t->slots[i].used = ++t->clock;
            changed = true;
        }
    if (changed)
        ++t->generation;
    t->changed = false;
    pthread_mutex_unlock(&t->lock);
    return changed;
}

bool meshcore_tiles_busy(meshcore_tiles_t *t)
{
    bool busy = false;
    if (t == NULL)
        return false;
    pthread_mutex_lock(&t->lock);
    for (size_t i = 0; i < t->slot_count && !busy; ++i)
        busy = t->slots[i].state == SLOT_QUEUED || t->slots[i].state == SLOT_LOADING;
    pthread_mutex_unlock(&t->lock);
    return busy;
}

uint32_t meshcore_tiles_generation(meshcore_tiles_t *t)
{
    if (t == NULL)
        return 0;
    pthread_mutex_lock(&t->lock);
    uint32_t g = t->generation;
    pthread_mutex_unlock(&t->lock);
    return g;
}

void meshcore_tiles_stats(meshcore_tiles_t *t, meshcore_tiles_stats_t *out)
{
    if (t == NULL || out == NULL)
        return;
    pthread_mutex_lock(&t->lock);
    *out = t->stats;
    pthread_mutex_unlock(&t->lock);
}

/* ---- Work (worker thread) ---------------------------------------------------------- */

typedef struct {
    meshcore_basemap_t base;
    meshcore_tile_decoder_t jpeg;
    meshcore_clock_reading_t now;
    bool has_clock;
    meshcore_tile_memory_t *memory;
    unsigned int corrupt, expired, removed;
} job_t;

/* A tile read for job: decoded, and made dark when its basemap asks. */
static bool decode_for(meshcore_tiles_t *t, const job_t *job, size_t size, uint16_t *pixels)
{
    if (!meshcore_tiles_decode_any(t->file, size, pixels, t->png_work, PNG_WORK, job->jpeg))
        return false;
    if (job->base.darken)
        meshcore_tiles_darken(pixels, MESHCORE_TILE_PIXELS);
    if (light_theme && job->base.dark) /* 1.0.11: the DAY theme */
        meshcore_tiles_lighten(pixels, MESHCORE_TILE_PIXELS);
    return true;
}

static void count(meshcore_tiles_t *t, unsigned int *field, unsigned int n)
{
    if (n == 0)
        return;
    pthread_mutex_lock(&t->lock);
    *field += n;
    pthread_mutex_unlock(&t->lock);
}

static bool in_bounds(const meshcore_basemap_t *b, unsigned int z, uint32_t x, uint32_t y)
{
    if (!b->has_bounds)
        return true;
    double n = (double)(1U << z);
    /* Tile edges in degrees; Web Mercator latitude of a row. */
    double west = x / n * 360.0 - 180.0, east = (x + 1) / n * 360.0 - 180.0;
    double north_y = 3.14159265358979323846 * (1.0 - 2.0 * y / n), south_y = 3.14159265358979323846 * (1.0 - 2.0 * (y + 1) / n);
    double north = 57.29577951308232 * atan(sinh(north_y)), south = 57.29577951308232 * atan(sinh(south_y));
    return east >= b->west && west <= b->east && north >= b->south && south <= b->north;
}

/* One folder (permanent or cache) for z/x/y; pixels on success. */
static bool from_folder(meshcore_tiles_t *t, job_t *job, const char *dir, bool cache, unsigned int z, uint32_t x,
                        uint32_t y, uint16_t *pixels)
{
    if (dir[0] == '\0')
        return false;
    char path[MESHCORE_BASEMAP_DIR_SIZE + 48];
    const char *ext = meshcore_tile_format_extension(job->base.format);
    if (snprintf(path, sizeof(path), "%s/%u/%lu/%lu.%s", dir, z, (unsigned long)x, (unsigned long)y, ext) >=
        (int)sizeof(path))
        return false;
    struct stat st;
    if (stat(path, &st) != 0 && job->base.format == MESHCORE_TILE_FORMAT_JPEG) {
        /* "jpeg" is as common as "jpg" in tools. */
        snprintf(path, sizeof(path), "%s/%u/%lu/%lu.jpeg", dir, z, (unsigned long)x, (unsigned long)y);
        if (stat(path, &st) != 0)
            return false;
    } else if (stat(path, &st) != 0) {
        return false;
    }
    if (!S_ISREG(st.st_mode))
        return false;
    if (cache) {
        meshcore_clock_reading_t now = job->has_clock ? job->now : (meshcore_clock_reading_t){(int64_t)time(NULL), true};
        if (!meshcore_tile_cache_fresh((int64_t)st.st_mtime, now, job->base.cache_days, job->base.cache_strict)) {
            ++job->expired;
            meshcore_trace("cache", "%u/%lu/%lu: microSD copy expired", z, (unsigned long)x, (unsigned long)y);
            /* Proven too old: the provider's limit says it goes now. */
            if (now.trusted && now.now - (int64_t)st.st_mtime > (int64_t)job->base.cache_days * 86400 &&
                remove(path) == 0)
                ++job->removed;
            return false;
        }
    }
    size_t size = 0;
    if (!meshcore_storage_read(path, t->file, MESHCORE_TILE_FILE_MAX, &size) ||
        !decode_for(t, job, size, pixels)) {
        ++job->corrupt;
        meshcore_trace(cache ? "cache" : "tiles", "%u/%lu/%lu: unreadable file (%zu B)%s", z, (unsigned long)x,
                       (unsigned long)y, size, cache ? ", erased" : "");
        if (cache && remove(path) == 0) /* a cached copy comes again from the server */
            ++job->removed;
        return false;
    }
    if (cache)
        meshcore_trace("cache", "%u/%lu/%lu: read from the microSD (%zu B)", z, (unsigned long)x, (unsigned long)y, size);
    return true;
}

/* Downloaded in this session, kept in RAM: shown with or without a card. */
static bool from_memory(meshcore_tiles_t *t, job_t *job, unsigned int z, uint32_t x, uint32_t y, uint16_t *pixels)
{
    size_t size = meshcore_tile_memory_get(job->memory, job->base.id, z, x, y, t->file, MESHCORE_TILE_FILE_MAX);
    if (size == 0)
        return false;
    if (!decode_for(t, job, size, pixels)) {
        char what[64];
        meshcore_trace_describe_image(t->file, size, what, sizeof(what));
        meshcore_trace("tiles", "%u/%lu/%lu: unreadable copy in memory (%s), forgotten", z, (unsigned long)x,
                       (unsigned long)y, what);
        meshcore_tile_memory_remove(job->memory, job->base.id, z, x, y);
        ++job->corrupt;
        return false;
    }
    return true;
}

static bool exact(meshcore_tiles_t *t, job_t *job, unsigned int z, uint32_t x, uint32_t y, uint16_t *pixels,
                  meshcore_tile_source_t *source)
{
    if (z < job->base.min_zoom || z > job->base.max_zoom || !in_bounds(&job->base, z, x, y))
        return false;
    if (from_folder(t, job, job->base.permanent, false, z, x, y, pixels)) {
        *source = MESHCORE_TILE_SOURCE_PERMANENT;
        return true;
    }
    if (from_folder(t, job, job->base.cache, true, z, x, y, pixels)) {
        *source = MESHCORE_TILE_SOURCE_CACHE;
        return true;
    }
    if (from_memory(t, job, z, x, y, pixels)) {
        *source = MESHCORE_TILE_SOURCE_MEMORY;
        return true;
    }
    return false;
}

static uint16_t mix(uint16_t a, uint16_t b, unsigned int w) /* w: 0..256, weight of b */
{
    unsigned int r = ((a >> 11) * (256 - w) + (b >> 11) * w) >> 8;
    unsigned int g = (((a >> 5) & 63) * (256 - w) + ((b >> 5) & 63) * w) >> 8;
    unsigned int bl = ((a & 31) * (256 - w) + (b & 31) * w) >> 8;
    return (uint16_t)(r << 11 | g << 5 | bl);
}

/* The quarter (1/2^k) of parent under x, y, enlarged to a whole tile. */
static void enlarge(const uint16_t *parent, unsigned int k, uint32_t x, uint32_t y, uint16_t *out)
{
    unsigned int side = MESHCORE_TILE_SIDE >> k, mask = (1U << k) - 1U;
    int ox = (int)((x & mask) * side), oy = (int)((y & mask) * side);
    for (int py = 0; py < MESHCORE_TILE_SIDE; ++py) {
        /* Centre of the output pixel, in parent pixels, 8 fraction bits. */
        int v = ((2 * py + 1) << 8 >> (k + 1)) - 128 + (oy << 8);
        if (v < 0)
            v = 0;
        int y0 = v >> 8, y1 = y0 + 1 < MESHCORE_TILE_SIDE ? y0 + 1 : y0;
        unsigned int fy = (unsigned int)(v & 255);
        const uint16_t *r0 = parent + y0 * MESHCORE_TILE_SIDE, *r1 = parent + y1 * MESHCORE_TILE_SIDE;
        for (int px = 0; px < MESHCORE_TILE_SIDE; ++px) {
            int u = ((2 * px + 1) << 8 >> (k + 1)) - 128 + (ox << 8);
            if (u < 0)
                u = 0;
            int x0 = u >> 8, x1 = x0 + 1 < MESHCORE_TILE_SIDE ? x0 + 1 : x0;
            unsigned int fx = (unsigned int)(u & 255);
            out[py * MESHCORE_TILE_SIDE + px] = mix(mix(r0[x0], r0[x1], fx), mix(r1[x0], r1[x1], fx), fy);
        }
    }
}

static void work_slot(meshcore_tiles_t *t, size_t index, uint64_t key, uint32_t serial)
{
    job_t job;
    memset(&job, 0, sizeof(job));
    pthread_mutex_lock(&t->lock);
    job.base = t->base;
    job.jpeg = t->jpeg;
    job.memory = t->memory;
    meshcore_tiles_clock_t clock = t->clock_cb;
    void *clock_user = t->clock_user;
    meshcore_tiles_miss_t miss = t->miss_cb;
    void *miss_user = t->miss_user;
    uint16_t *pixels = t->slots[index].pixels;
    if (t->parent_stale || t->parent_serial != serial)
        t->parent_valid = false;
    t->parent_stale = false;
    pthread_mutex_unlock(&t->lock);
    if (clock != NULL) {
        job.now = clock(clock_user);
        job.has_clock = true;
    }
    unsigned int z;
    uint32_t x, y;
    unpack(key, &z, &x, &y);
    meshcore_tile_source_t source = MESHCORE_TILE_SOURCE_NONE, parent_source = MESHCORE_TILE_SOURCE_NONE;
    unsigned int levels = 0;
    bool ok = exact(t, &job, z, x, y, pixels, &source);
    if (!ok && miss != NULL && job.base.online && z >= job.base.min_zoom && z <= job.base.max_zoom) {
        miss(miss_user, &job.base, z, x, y);
        count(t, &t->stats.misses_reported, 1);
    }
    for (unsigned int k = 1; !ok && k <= MESHCORE_TILE_PARENT_LEVELS && k <= z; ++k) {
        unsigned int pz = z - k;
        if (pz < job.base.min_zoom)
            break;
        uint64_t pkey = pack(pz, x >> k, y >> k);
        bool have = t->parent_valid && t->parent_key == pkey;
        if (!have && exact(t, &job, pz, x >> k, y >> k, t->parent, &parent_source)) {
            t->parent_valid = true;
            t->parent_key = pkey;
            t->parent_serial = serial;
            t->parent_from = parent_source;
            have = true;
        }
        if (have) {
            enlarge(t->parent, k, x, y, pixels);
            parent_source = t->parent_from;
            source = MESHCORE_TILE_SOURCE_PARENT;
            levels = k;
            ok = true;
        }
    }
    pthread_mutex_lock(&t->lock);
    t->stats.corrupt += job.corrupt;
    t->stats.expired += job.expired;
    t->stats.removed_corrupt += job.removed;
    slot_t *s = &t->slots[index];
    if (s->state == SLOT_LOADING && s->stale) {
        s->state = SLOT_EMPTY; /* a newer copy arrived meanwhile: asked again next frame */
        s->stale = false;
        t->changed = true;
    } else if (s->state == SLOT_LOADING && s->serial == serial && s->key == key && serial == t->serial) {
        if (ok) {
            s->state = SLOT_DONE;
            s->source = source;
            s->parent_source = parent_source;
            s->levels = levels;
            ++t->stats.loaded;
            if (source == MESHCORE_TILE_SOURCE_PERMANENT)
                ++t->stats.from_permanent;
            else if (source == MESHCORE_TILE_SOURCE_CACHE)
                ++t->stats.from_cache;
            else if (source == MESHCORE_TILE_SOURCE_MEMORY)
                ++t->stats.from_memory;
            else
                ++t->stats.from_parent;
        } else {
            s->state = SLOT_EMPTY;
            ++t->stats.missing;
            t->missing[t->missing_next] = key;
            t->missing_next = (t->missing_next + 1U) % MISSING_KEYS;
            if (t->missing_count < MISSING_KEYS)
                ++t->missing_count;
            t->changed = true;
        }
    } else if (s->state == SLOT_LOADING) {
        s->state = SLOT_EMPTY; /* basemap or card changed meanwhile */
    }
    pthread_mutex_unlock(&t->lock);
    if (meshcore_trace_enabled()) {
        static const char *const from[] = {"nothing", "permanent map", "microSD cache", "lower zoom enlarged",
                                           "memory (downloaded)"};
        if (!ok)
            meshcore_trace("tiles", "%s %u/%lu/%lu: no tile, grid", job.base.id, z, (unsigned long)x,
                           (unsigned long)y);
        else if (source == MESHCORE_TILE_SOURCE_PARENT)
            meshcore_trace("tiles", "%s %u/%lu/%lu: ready to render, %s (%u level%s, %s)", job.base.id, z,
                           (unsigned long)x, (unsigned long)y, from[source], levels, levels > 1 ? "x" : "",
                           from[parent_source]);
        else
            meshcore_trace("tiles", "%s %u/%lu/%lu: decoded 256×256, ready to render (%s)", job.base.id, z,
                           (unsigned long)x, (unsigned long)y, from[source]);
    }
}

/* Under lock: the oldest queued request, now loading; SIZE_MAX if none. */
static size_t take_locked(meshcore_tiles_t *t, uint64_t *key, uint32_t *serial)
{
    size_t best = SIZE_MAX;
    for (size_t i = 0; i < t->slot_count; ++i)
        if (t->slots[i].state == SLOT_QUEUED && (best == SIZE_MAX || t->slots[i].queued_at < t->slots[best].queued_at))
            best = i;
    if (best != SIZE_MAX) {
        t->slots[best].state = SLOT_LOADING;
        t->slots[best].stale = false;
        *key = t->slots[best].key;
        *serial = t->slots[best].serial;
    }
    return best;
}

bool meshcore_tiles_work(meshcore_tiles_t *t)
{
    if (t == NULL)
        return false;
    uint64_t key = 0;
    uint32_t serial = 0;
    pthread_mutex_lock(&t->lock);
    size_t index = take_locked(t, &key, &serial);
    pthread_mutex_unlock(&t->lock);
    if (index == SIZE_MAX)
        return false;
    work_slot(t, index, key, serial);
    return true;
}

static void *worker(void *arg)
{
    meshcore_tiles_t *t = arg;
    pthread_mutex_lock(&t->lock);
    while (t->running) {
        uint64_t key = 0;
        uint32_t serial = 0;
        size_t index = take_locked(t, &key, &serial);
        if (index == SIZE_MAX) {
            pthread_cond_wait(&t->wake, &t->lock);
            continue;
        }
        pthread_mutex_unlock(&t->lock);
        work_slot(t, index, key, serial);
        pthread_mutex_lock(&t->lock);
    }
    pthread_mutex_unlock(&t->lock);
    return NULL;
}
