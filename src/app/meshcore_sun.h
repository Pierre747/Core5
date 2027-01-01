#ifndef MESHCORE_SUN_H
#define MESHCORE_SUN_H

/* Sunrise and sunset (1.0.12, automatic night vision "SUN"): the NOAA
 * solar position formulas (declination and equation of time from the day
 * of the year), the sun's centre at -0.833° (refraction and its radius), as
 * the almanacs give them to a minute or two. Pure C, no LVGL. */

#include <stdbool.h>
#include <time.h>

typedef enum {
    MESHCORE_SUN_NORMAL = 0, /* it rises and sets that day */
    MESHCORE_SUN_UP_ALL_DAY,  /* polar day */
    MESHCORE_SUN_DOWN_ALL_DAY /* polar night */
} meshcore_sun_day_t;

/* Sunrise and sunset in minutes after 00:00 UTC of that UTC date (may fall
 * outside 0..1439 far from Greenwich); false for an impossible place. */
bool meshcore_sun_times(double latitude, double longitude, int year, int month, int day, double *rise_min,
                        double *set_min, meshcore_sun_day_t *kind);
/* Whether the sun is down at utc (seconds since 1970) there. */
bool meshcore_sun_down(double latitude, double longitude, time_t utc, bool *down);

#endif
