#include "meshcore_clock.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEN_YEARS (10LL * 366 * 86400)

void meshcore_clock_init(meshcore_clock_t *c, const char *path, int64_t build_epoch)
{
    if (c == NULL)
        return;
    memset(c, 0, sizeof(*c));
    c->build_epoch = build_epoch;
    if (path == NULL || strlen(path) >= sizeof(c->path))
        return;
    memcpy(c->path, path, strlen(path) + 1U);
    char text[48];
    size_t size = 0;
    if (meshcore_storage_read(path, (uint8_t *)text, sizeof(text) - 1U, &size)) {
        text[size] = '\0';
        long long value = 0;
        /* "C5CLK1 <seconds>"; anything else is ignored (no trusted time). */
        if (sscanf(text, "C5CLK1 %lld", &value) == 1 && value >= build_epoch && value < build_epoch + TEN_YEARS)
            c->last_trusted = c->saved = (int64_t)value;
    }
}

void meshcore_clock_sync(meshcore_clock_t *c, int64_t epoch, uint32_t uptime_s)
{
    if (c == NULL || epoch < c->build_epoch)
        return; /* a time before the firmware existed is wrong */
    c->synced = true;
    c->sync_epoch = epoch;
    c->sync_uptime = uptime_s;
    if (epoch > c->last_trusted)
        c->last_trusted = epoch;
}

meshcore_clock_reading_t meshcore_clock_read(meshcore_clock_t *c, int64_t rtc, uint32_t uptime_s)
{
    meshcore_clock_reading_t r = {0, false};
    if (c == NULL)
        return r;
    if (c->synced) {
        r.now = c->sync_epoch + (int64_t)(uint32_t)(uptime_s - c->sync_uptime);
        r.trusted = true;
    } else {
        int64_t floor = c->last_trusted > c->build_epoch ? c->last_trusted : c->build_epoch;
        if (rtc >= floor && rtc < floor + TEN_YEARS) {
            r.now = rtc;
            r.trusted = true;
        } else {
            r.now = floor + uptime_s;
        }
    }
    if (r.trusted && r.now > c->last_trusted)
        c->last_trusted = r.now;
    return r;
}

bool meshcore_clock_save(meshcore_clock_t *c)
{
    if (c == NULL || c->path[0] == '\0' || c->last_trusted - c->saved < 3600)
        return false;
    char text[48];
    int n = snprintf(text, sizeof(text), "C5CLK1 %lld\n", (long long)c->last_trusted);
    if (n <= 0 || !meshcore_storage_write_atomic(c->path, text, (size_t)n))
        return false;
    c->saved = c->last_trusted;
    return true;
}
