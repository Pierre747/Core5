#define _POSIX_C_SOURCE 200809L
#include "meshcore_tile_job.h"
#include "meshcore_png.h"
#include "meshcore_storage.h"
#include "meshcore_tile_cache.h"
#include "meshcore_tiles.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MESHCORE_TILES_ALLOC
#define MESHCORE_TILES_ALLOC(size) malloc(size)
#define MESHCORE_TILES_FREE(pointer) free(pointer)
#endif

#define PI 3.14159265358979323846
#define MAX_LATITUDE 85.0511287798

/* ---- Area ------------------------------------------------------------------------ */

typedef struct {
    uint32_t x0, x1, y0, y1;
} range_t;

static uint32_t clamp_tile(double v, uint32_t n)
{
    if (v < 0)
        return 0;
    if (v >= n)
        return n - 1U;
    return (uint32_t)v;
}

static bool range_of(const meshcore_tile_area_t *a, unsigned int z, range_t *r)
{
    double dlat = a->radius_km / 110.574, coslat = cos(a->latitude * PI / 180.0);
    double dlon = coslat > 0.01 ? a->radius_km / (111.320 * coslat) : 180.0;
    double north = fmin(a->latitude + dlat, MAX_LATITUDE), south = fmax(a->latitude - dlat, -MAX_LATITUDE);
    double west = fmax(a->longitude - dlon, -180.0), east = fmin(a->longitude + dlon, 180.0);
    uint32_t n = 1U << z;
    double yn = (1.0 - asinh(tan(north * PI / 180.0)) / PI) / 2.0 * n;
    double ys = (1.0 - asinh(tan(south * PI / 180.0)) / PI) / 2.0 * n;
    r->x0 = clamp_tile((west + 180.0) / 360.0 * n, n);
    r->x1 = clamp_tile((east + 180.0) / 360.0 * n, n);
    r->y0 = clamp_tile(yn, n);
    r->y1 = clamp_tile(ys, n);
    return r->x0 <= r->x1 && r->y0 <= r->y1;
}

static bool area_valid(const meshcore_tile_area_t *a)
{
    return a != NULL && a->latitude >= -90 && a->latitude <= 90 && a->longitude >= -180 && a->longitude <= 180 &&
           a->radius_km > 0 && a->radius_km <= 500 && a->min_zoom <= a->max_zoom &&
           a->max_zoom <= MESHCORE_BASEMAP_MAX_ZOOM;
}

uint64_t meshcore_tile_area_count(const meshcore_tile_area_t *a)
{
    uint64_t total = 0;
    range_t r;
    if (!area_valid(a))
        return 0;
    for (unsigned int z = a->min_zoom; z <= a->max_zoom; ++z)
        if (range_of(a, z, &r))
            total += (uint64_t)(r.x1 - r.x0 + 1U) * (r.y1 - r.y0 + 1U);
    return total;
}

/* ---- Quota ------------------------------------------------------------------------ */

void meshcore_quota_init(meshcore_quota_t *q, const char *path, double daily, double per_tile)
{
    if (q == NULL)
        return;
    memset(q, 0, sizeof(*q));
    q->daily_credits = daily;
    q->credits_per_tile = per_tile;
    q->margin = 0.9;
    if (path == NULL || strlen(path) >= sizeof(q->path))
        return;
    memcpy(q->path, path, strlen(path) + 1U);
    char text[64];
    size_t size = 0;
    if (meshcore_storage_read(path, (uint8_t *)text, sizeof(text) - 1U, &size)) {
        text[size] = '\0';
        long long day = 0;
        double used = 0;
        if (sscanf(text, "C5Q1 %lld %lf", &day, &used) == 2 && used >= 0 && used < 1e9) {
            q->day = (int64_t)day;
            q->used = used;
        }
    }
}

static void roll_day(meshcore_quota_t *q, meshcore_clock_reading_t now)
{
    int64_t day = now.now / 86400;
    if (now.trusted && day > q->day) {
        q->day = day;
        q->used = 0;
    }
}

unsigned int meshcore_quota_left(const meshcore_quota_t *q, meshcore_clock_reading_t now)
{
    if (q == NULL || q->credits_per_tile <= 0)
        return 0;
    meshcore_quota_t copy = *q;
    roll_day(&copy, now);
    double left = copy.daily_credits * copy.margin - copy.used;
    return left <= 0 ? 0 : (unsigned int)(left / copy.credits_per_tile + 1e-9);
}

bool meshcore_quota_take(meshcore_quota_t *q, meshcore_clock_reading_t now)
{
    if (q == NULL)
        return true;
    roll_day(q, now);
    if (q->used + q->credits_per_tile > q->daily_credits * q->margin + 1e-9)
        return false;
    q->used += q->credits_per_tile;
    return true;
}

