#ifndef MESHCORE_GPS_LINK_H
#define MESHCORE_GPS_LINK_H
/* Ties the GPS receiver (app/meshcore_gps) to the screens. An LVGL timer
 * gives each new good position to the map (meshcore_map_set_position, from
 * the GPS) and tells it when the fix is lost: no good position for
 * MESHCORE_GPS_LINK_LOST_MS, or the module silent. Whether the map uses the
 * GPS is the Options switch (Système > GPS); the receiver is read anyway, so
 * Options can say what the module does. */
#include <stdbool.h>
#include <stdint.h>
#include "app/meshcore_geo.h"

#define MESHCORE_GPS_LINK_LOST_MS 5000U

typedef enum {
    MESHCORE_GPS_LINK_ABSENT = 0, /* not a single checked sentence */
    MESHCORE_GPS_LINK_SILENT,     /* sentences came, none for a while */
    MESHCORE_GPS_LINK_SEARCHING,  /* sentences, no fix */
    MESHCORE_GPS_LINK_FIX,
} meshcore_gps_link_state_t;

typedef struct {
    meshcore_gps_link_state_t state;
    meshcore_geo_point_t point; /* FIX */
    unsigned int satellites;    /* used, 0: unknown */
    unsigned int in_view;       /* in view, every system (GSV), 0: unknown */
    float hdop;                 /* 0: unknown */
    bool has_time;              /* UTC of the module (RMC with a date) */
    uint8_t hour, minute, second;
    uint32_t sentences, rejected;
} meshcore_gps_link_status_t;

/* Starts the timer (again: nothing new). False without memory. */
bool meshcore_gps_link_start(void);
void meshcore_gps_link_stop(void);
/* Where things stand now (works stopped too: then from the receiver). */
void meshcore_gps_link_status(meshcore_gps_link_status_t *out);
/* A line for Options when nothing comes from the module (the Tab5 wiring);
 * NULL: none. Borrowed. */
void meshcore_gps_link_set_hint(const char *hint);
const char *meshcore_gps_link_hint(void);
/* Called with the UTC time of the module (seconds since 1970), at most once a
 * minute, when its fix carries a date: the clock of the device may follow. */
void meshcore_gps_link_set_time_hook(void (*hook)(int64_t epoch));
/* One step of the timer, for tests. */
void meshcore_gps_link_poll(void);
#endif
