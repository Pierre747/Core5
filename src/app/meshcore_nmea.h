#ifndef MESHCORE_NMEA_H
#define MESHCORE_NMEA_H
/* NMEA 0183 (up to 4.1) from a GPS receiver, as the M5Stack GPS v2.1 module
 * on the Tab5 M5-Bus sends it: bytes in, the current fix out.
 *
 * Only checked sentences count: a "*hh" checksum is required and must match;
 * anything malformed, too long or out of range is dropped and counted. RMC
 * gives the position, the UTC date and time, speed and course; GGA the
 * position, satellites used, HDOP and altitude; GSV the satellites in view,
 * per system (0.8.0). Any talker (GP, GN, GL, GA, GB, BD, GQ, GI). Nothing
 * here allocates. */
#include "meshcore_geo.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_NMEA_LINE_MAX 120 /* 82 in the standard; some receivers go past it */

typedef struct {
    bool valid;                    /* the latest RMC or GGA says the position is good */
    meshcore_geo_point_t point;    /* the latest good position */
    uint8_t satellites;            /* used in the fix (GGA), 0: unknown */
    float hdop;                    /* horizontal dilution (GGA), 0: unknown */
    bool has_altitude;
    float altitude_m;              /* above mean sea level (GGA) */
    bool has_motion;
    float speed_kmh, course_deg;   /* RMC; the course only means something when moving */
    bool has_time;                 /* RMC with a date: UTC below */
    uint16_t year;
    uint8_t month, day, hour, minute, second;
    uint8_t in_view[8];            /* GSV, per talker (GP, GN, GL, GA, GB, BD, GQ, GI) */
} meshcore_nmea_fix_t;

/* Satellites in view, every system together (GSV), 0: unknown. BD and GB
 * are the same system (BeiDou): the larger of the two counts. */
unsigned int meshcore_nmea_in_view(const meshcore_nmea_fix_t *fix);

typedef struct {
    char line[MESHCORE_NMEA_LINE_MAX + 1];
    size_t length;
    bool in_sentence, too_long;
    meshcore_nmea_fix_t fix;
    uint32_t sentences;            /* accepted (any type) */
    uint32_t rejected;             /* bad checksum, malformed, too long */
} meshcore_nmea_t;

void meshcore_nmea_init(meshcore_nmea_t *nmea);
/* Bytes as they come from the serial port, in any pieces. Returns how many
 * sentences were accepted. */
unsigned int meshcore_nmea_feed(meshcore_nmea_t *nmea, const uint8_t *data, size_t length);
/* One sentence, "$" to the checksum, without CR LF. False if refused. */
bool meshcore_nmea_sentence(meshcore_nmea_t *nmea, const char *sentence);

/* UTC date and time of a fix as seconds since 1970, or -1. */
int64_t meshcore_nmea_epoch(const meshcore_nmea_fix_t *fix);
#endif
