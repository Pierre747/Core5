#ifndef MESHCORE_TILE_JOB_H
#define MESHCORE_TILE_JOB_H
/* Downloading the tiles of an area: a disc around a point (GPS position or
 * a place chosen on the map) over a range of zooms, only the tiles not yet
 * on the card, at a pace the caller sets, within a daily quota, resumable
 * after a pause, a lost connection or a reboot.
 *
 * Destinations, only where the provider's terms allow it
 * (meshcore_basemap_t): the permanent folder (zone download) or the
 * temporary cache (GPS prefetch). The network side is a fetch callback:
 * phase 2 plugs in the HTTP client; tests and the simulator use fakes. */
#include "meshcore_basemap.h"
#include "meshcore_clock.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    double latitude, longitude, radius_km;
    unsigned int min_zoom, max_zoom;
} meshcore_tile_area_t;

/* Tiles of the area (the square around the disc, as downloaded). */
uint64_t meshcore_tile_area_count(const meshcore_tile_area_t *area);
/* Average size of a tile used for estimates (dark PNG tiles, measured in
 * docs/MAPS.md); estimate = count × this. */
#define MESHCORE_TILE_AVERAGE_BYTES (14U * 1024U)

/* ---- Daily quota (Geoapify: 3000 credits a day, 0.25 credit a tile) -------------- */

typedef struct {
    char path[200];
    double daily_credits, credits_per_tile, margin; /* stop at margin × daily */
    int64_t day;  /* UTC day of `used` */
    double used;
} meshcore_quota_t;

void meshcore_quota_init(meshcore_quota_t *quota, const char *path, double daily_credits, double credits_per_tile);
/* Counts one request; false (nothing counted) when it would pass the
 * margin. Without a trusted clock the day never changes: no reset. */
bool meshcore_quota_take(meshcore_quota_t *quota, meshcore_clock_reading_t now);
/* Tiles left today. */
unsigned int meshcore_quota_left(const meshcore_quota_t *quota, meshcore_clock_reading_t now);
bool meshcore_quota_save(const meshcore_quota_t *quota);

/* ---- Job --------------------------------------------------------------------------- */

typedef enum {
    MESHCORE_FETCH_OK = 0,
    MESHCORE_FETCH_NOT_FOUND, /* the server has no such tile: skipped */
    MESHCORE_FETCH_OFFLINE,   /* no connection: pause */
    MESHCORE_FETCH_QUOTA,     /* the server refuses for quota: pause */
    MESHCORE_FETCH_BAD_KEY,   /* key refused: stop */
    MESHCORE_FETCH_ERROR,     /* anything else */
} meshcore_fetch_result_t;

typedef meshcore_fetch_result_t (*meshcore_tile_fetch_t)(void *user, const meshcore_basemap_t *base, unsigned int z,
                                                         uint32_t x, uint32_t y, uint8_t *buffer, size_t capacity,
                                                         size_t *size);

typedef enum {
    MESHCORE_JOB_IDLE = 0,
    MESHCORE_JOB_RUNNING,
    MESHCORE_JOB_PAUSED,
    MESHCORE_JOB_DONE,
    MESHCORE_JOB_FAILED,
} meshcore_job_state_t;

typedef enum {
    MESHCORE_JOB_REASON_NONE = 0,
    MESHCORE_JOB_REASON_USER,
    MESHCORE_JOB_REASON_OFFLINE,
    MESHCORE_JOB_REASON_QUOTA,
    MESHCORE_JOB_REASON_BAD_KEY,
    MESHCORE_JOB_REASON_FULL,
    MESHCORE_JOB_REASON_NOT_ALLOWED,
    MESHCORE_JOB_REASON_ERROR,
} meshcore_job_reason_t;

typedef struct {
    meshcore_basemap_t base;
    meshcore_tile_area_t area;
    bool permanent;          /* destination: permanent folder, else cache */
    char state_path[200];    /* progress file, for a resume after reboot */
    unsigned int z;          /* next tile */
    uint32_t x, y;
    uint64_t total, done, fetched, skipped, failed;
    unsigned int errors_in_row;
    meshcore_job_state_t state;
    meshcore_job_reason_t reason;
    uint8_t *buffer;         /* file received */
    uint8_t *work;           /* PNG check */
    uint16_t *pixels;
} meshcore_tile_job_t;

/* Starts a job; false with job->reason NOT_ALLOWED when the terms of the
 * basemap forbid that destination, or ERROR (memory, card, area). */
bool meshcore_tile_job_start(meshcore_tile_job_t *job, const meshcore_basemap_t *base,
                             const meshcore_tile_area_t *area, bool permanent, const char *state_path);
/* Reloads a job saved in state_path for this basemap (paused). */
bool meshcore_tile_job_resume(meshcore_tile_job_t *job, const meshcore_basemap_t *base, const char *state_path);
/* Processes up to max_tiles downloads (tiles already there are skipped
 * quickly and do not count); saves the progress. quota may be NULL.
 * Returns the tiles fetched. */
unsigned int meshcore_tile_job_step(meshcore_tile_job_t *job, meshcore_tile_fetch_t fetch, void *user,
                                    meshcore_quota_t *quota, meshcore_clock_reading_t now, unsigned int max_tiles);
void meshcore_tile_job_pause(meshcore_tile_job_t *job);
bool meshcore_tile_job_continue(meshcore_tile_job_t *job);
/* Stops and forgets the progress file (tiles already kept stay). */
void meshcore_tile_job_cancel(meshcore_tile_job_t *job);
void meshcore_tile_job_free(meshcore_tile_job_t *job);
#endif
