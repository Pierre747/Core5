#define _POSIX_C_SOURCE 200809L
#include "meshcore_sun.h"
#include <math.h>

#define PI 3.14159265358979323846
#define RAD (PI / 180.0)

static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int day_of_year(int y, int m, int d)
{
    static const int before[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    return before[m - 1] + d + (m > 2 && leap(y) ? 1 : 0);
}

bool meshcore_sun_times(double lat, double lon, int year, int month, int day, double *rise, double *set,
                        meshcore_sun_day_t *kind)
{
    if (rise == NULL || set == NULL || kind == NULL || !(lat >= -90.0 && lat <= 90.0) ||
        !(lon >= -180.0 && lon <= 180.0) || month < 1 || month > 12 || day < 1 || day > 31)
        return false;
    /* Fractional year (radians), at noon. */
    double g = 2.0 * PI / (leap(year) ? 366.0 : 365.0) * (day_of_year(year, month, day) - 1);
    double eqtime = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g) - 0.014615 * cos(2 * g) -
                              0.040849 * sin(2 * g));
    double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g) - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g) -
                  0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
    double c = (cos(90.833 * RAD) / (cos(lat * RAD) * cos(decl))) - tan(lat * RAD) * tan(decl);
    *kind = MESHCORE_SUN_NORMAL;
    if (c < -1.0) {
        *kind = MESHCORE_SUN_UP_ALL_DAY;
        *rise = *set = 0.0;
        return true;
    }
    if (c > 1.0) {
        *kind = MESHCORE_SUN_DOWN_ALL_DAY;
        *rise = *set = 0.0;
        return true;
    }
    double ha = acos(c) / RAD; /* degrees */
    double noon = 720.0 - 4.0 * lon - eqtime;
    *rise = noon - 4.0 * ha;
    *set = noon + 4.0 * ha;
    return true;
}

bool meshcore_sun_down(double lat, double lon, time_t utc, bool *down)
{
    struct tm t;
    if (down == NULL || gmtime_r(&utc, &t) == NULL)
        return false;
    double rise, set;
    meshcore_sun_day_t kind;
    if (!meshcore_sun_times(lat, lon, t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, &rise, &set, &kind))
        return false;
    if (kind != MESHCORE_SUN_NORMAL) {
        *down = kind == MESHCORE_SUN_DOWN_ALL_DAY;
        return true;
    }
    double now = t.tm_hour * 60.0 + t.tm_min + t.tm_sec / 60.0;
    /* Far from Greenwich the times leave 0..1440: brought back to the day. */
    rise = fmod(fmod(rise, 1440.0) + 1440.0, 1440.0);
    set = fmod(fmod(set, 1440.0) + 1440.0, 1440.0);
    bool up = rise < set ? now >= rise && now < set : now >= rise || now < set;
    *down = !up;
    return true;
}
