/* 1.0.12: sunrise and sunset for the automatic night vision (SUN). */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_prefs.h"
#include "app/meshcore_sun.h"
#include <math.h>
#include <stdio.h>
#include <time.h>

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static time_t utc(int y, int mo, int d, int h, int mi)
{
    /* Days since 1970 (civil from days, Howard Hinnant's algorithm). */
    int yy = y - (mo <= 2);
    int era = (yy >= 0 ? yy : yy - 399) / 400;
    unsigned yoe = (unsigned)(yy - era * 400);
    unsigned doy = (unsigned)((153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = (long)era * 146097 + (long)doe - 719468;
    return (time_t)(days * 86400L + h * 3600L + mi * 60L);
}

int main(void)
{
    double rise, set;
    meshcore_sun_day_t kind;
    /* Marmande, 1 January 2027: about 07:38 and 16:24 UTC (08:38 and 17:24 in France). */
    CHECK(meshcore_sun_times(44.50, 0.165, 2027, 1, 1, &rise, &set, &kind) && kind == MESHCORE_SUN_NORMAL);
    CHECK(fabs(rise - (7 * 60 + 38)) <= 6 && fabs(set - (16 * 60 + 24)) <= 6);
    /* 21 June: about 04:14 and 19:46 UTC. */
    CHECK(meshcore_sun_times(44.50, 0.165, 2027, 6, 21, &rise, &set, &kind) && kind == MESHCORE_SUN_NORMAL);
    CHECK(fabs(rise - (4 * 60 + 14)) <= 6 && fabs(set - (19 * 60 + 46)) <= 6);
    /* Polar night and day (Svalbard). */
    CHECK(meshcore_sun_times(78.2, 15.6, 2027, 1, 1, &rise, &set, &kind) && kind == MESHCORE_SUN_DOWN_ALL_DAY);
    CHECK(meshcore_sun_times(78.2, 15.6, 2027, 6, 21, &rise, &set, &kind) && kind == MESHCORE_SUN_UP_ALL_DAY);
    CHECK(!meshcore_sun_times(91.0, 0, 2027, 1, 1, &rise, &set, &kind) && !meshcore_sun_times(0, 0, 2027, 13, 1, &rise, &set, &kind));
    CHECK(!meshcore_sun_times(44.5, 0.1, 2027, 1, 1, NULL, &set, &kind));
    bool down = false;
    CHECK(meshcore_sun_down(44.50, 0.165, utc(2027, 1, 1, 3, 0), &down) && down);   /* 04:00 in France */
    CHECK(meshcore_sun_down(44.50, 0.165, utc(2027, 1, 1, 12, 0), &down) && !down); /* 13:00 */
    CHECK(meshcore_sun_down(44.50, 0.165, utc(2027, 1, 1, 17, 30), &down) && down); /* 18:30 */
    /* Far east (Tokyo): sunrise before 00:00 UTC, the day brought back. */
    CHECK(meshcore_sun_down(35.68, 139.69, utc(2027, 1, 1, 3, 0), &down) && !down);  /* noon there */
    CHECK(meshcore_sun_down(35.68, 139.69, utc(2027, 1, 1, 15, 0), &down) && down);  /* midnight there */
    CHECK(meshcore_sun_down(78.2, 15.6, utc(2027, 1, 1, 12, 0), &down) && down);
    CHECK(!meshcore_sun_down(44.5, 0.1, 0, NULL));
    /* The hours (prefs): 21:00 to 07:00 by default, across midnight. */
    meshcore_prefs_t p;
    meshcore_prefs_defaults(&p);
    CHECK(p.night_auto == MESHCORE_NIGHT_AUTO_OFF && p.night_from == 21 * 60 && p.night_to == 7 * 60);
    CHECK(meshcore_prefs_night_hours_at(&p, 22 * 60) && meshcore_prefs_night_hours_at(&p, 3 * 60) &&
          !meshcore_prefs_night_hours_at(&p, 7 * 60) && !meshcore_prefs_night_hours_at(&p, 12 * 60));
    p.night_from = 8 * 60;
    p.night_to = 9 * 60;
    CHECK(meshcore_prefs_night_hours_at(&p, 8 * 60 + 30) && !meshcore_prefs_night_hours_at(&p, 9 * 60));
    p.night_to = p.night_from;
    CHECK(!meshcore_prefs_night_hours_at(&p, 8 * 60) && !meshcore_prefs_night_hours_at(NULL, 0));
    /* Written and read back; an unknown mode ignored. */
    meshcore_prefs_defaults(&p);
    p.night_auto = MESHCORE_NIGHT_AUTO_SUN;
    p.night_from = 20 * 60 + 30;
    char text[1024];
    CHECK(meshcore_prefs_write(&p, text, sizeof(text)) > 0);
    meshcore_prefs_t q;
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, text) > 0 && q.night_auto == MESHCORE_NIGHT_AUTO_SUN && q.night_from == 20 * 60 + 30);
    CHECK(meshcore_prefs_read(&q, "night_auto=moon\n") == 0 && q.night_auto == MESHCORE_NIGHT_AUTO_SUN);
    q.night_auto = 7;
    meshcore_prefs_sanitize(&q);
    CHECK(q.night_auto == MESHCORE_NIGHT_AUTO_OFF);
    if (failures == 0)
        printf("meshcore_sun: ok\n");
    return failures == 0 ? 0 : 1;
}
