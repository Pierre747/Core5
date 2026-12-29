#include "meshcore_gps_hunt.h"
#include <string.h>

static const meshcore_gps_line_t lines[] = {
    {MESHCORE_GPS_PORT_BUS, 115200},  /* M5Stack Module GPS v2.0/v2.1 (AT6668) */
    {MESHCORE_GPS_PORT_BUS, 38400},   /* Module GNSS M135 (u-blox NEO-M9N) */
    {MESHCORE_GPS_PORT_BUS, 9600},    /* Module GPS M003, COMX GPS (NEO-M8N) */
    {MESHCORE_GPS_PORT_GROVE, 115200}, /* Unit GPS v1.1, Unit GPS SMA (AT6668) */
    {MESHCORE_GPS_PORT_GROVE, 38400},
    {MESHCORE_GPS_PORT_GROVE, 9600},  /* Unit GPS (AT6558) */
};
#define LINES (sizeof(lines) / sizeof(lines[0]))

size_t meshcore_gps_hunt_line_count(void)
{
    return LINES;
}

const meshcore_gps_line_t *meshcore_gps_hunt_line_at(size_t index)
{
    return index < LINES ? &lines[index] : NULL;
}

static void take(meshcore_gps_hunt_t *h, size_t index, uint32_t sentences, uint32_t now_ms)
{
    h->index = index % LINES;
    h->found = false;
    h->since_ms = now_ms;
    h->count_at = sentences;
    h->last_count = sentences;
    h->heard_ms = now_ms;
}

void meshcore_gps_hunt_start(meshcore_gps_hunt_t *h, uint32_t sentences, uint32_t now_ms)
{
    if (h == NULL)
        return;
    memset(h, 0, sizeof(*h));
    take(h, 0, sentences, now_ms);
}

bool meshcore_gps_hunt_tick(meshcore_gps_hunt_t *h, uint32_t sentences, uint32_t now_ms)
{
    if (h == NULL)
        return false;
    if (sentences != h->last_count) { /* a counter reset counts as news too */
        h->last_count = sentences;
        h->heard_ms = now_ms;
    }
    if (h->found) {
        if ((uint32_t)(now_ms - h->heard_ms) < MESHCORE_GPS_HUNT_LOST_MS)
            return false;
        /* Silent: listen again on the same line first (a module that
         * restarted), then move on. Same pins and speed: nothing to switch. */
        take(h, h->index, sentences, now_ms);
        return false;
    }
    if ((uint32_t)(sentences - h->count_at) >= MESHCORE_GPS_HUNT_PROOF) {
        h->found = true;
        return false;
    }
    if ((uint32_t)(now_ms - h->since_ms) < MESHCORE_GPS_HUNT_DWELL_MS)
        return false;
    take(h, h->index + 1, sentences, now_ms);
    return true;
}

const meshcore_gps_line_t *meshcore_gps_hunt_line(const meshcore_gps_hunt_t *h)
{
    return h != NULL ? &lines[h->index % LINES] : &lines[0];
}

bool meshcore_gps_hunt_found(const meshcore_gps_hunt_t *h)
{
    return h != NULL && h->found;
}

const char *meshcore_gps_port_name(meshcore_gps_port_t port)
{
    return port == MESHCORE_GPS_PORT_GROVE ? "the Grove port" : "the M5-Bus";
}