bool meshcore_quota_save(const meshcore_quota_t *q)
{
    char text[64];
    if (q == NULL || q->path[0] == '\0')
        return false;
    int n = snprintf(text, sizeof(text), "C5Q1 %lld %.2f\n", (long long)q->day, q->used);
    return n > 0 && meshcore_storage_write_atomic(q->path, text, (size_t)n);
}

/* ---- Job --------------------------------------------------------------------------- */

static bool allocate(meshcore_tile_job_t *job)
{
    job->buffer = MESHCORE_TILES_ALLOC(MESHCORE_TILE_FILE_MAX);
    job->work = MESHCORE_TILES_ALLOC(MESHCORE_PNG_WORK_SIZE(MESHCORE_TILE_SIDE, MESHCORE_TILE_SIDE));
    job->pixels = MESHCORE_TILES_ALLOC(MESHCORE_TILE_BYTES);
    if (job->buffer != NULL && job->work != NULL && job->pixels != NULL)
        return true;
    meshcore_tile_job_free(job);
    return false;
}

void meshcore_tile_job_free(meshcore_tile_job_t *job)
{
    if (job == NULL)
        return;
    MESHCORE_TILES_FREE(job->buffer);
    MESHCORE_TILES_FREE(job->work);
    MESHCORE_TILES_FREE(job->pixels);
    job->buffer = job->work = NULL;
    job->pixels = NULL;
}

static bool save(meshcore_tile_job_t *job)
{
    char text[400];
    if (job->state_path[0] == '\0')
        return true;
    int n = snprintf(text, sizeof(text), "C5JOB1 %s %d %.7f %.7f %.3f %u %u %u %lu %lu %llu %llu %llu %llu\n",
                     job->base.id, job->permanent ? 1 : 0, job->area.latitude, job->area.longitude,
                     job->area.radius_km, job->area.min_zoom, job->area.max_zoom, job->z, (unsigned long)job->x,
                     (unsigned long)job->y, (unsigned long long)job->done, (unsigned long long)job->fetched,
                     (unsigned long long)job->skipped, (unsigned long long)job->failed);
    return n > 0 && (size_t)n < sizeof(text) && meshcore_storage_write_atomic(job->state_path, text, (size_t)n);
}

static bool destination_ok(const meshcore_basemap_t *b, bool permanent)
{
    return permanent ? b->permanent_allowed && b->online && b->permanent[0] != '\0'
                     : b->prefetch_allowed && b->online && b->cache[0] != '\0';
}

static void first_tile(meshcore_tile_job_t *job)
{
    range_t r;
    job->z = job->area.min_zoom;
    while (job->z <= job->area.max_zoom && !range_of(&job->area, job->z, &r))
        ++job->z;
    if (job->z <= job->area.max_zoom) {
        job->x = r.x0;
        job->y = r.y0;
    }
}

bool meshcore_tile_job_start(meshcore_tile_job_t *job, const meshcore_basemap_t *base,
                             const meshcore_tile_area_t *area, bool permanent, const char *state_path)
{
    if (job == NULL)
        return false;
    memset(job, 0, sizeof(*job));
    job->state = MESHCORE_JOB_FAILED;
    job->reason = MESHCORE_JOB_REASON_ERROR;
    if (base == NULL || !area_valid(area) || (state_path != NULL && strlen(state_path) >= sizeof(job->state_path)))
        return false;
    if (!destination_ok(base, permanent)) {
        job->reason = MESHCORE_JOB_REASON_NOT_ALLOWED;
        return false;
    }
    job->base = *base;
    job->area = *area;
    job->permanent = permanent;
    if (state_path != NULL)
        memcpy(job->state_path, state_path, strlen(state_path) + 1U);
    job->total = meshcore_tile_area_count(area);
    if (job->total == 0 || !allocate(job))
        return false;
    first_tile(job);
    job->state = MESHCORE_JOB_RUNNING;
    job->reason = MESHCORE_JOB_REASON_NONE;
    if (!save(job)) {
        meshcore_tile_job_free(job);
        job->state = MESHCORE_JOB_FAILED;
        job->reason = MESHCORE_JOB_REASON_FULL;
        return false;
    }
    return true;
}

