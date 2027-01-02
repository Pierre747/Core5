/* Web Mercator, default centre by language, first tile format (.bin).
 * The tile store itself: test_meshcore_tiles.c. */
#include "app/meshcore_geo.h"
#include "app/meshcore_tiles.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

int main(void)
{
    /* Mercator: Paris is tile 2074/1409 at zoom 12 (OpenStreetMap). */
    const char *city = NULL;
    meshcore_geo_point_t paris = meshcore_geo_capital("fr", &city);
    CHECK(strcmp(city, "Paris") == 0 && fabs(paris.latitude - 48.8566) < 1e-9);
    double x = 0, y = 0;
    CHECK(meshcore_geo_to_pixel(paris, 12, &x, &y));
    CHECK((int)(x / 256) == 2074 && (int)(y / 256) == 1409);
    meshcore_geo_point_t back = meshcore_geo_from_pixel(x, y, 12);
    CHECK(fabs(back.latitude - paris.latitude) < 1e-9 && fabs(back.longitude - paris.longitude) < 1e-9);
    CHECK(meshcore_geo_to_pixel((meshcore_geo_point_t){0, 0}, 0, &x, &y) && fabs(x - 128) < 1e-9 && fabs(y - 128) < 1e-9);
    CHECK(meshcore_geo_to_pixel((meshcore_geo_point_t){89.9, 0}, 3, &x, &y) && fabs(y) < 1e-6); /* clamped to the square */
    CHECK(!meshcore_geo_to_pixel((meshcore_geo_point_t){91, 0}, 3, &x, &y));
    CHECK(!meshcore_geo_to_pixel((meshcore_geo_point_t){0, 181}, 3, &x, &y));
    CHECK(!meshcore_geo_to_pixel((meshcore_geo_point_t){NAN, 0}, 3, &x, &y) && !meshcore_geo_to_pixel(paris, 3, NULL, &y));
    back = meshcore_geo_from_pixel(-128, 128, 0); /* wraps in x: -128 is 128 */
    CHECK(fabs(back.longitude - 0) < 1e-9 && fabs(back.latitude) < 1e-9);
    CHECK(fabs(meshcore_geo_metres_per_pixel(0, 0) - 156543.03) < 0.01);
    CHECK(fabs(meshcore_geo_metres_per_pixel(60, 1) - 156543.03 / 4) < 0.01);
    CHECK(meshcore_geo_world_size(17) == 256.0 * 131072.0);
    /* Capitals by language; unknown or NULL: Paris. */
    CHECK(fabs(meshcore_geo_capital("de", &city).longitude - 13.4050) < 1e-9 && strcmp(city, "Berlin") == 0);
    CHECK(strcmp((meshcore_geo_capital("pt-BR", &city), city), "Lisboa") == 0);
    CHECK(strcmp((meshcore_geo_capital("en_GB", &city), city), "London") == 0);
    CHECK(strcmp((meshcore_geo_capital("xx", &city), city), "Paris") == 0);
    CHECK(strcmp((meshcore_geo_capital(NULL, &city), city), "Paris") == 0);
    CHECK(strcmp((meshcore_geo_capital("f", &city), city), "Paris") == 0);
    CHECK(strcmp((meshcore_geo_capital("fra", &city), city), "Paris") == 0); /* "fr" + "a": not a code */
    char text[MESHCORE_GEO_TEXT_SIZE];
    meshcore_geo_format(paris, text);
    CHECK(strcmp(text, "48.8566 N  2.3522 E") == 0);
    meshcore_geo_format((meshcore_geo_point_t){-33.8688, -151.2093}, text);
    CHECK(strcmp(text, "33.8688 S  151.2093 W") == 0);
    meshcore_geo_format((meshcore_geo_point_t){100, 0}, text);
    CHECK(strcmp(text, "—") == 0);

    /* Tile decoding: raw or with the header; anything else refused. */
    static uint8_t file[MESHCORE_TILE_HEADER + MESHCORE_TILE_BYTES];
    static uint16_t pixels[MESHCORE_TILE_PIXELS];
    memset(file, 0, sizeof(file));
    memcpy(file, "C5T1\x00\x01\x00\x01\x01", 9);
    file[MESHCORE_TILE_HEADER] = 0x34;
    file[MESHCORE_TILE_HEADER + 1] = 0x12;
    CHECK(meshcore_tiles_decode(file, sizeof(file), pixels) && pixels[0] == 0x1234);
    CHECK(meshcore_tiles_decode(file + MESHCORE_TILE_HEADER, MESHCORE_TILE_BYTES, pixels) && pixels[0] == 0x1234);
    file[8] = 2; /* not RGB565 */
    CHECK(!meshcore_tiles_decode(file, sizeof(file), pixels));
    file[8] = 1;
    file[5] = 0x02; /* width 512 */
    CHECK(!meshcore_tiles_decode(file, sizeof(file), pixels));
    file[5] = 0x01;
    CHECK(!meshcore_tiles_decode(file, sizeof(file) - 1, pixels) && !meshcore_tiles_decode(NULL, 0, pixels));

    /* 1.2.2: coordinates inside a message. */
    {
        meshcore_geo_point_t g;
        size_t at = 0, len = 0;
        CHECK(meshcore_geo_find("Rendez-vous ici : 44.49850 N, 0.16600 E !", &g, &at, &len) && at == 18 &&
              len == 21 && fabs(g.latitude - 44.4985) < 1e-9 && fabs(g.longitude - 0.166) < 1e-9);
        CHECK(meshcore_geo_find("https://maps.google.com/?q=44.498512,0.166033&z=15", &g, &at, &len) &&
              fabs(g.latitude - 44.498512) < 1e-9 && fabs(g.longitude - 0.166033) < 1e-9 && len == 18);
        CHECK(meshcore_geo_find("geo:-33.45690,-70.64830", &g, NULL, NULL) && fabs(g.latitude + 33.4569) < 1e-9 &&
              fabs(g.longitude + 70.6483) < 1e-9);
        CHECK(meshcore_geo_find("je suis à 44,4985 0,1660 en forêt", &g, NULL, NULL) && fabs(g.longitude - 0.166) < 1e-9);
        CHECK(meshcore_geo_find("N 44.49850 E 0.16600", &g, &at, NULL) && at == 0);
        CHECK(meshcore_geo_find("33.5000 S 70.2500 W", &g, NULL, NULL) && g.latitude < 0 && g.longitude < 0);
        /* Not positions: too few decimals, a single number, words. */
        CHECK(!meshcore_geo_find("rendez-vous à 14, 30 personnes", &g, NULL, NULL));
        CHECK(!meshcore_geo_find("SNR 12.500 dB et 13.250 dB", &g, NULL, NULL));
        CHECK(!meshcore_geo_find("v1.19.3-1cf8829 build 2026.1203", &g, NULL, NULL));
        CHECK(!meshcore_geo_find("44.49850", &g, NULL, NULL) && !meshcore_geo_find("", &g, NULL, NULL) &&
              !meshcore_geo_find(NULL, &g, NULL, NULL));
        CHECK(!meshcore_geo_find("95.12345, 10.12345", &g, NULL, NULL)); /* beyond the Mercator square */
        char copy[MESHCORE_GEO_TEXT_SIZE];
        meshcore_geo_point_t here = {44.4985, 0.166};
        meshcore_geo_format_copy(here, copy);
        CHECK(meshcore_geo_find(copy, &g, NULL, NULL) && fabs(g.latitude - 44.4985) < 1e-6);
    }
    puts("Geo: Mercator, capitals, coordinates; BIN tile decoding passed");
    /* Distance and bearing (0.9.0, the radar): Marmande to Bordeaux, about
     * 73 km to the north-west; a point due east; and nonsense refused. */
    {
        meshcore_geo_point_t marmande = {44.5000, 0.1650}, bordeaux = {44.8378, -0.5792}, east = {44.5000, 0.2650};
        double d, b;
        CHECK(meshcore_geo_distance(marmande, bordeaux, &d, &b) && d > 68000.0 && d < 72000.0 && b > 295.0 && b < 310.0);
        CHECK(meshcore_geo_distance(marmande, east, &d, &b) && d > 7800.0 && d < 8000.0 && b > 89.0 && b < 91.0);
        CHECK(meshcore_geo_distance(marmande, marmande, &d, NULL) && d < 0.001);
        meshcore_geo_point_t bad = {91.0, 0.0};
        CHECK(!meshcore_geo_distance(marmande, bad, &d, &b));
    }
    return EXIT_SUCCESS;
}
