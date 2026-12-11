#ifndef MESHCORE_GEO_FILTER_H
#define MESHCORE_GEO_FILTER_H
/* Steady position for the screen from raw GPS fixes. A GPS that does not
 * move still wanders a few metres from one fix to the next: shown as it is,
 * the marker and the map's recentring move at each fix. While stationary
 * (speed below MESHCORE_GEO_FILTER_MOVING_KMH, or unknown), fixes are
 * averaged; the shown point changes only when the average leaves the noise
 * radius (from the HDOP), and an isolated jump far away is ignored (three in
 * a row: the device really moved). While moving, fixes are shown as they
 * come. Pure C, no allocation. */
#include "meshcore_geo.h"
#include <stdbool.h>

#define MESHCORE_GEO_FILTER_MOVING_KMH 4.0f
#define MESHCORE_GEO_FILTER_WINDOW 60U /* fixes averaged at most */

typedef struct {
    bool has;
    meshcore_geo_point_t shown, average;
    unsigned int count, jumps;
} meshcore_geo_filter_t;

void meshcore_geo_filter_reset(meshcore_geo_filter_t *filter);
/* hdop 0: unknown. speed_kmh < 0: unknown. True when *shown changed (always
 * true for the first fix). Invalid points are ignored (false). */
bool meshcore_geo_filter_feed(meshcore_geo_filter_t *filter, meshcore_geo_point_t fix, float hdop, float speed_kmh,
                              meshcore_geo_point_t *shown);
/* Distance in metres (short distances). */
double meshcore_geo_filter_metres(meshcore_geo_point_t a, meshcore_geo_point_t b);
#endif