bool meshcore_tile_job_resume(meshcore_tile_job_t *job, const meshcore_basemap_t *base, const char *state_path)
{
    char text[400], id[48];
    size_t size = 0;
    if (job == NULL || base == NULL || state_path == NULL ||
        !meshcore_storage_read(state_path, (uint8_t *)text, sizeof(text) - 1U, &size))
        return false;
    text[size] = '\0';
    meshcore_tile_area_t area;
    int permanent = 0;
    unsigned int z = 0;
    unsigned long x = 0, y = 0;
    unsigned long long done = 0, fetched = 0, skipped = 0, failed = 0;
    if (sscanf(text, "C5JOB1 %47s %d %lf %lf %lf %u %u %u %lu %lu %llu %llu %llu %llu", id, &permanent,
               &area.latitude, &area.longitude, &area.radius_km, &area.min_zoom, &area.max_zoom, &z, &x, &y, &done,
               &fetched, &skipped, &failed) != 14 ||
        strcmp(id, base->id) != 0)
        return false;
    if (!meshcore_tile_job_start(job, base, &area, permanent != 0, state_path))
        return false;
    range_t r;
    if (z < area.min_zoom || z > area.max_zoom + 1U || (z <= area.max_zoom && (!range_of(&area, z, &r) ||
        x < r.x0 || x > r.x1 || y < r.y0 || y > r.y1))) {
        meshcore_tile_job_cancel(job); /* damaged progress: start again from scratch */
        return false;
    }
    job->z = z;
    job->x = (uint32_t)x;
    job->y = (uint32_t)y;
    job->done = done;
    job->fetched = fetched;
    job->skipped = skipped;
    job->failed = failed;
    job->state = MESHCORE_JOB_PAUSED;
    save(job); /* start() wrote a fresh progress: put the real one back */
    return true;
}

static void advance(meshcore_tile_job_t *job)
{
    range_t r;
    ++job->done;
    if (!range_of(&job->area, job->z, &r) || ++job->x > r.x1) {
        job->x = r.x0;
        if (++job->y > r.y1) {
            ++job->z;
            while (job->z <= job->area.max_zoom && !range_of(&job->area, job->z, &r))
                ++job->z;
            job->x = r.x0;
            job->y = r.y0;
        }
    }
}

static bool tile_path(const meshcore_tile_job_t *job, const char *dir, char *out, size_t size)
{
    int n = snprintf(out, size, "%s/%u/%lu/%lu.%s", dir, job->z, (unsigned long)job->x, (unsigned long)job->y,
                     meshcore_tile_format_extension(job->base.format));
    return n > 0 && (size_t)n < size;
}

/* layer.json beside permanent tiles, so the card describes itself. */
static void describe(const meshcore_tile_job_t *job)
{
    char path[MESHCORE_BASEMAP_DIR_SIZE + 16], text[512];
    if (snprintf(path, sizeof(path), "%s/layer.json", job->base.permanent) >= (int)sizeof(path) ||
        meshcore_storage_is_file(path))
        return;
    int n = snprintf(text, sizeof(text),
                     "{\n  \"name\": \"%s\",\n  \"provider\": \"%s\",\n  \"style\": \"%s\",\n  \"format\": \"%s\",\n"
                     "  \"projection\": \"EPSG:3857\",\n  \"minzoom\": %u,\n  \"maxzoom\": %u,\n"
                     "  \"attribution\": \"%s\",\n  \"license\": \"%s\"\n}\n",
                     job->base.name, job->base.provider == MESHCORE_PROVIDER_GEOAPIFY ? "geoapify" : "custom",
                     job->base.style, meshcore_tile_format_extension(job->base.format), job->base.min_zoom,
                     job->base.max_zoom, job->base.attribution, job->base.licence);
    if (n > 0 && (size_t)n < sizeof(text))
        meshcore_storage_write_atomic(path, text, (size_t)n);
}

/* Free space of the file system that will hold dir (which may not exist yet). */
static uint64_t free_near(const char *dir)
{
    char probe[MESHCORE_BASEMAP_DIR_SIZE];
    snprintf(probe, sizeof(probe), "%s", dir);
    while (!meshcore_storage_is_dir(probe)) {
        char *slash = strrchr(probe, '/');
        if (slash == NULL || slash == probe)
            return 0;
        *slash = '\0';
    }
    return meshcore_storage_free_bytes(probe);
}

static void stop(meshcore_tile_job_t *job, meshcore_job_state_t state, meshcore_job_reason_t reason)
{
    job->state = state;
    job->reason = reason;
}

