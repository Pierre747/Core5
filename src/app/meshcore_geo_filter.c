#include "meshcore_geo_filter.h"
#include <math.h>
#include <string.h>

#define METRES_PER_DEGREE 111320.0

void meshcore_geo_filter_reset(meshcore_geo_filter_t *f)
{
    if (f != NULL)
        memset(f, 0, sizeof(*f));
}

double meshcore_geo_filter_metres(meshcore_geo_point_t a, meshcore_geo_point_t b)
{
    double k = cos((a.latitude + b.latitude) * 0.5 * M_PI / 180.0);
    double dy = (a.latitude - b.latitude) * METRES_PER_DEGREE;
    double dlon = a.longitude - b.longitude;
    if (dlon > 180.0)
        dlon -= 360.0;
    else if (dlon < -180.0)
        dlon += 360.0;
    double dx = dlon * METRES_PER_DEGREE * k;
    return sqrt(dx * dx + dy * dy);
}

/* Expected wander of a stationary fix: HDOP x 4 m, between 5 and 30 m. */
static double noise_m(float hdop)
{
    double r = hdop > 0.0f ? (double)hdop * 4.0 : 10.0;
    return r < 5.0 ? 5.0 : r > 30.0 ? 30.0 : r;
}

static bool show(meshcore_geo_filter_t *f, meshcore_geo_point_t p, meshcore_geo_point_t *shown)
{
    bool changed = !f->has || p.latitude != f->shown.latitude || p.longitude != f->shown.longitude;
    f->shown = p;
    f->has = true;
    if (shown != NULL)
        *shown = p;
    return changed;
}

static bool restart(meshcore_geo_filter_t *f, meshcore_geo_point_t p, meshcore_geo_point_t *shown)
{
    f->average = p;
    f->count = 1;
    f->jumps = 0;
    return show(f, p, shown);
}

bool meshcore_geo_filter_feed(meshcore_geo_filter_t *f, meshcore_geo_point_t fix, float hdop, float speed_kmh,
                              meshcore_geo_point_t *shown)
{
    if (f == NULL || !meshcore_geo_valid(fix))
        return false;
    if (!f->has || speed_kmh >= MESHCORE_GEO_FILTER_MOVING_KMH)
        return restart(f, fix, shown); /* first fix, or moving: as it comes */
    double r = noise_m(hdop);
    if (meshcore_geo_filter_metres(fix, f->average) > 4.0 * r) {
        if (++f->jumps < 3) { /* one odd fix: ignored */
            if (shown != NULL)
                *shown = f->shown;
            return false;
        }
        return restart(f, fix, shown); /* three in a row: moved */
    }
    f->jumps = 0;
    if (f->count < MESHCORE_GEO_FILTER_WINDOW)
        ++f->count;
    double w = 1.0 / (double)f->count; /* running mean, then a sliding one */
    double dlon = fix.longitude - f->average.longitude;
    if (dlon > 180.0)
        dlon -= 360.0;
    else if (dlon < -180.0)
        dlon += 360.0;
    f->average.latitude += (fix.latitude - f->average.latitude) * w;
    f->average.longitude += dlon * w;
    if (f->average.longitude > 180.0)
        f->average.longitude -= 360.0;
    else if (f->average.longitude < -180.0)
        f->average.longitude += 360.0;
    if (meshcore_geo_filter_metres(f->average, f->shown) > r * 0.5)
        return show(f, f->average, shown);
    if (shown != NULL)
        *shown = f->shown;
    return false;
}
