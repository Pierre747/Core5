#ifndef MESHCORE_CLOCK_H
#define MESHCORE_CLOCK_H
/* Wall clock for limits that must hold across reboots (temporary map tiles
 * kept at most N days) even when the clock of the device cannot be trusted.
 *
 * Sources, best first:
 *   1. a time received this boot (NTP over Wi-Fi, GPS fix): trusted;
 *   2. the real-time clock, when plausible (not before the build of the
 *      firmware nor before the last trusted time seen): trusted;
 *   3. otherwise a lower bound: last trusted time seen (kept on the card)
 *      plus the time since boot. Ages computed from it are at least the
 *      real ages' lower bounds, so "older than N days" is still certain,
 *      but "younger" is not: strict users refuse to rely on it. */
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int64_t now;  /* seconds since 1970 (UTC) */
    bool trusted; /* false: now is only a lower bound */
} meshcore_clock_reading_t;

typedef struct {
    char path[200];       /* file keeping the last trusted time, "" for none */
    int64_t build_epoch;  /* nothing can happen before the firmware was built */
    int64_t last_trusted; /* latest trusted time seen */
    int64_t saved;        /* value in the file */
    bool synced;          /* a trusted time arrived this boot */
    int64_t sync_epoch;
    uint32_t sync_uptime;
} meshcore_clock_t;

/* Loads the last trusted time from path (may be NULL or missing). */
void meshcore_clock_init(meshcore_clock_t *clock, const char *path, int64_t build_epoch);
/* A trusted time (NTP, GPS) at uptime_s seconds since boot. */
void meshcore_clock_sync(meshcore_clock_t *clock, int64_t epoch, uint32_t uptime_s);
/* Current time from rtc_epoch (the device clock, 0 if none) and uptime. */
meshcore_clock_reading_t meshcore_clock_read(meshcore_clock_t *clock, int64_t rtc_epoch, uint32_t uptime_s);
/* Writes the last trusted time when it moved by an hour or more. */
bool meshcore_clock_save(meshcore_clock_t *clock);
#endif