unsigned int meshcore_tile_job_step(meshcore_tile_job_t *job, meshcore_tile_fetch_t fetch, void *user,
                                    meshcore_quota_t *quota, meshcore_clock_reading_t now, unsigned int max_tiles)
{
    unsigned int fetched = 0, checks = 0;
    if (job == NULL || job->state != MESHCORE_JOB_RUNNING || fetch == NULL || job->buffer == NULL)
        return 0;
    const char *dir = job->permanent ? job->base.permanent : job->base.cache;
    char path[MESHCORE_BASEMAP_DIR_SIZE + 48];
    while (job->state == MESHCORE_JOB_RUNNING && fetched < max_tiles && checks < max_tiles * 16U + 16U) {
        if (job->z > job->area.max_zoom) {
            stop(job, MESHCORE_JOB_DONE, MESHCORE_JOB_REASON_NONE);
            if (job->state_path[0] != '\0')
                remove(job->state_path);
            meshcore_quota_save(quota);
            return fetched;
        }
        ++checks;
        if (!tile_path(job, dir, path, sizeof(path))) {
            stop(job, MESHCORE_JOB_FAILED, MESHCORE_JOB_REASON_ERROR);
            break;
        }
        if (meshcore_storage_is_file(path)) { /* only what is missing */
            ++job->skipped;
            advance(job);
            continue;
        }
        if (quota != NULL && !meshcore_quota_take(quota, now)) {
            stop(job, MESHCORE_JOB_PAUSED, MESHCORE_JOB_REASON_QUOTA);
            break;
        }
        size_t size = 0;
        meshcore_fetch_result_t r = fetch(user, &job->base, job->z, job->x, job->y, job->buffer,
                                          MESHCORE_TILE_FILE_MAX, &size);
        if (r == MESHCORE_FETCH_OFFLINE) {
            stop(job, MESHCORE_JOB_PAUSED, MESHCORE_JOB_REASON_OFFLINE);
            break;
        }
        if (r == MESHCORE_FETCH_QUOTA) {
            stop(job, MESHCORE_JOB_PAUSED, MESHCORE_JOB_REASON_QUOTA);
            break;
        }
        if (r == MESHCORE_FETCH_BAD_KEY) {
            stop(job, MESHCORE_JOB_FAILED, MESHCORE_JOB_REASON_BAD_KEY);
            break;
        }
        bool good = r == MESHCORE_FETCH_OK && size > 0 && size <= MESHCORE_TILE_FILE_MAX &&
                    meshcore_tiles_decode_any(job->buffer, size, job->pixels, job->work,
                                              MESHCORE_PNG_WORK_SIZE(MESHCORE_TILE_SIDE, MESHCORE_TILE_SIDE), NULL);
        if (!good) {
            ++job->failed;
            if (r == MESHCORE_FETCH_NOT_FOUND)
                job->errors_in_row = 0;
            else if (++job->errors_in_row >= 3) { /* not one bad tile: something is wrong */
                stop(job, MESHCORE_JOB_PAUSED, MESHCORE_JOB_REASON_ERROR);
                break;
            }
            advance(job);
            continue;
        }
        job->errors_in_row = 0;
        if (job->permanent) {
            if (free_near(dir) < MESHCORE_CACHE_RESERVE_BYTES + size ||
                !meshcore_storage_write_atomic(path, job->buffer, size)) {
                stop(job, MESHCORE_JOB_PAUSED, MESHCORE_JOB_REASON_FULL);
                break;
            }
            if (job->fetched == 0)
                describe(job);
        } else {
            meshcore_cache_store_t s = meshcore_tile_cache_store(&job->base, job->z, job->x, job->y, job->buffer, size,
                                                                 now);
            if (s != MESHCORE_CACHE_STORED) {
                stop(job, MESHCORE_JOB_PAUSED, s == MESHCORE_CACHE_NO_CLOCK ? MESHCORE_JOB_REASON_ERROR
                                                                            : MESHCORE_JOB_REASON_FULL);
                break;
            }
        }
        ++job->fetched;
        ++fetched;
        advance(job);
    }
    if (job->state != MESHCORE_JOB_DONE)
        save(job);
    meshcore_quota_save(quota);
    return fetched;
}

void meshcore_tile_job_pause(meshcore_tile_job_t *job)
{
    if (job != NULL && job->state == MESHCORE_JOB_RUNNING) {
        stop(job, MESHCORE_JOB_PAUSED, MESHCORE_JOB_REASON_USER);
        save(job);
    }
}

bool meshcore_tile_job_continue(meshcore_tile_job_t *job)
{
    if (job == NULL || job->state != MESHCORE_JOB_PAUSED || job->buffer == NULL)
        return false;
    stop(job, MESHCORE_JOB_RUNNING, MESHCORE_JOB_REASON_NONE);
    job->errors_in_row = 0;
    return true;
}

void meshcore_tile_job_cancel(meshcore_tile_job_t *job)
{
    if (job == NULL)
        return;
    if (job->state_path[0] != '\0')
        remove(job->state_path);
    stop(job, MESHCORE_JOB_IDLE, MESHCORE_JOB_REASON_USER);
    meshcore_tile_job_free(job);
}
