#include "meshcore_tzauto.h"
#include "meshcore_prefs.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

/* Outlines as (latitude, longitude) corners, drawn on paper maps with a
 * margin at sea; checked first to last (the British Isles and Portugal
 * before the larger continental outline that overlaps them). */
typedef struct {
    double lat, lon;
} corner_t;

typedef struct {
    const char *zone; /* id in meshcore_prefs_timezone() */
    const corner_t *corners;
    size_t count;
} outline_t;

#define N(a) (sizeof(a) / sizeof((a)[0]))

/* Great Britain, Northern Ireland, Ireland, the Channel Islands and the
 * Isle of Man; away from Normandy, Picardy and the Pas-de-Calais: west of
 * 2° W only from 49.1° N (Jersey), then above 50.3° N, 50.75° N from 1° E,
 * 51.2° N from 1.5° E. */
static const corner_t british_isles[] = {
    {49.1, -11.5}, {49.1, -2.0}, {49.8, -2.0}, {50.3, -1.0}, {50.3, 1.0}, {50.75, 1.0},
    {50.75, 1.5},  {51.2, 1.5},  {51.2, 2.0},  {61.5, 2.0},  {61.5, -11.5},
};

/* Mainland Portugal: the Minho in the north, the Spanish border in the
 * east (Bragança, Elvas, the Guadiana). */
static const corner_t portugal[] = {
    {36.8, -9.9}, {42.2, -9.9}, {42.15, -8.2}, {41.95, -7.2}, {41.98, -6.55}, {41.6, -6.2}, {41.0, -6.85},
    {40.3, -6.85}, {39.65, -7.05}, {39.0, -7.2}, {38.2, -6.95}, {37.55, -7.5}, {37.15, -7.4}, {36.8, -7.4},
};

static const corner_t canaries[] = {{27.3, -18.6}, {29.7, -18.6}, {29.7, -13.0}, {27.3, -13.0}};
static const corner_t madeira[] = {{32.3, -17.6}, {33.3, -17.6}, {33.3, -16.0}, {32.3, -16.0}};

/* Continental Europe on Paris time: from Gibraltar along the Atlantic to
 * Norway's North Cape, down the Swedish-Finnish border and the Gulf of
 * Bothnia, west of Åland, Kaliningrad, Lithuania, Belarus and Ukraine, west
 * of Romania, Bulgaria and Greece, then the Ionian Sea and north of Tunisia
 * and Algeria; Morocco left out. */
static const corner_t central_europe[] = {
    {35.9, -10.0}, {44.0, -10.0}, {49.0, -6.0},  {51.5, 2.0},   {53.5, 3.0},   {55.3, 7.5},   {58.0, 4.5},
    {62.0, 4.5},   {66.0, 12.0},  {69.0, 15.0},  {71.3, 26.0},  {70.2, 31.2},  {69.75, 30.9}, {69.05, 28.95}, {70.1, 27.9},  {69.4, 25.8},
    {68.9, 22.4},  {69.05, 20.6},
    {68.4, 22.3},  {65.8, 24.15}, {60.5, 19.3},  {59.5, 19.3},  {56.0, 19.0},  {54.45, 19.6}, {54.4, 22.8},
    {53.9, 23.5},  {52.3, 23.9},  {50.4, 24.1},  {49.0, 22.9},  {48.4, 22.9},  {47.0, 22.0},  {46.1, 20.3},
    {45.2, 21.4},  {44.6, 22.5},  {43.0, 23.0},  {41.3, 22.9},  {40.85, 21.0}, {40.0, 20.6},  {39.6, 19.9},
    {38.5, 18.5},  {35.5, 15.0},  {36.7, 12.0},  {37.5, 9.5},   {38.0, 7.5},   {38.0, 3.0},   {37.5, 0.0},
    {36.0, -2.0},  {35.9, -5.5},
};

/* Eastern time in North America: Florida to Maine, Ontario and Quebec. */
static const corner_t us_east[] = {{24.3, -84.5}, {50.0, -84.5}, {50.0, -67.0}, {44.0, -67.0}, {24.3, -78.0}};
static const corner_t antilles[] = {{10.0, -64.0}, {19.0, -64.0}, {19.0, -59.0}, {10.0, -59.0}};
static const corner_t guiana[] = {{1.5, -55.5}, {6.5, -55.5}, {6.5, -51.0}, {1.5, -51.0}};
static const corner_t reunion[] = {{-22.0, 54.5}, {-20.0, 54.5}, {-20.0, 56.5}, {-22.0, 56.5}};
static const corner_t new_caledonia[] = {{-23.5, 162.0}, {-18.0, 162.0}, {-18.0, 169.5}, {-23.5, 169.5}};
static const corner_t polynesia[] = {{-28.0, -155.0}, {-7.0, -155.0}, {-7.0, -134.0}, {-28.0, -134.0}};

static const outline_t outlines[] = {
    {"Europe/London", british_isles, N(british_isles)},
    {"Europe/Lisbon", portugal, N(portugal)},
    {"Europe/Lisbon", canaries, N(canaries)},
    {"Europe/Lisbon", madeira, N(madeira)},
    {"Europe/Paris", central_europe, N(central_europe)},
    {"America/Toronto", us_east, N(us_east)},
    {"America/Martinique", antilles, N(antilles)},
    {"America/Cayenne", guiana, N(guiana)},
    {"Indian/Reunion", reunion, N(reunion)},
    {"Pacific/Noumea", new_caledonia, N(new_caledonia)},
    {"Pacific/Tahiti", polynesia, N(polynesia)},
};

/* Even-odd rule, latitude as y and longitude as x (no outline crosses
 * the 180th meridian). */
static bool inside(const corner_t *c, size_t n, double lat, double lon)
{
    bool in = false;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        if ((c[i].lat > lat) != (c[j].lat > lat)) {
            double x = c[j].lon + (lat - c[j].lat) * (c[i].lon - c[j].lon) / (c[i].lat - c[j].lat);
            if (lon < x)
                in = !in;
        }
    }
    return in;
}

int meshcore_tzauto_zone(double lat, double lon)
{
    if (!isfinite(lat) || !isfinite(lon) || lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0)
        return -1;
    for (size_t i = 0; i < N(outlines); ++i) {
        if (!inside(outlines[i].corners, outlines[i].count, lat, lon))
            continue;
        for (size_t z = 0; z < meshcore_prefs_timezone_count(); ++z)
            if (strcmp(meshcore_prefs_timezone(z)->id, outlines[i].zone) == 0)
                return (int)z;
        return -1;
    }
    return -1;
}
