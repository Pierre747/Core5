#ifndef MESHCORE_GPS_H
#define MESHCORE_GPS_H
/* The GPS receiver, between the task reading its serial port (any thread)
 * and the screens (the LVGL thread): bytes go in with meshcore_gps_feed, a
 * consistent copy comes out with meshcore_gps_snapshot. One receiver per
 * program (the module on the M5-Bus of the Tab5). */
#include "meshcore_nmea.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool present;                  /* a checked sentence has arrived since start */
    uint32_t last_sentence_ms;     /* when (clock of the caller of feed) */
    uint32_t last_fix_ms;          /* when the latest good position came */
    meshcore_nmea_fix_t fix;
    uint32_t sentences, rejected;
    uint32_t serial;               /* changes with every accepted sentence */
} meshcore_gps_snapshot_t;

/* Starts over: nothing received. */
void meshcore_gps_reset(void);
/* Bytes from the serial port at now_ms (any clock, the same as the reader's). */
void meshcore_gps_feed(const uint8_t *data, size_t length, uint32_t now_ms);
void meshcore_gps_snapshot(meshcore_gps_snapshot_t *out);
#endif
