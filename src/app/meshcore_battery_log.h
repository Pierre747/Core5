#ifndef MESHCORE_BATTERY_LOG_H
#define MESHCORE_BATTERY_LOG_H
/* Battery curve (0.9.8): the level every 5 minutes over the last 24 hours,
 * and the time left at the current rate of discharge. Plain C, no
 * allocation, no clock of its own: the caller gives the time.
 *
 * Only readings with a real date are kept (network or GPS time): a curve
 * over hours must not mix the uptime of two boots. Kept on the microSD as
 * text lines "<epoch> <level> <flags>" (meshcore_battery_log_write / _read)
 * so that a restart does not lose the day. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_BATTERY_LOG_SAMPLES 288U  /* 24 h at one every 5 min */
#define MESHCORE_BATTERY_LOG_PERIOD_S 300  /* one reading kept every 5 min */
#define MESHCORE_BATTERY_LOG_SPAN_S 86400  /* the curve shows this much */
#define MESHCORE_BATTERY_LOG_LINE 32U      /* longest text line, '\0' included */

typedef struct {
    int64_t epoch;   /* seconds since 1970 (UTC) */
    uint8_t level;   /* 0..100 */
    bool charging;
    bool external;   /* USB-C power present */
} meshcore_battery_sample_t;

typedef struct {
    meshcore_battery_sample_t samples[MESHCORE_BATTERY_LOG_SAMPLES];
    size_t start, count; /* ring, oldest at start */
} meshcore_battery_log_t;

void meshcore_battery_log_init(meshcore_battery_log_t *log);
/* A reading at epoch (0 or before 2026: the date is not known, nothing
 * kept). Kept when the last one is 5 min old or more, when charging or the
 * cable changed, or when the clock went back. True when kept. */
bool meshcore_battery_log_offer(meshcore_battery_log_t *log, int64_t epoch, uint8_t level, bool charging,
                                bool external);
size_t meshcore_battery_log_count(const meshcore_battery_log_t *log);
/* i-th sample, oldest first; NULL past the end. */
const meshcore_battery_sample_t *meshcore_battery_log_at(const meshcore_battery_log_t *log, size_t i);
/* Minutes left at the rate of the current discharge, measured over its
 * last 3 hours: at least 30 minutes and 2 % down, no cable in between.
 * -1 when it cannot be told (charging, cable, too few readings, or the
 * last reading older than 15 min at now). At most 99 h. */
int meshcore_battery_log_minutes_left(const meshcore_battery_log_t *log, int64_t now);
/* "Encore environ 5 h 30" / "Encore environ 40 min", or "" when unknown. */
void meshcore_battery_log_left_text(int minutes, char *out, size_t size);
/* Text of the whole log (oldest first); the number of bytes written, 0 if
 * it does not fit (out is then ""). */
size_t meshcore_battery_log_write(const meshcore_battery_log_t *log, char *out, size_t size);
/* Readings of text appended in order: bad lines, dates before 2026 and
 * readings older than 24 h at now are skipped; the number taken. */
size_t meshcore_battery_log_read(meshcore_battery_log_t *log, const char *text, int64_t now);

#endif
