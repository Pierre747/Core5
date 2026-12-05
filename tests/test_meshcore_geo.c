/* Web Mercator, default centre by language, offline tile store (files,
 * header, cache, misses). */
#include "app/meshcore_geo.h"
#include "app/meshcore_tiles.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

static void write_tile(const char *root, unsigned int z, unsigned int x, unsigned int y, bool header, uint16_t value,
                       size_t size_override)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%u", root, z);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/%u/%u", root, z, x);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/%u/%u/%u.bin", root, z, x, y);
    FILE *f = fopen(path, "wb");
    CHECK(f);
    if (header) {
        static const uint8_t h[12] = {'C', '5', 'T', '1', 0x00, 0x01, 0x00, 0x01, 1, 0, 0, 0};
        CHECK(fwrite(h, 1, sizeof(h), f) == sizeof(h));
    }
    size_t pixels = size_override ? size_override / 2 : MESHCORE_TILE_PIXELS;
    for (size_t i = 0; i < pixels; ++i) {
        uint8_t b[2] = {(uint8_t)(value & 0xFF), (uint8_t)(value >> 8)};
        CHECK(fwrite(b, 1, 2, f) == 2);
    }
    fclose(f);
}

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

    /* Store over a folder: hits, misses remembered, LRU eviction. */
    char root[] = "/tmp/meshcore-tiles-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    write_tile(root, 12, 2074, 1409, true, 0xF800, 0);
    write_tile(root, 12, 2075, 1409, false, 0x07E0, 0);
    write_tile(root, 12, 2076, 1409, true, 0x001F, 1000); /* truncated */
    write_tile(root, 12, 2077, 1409, false, 0xFFFF, 0);
    meshcore_tiles_t tiles;
    CHECK(!meshcore_tiles_init(&tiles, root, 0));
    CHECK(meshcore_tiles_init(&tiles, root, 2));
    CHECK(meshcore_tiles_has_zoom(&tiles, 12) && !meshcore_tiles_has_zoom(&tiles, 13));
    const uint16_t *a = meshcore_tiles_get(&tiles, 12, 2074, 1409);
    CHECK(a != NULL && a[0] == 0xF800 && a[MESHCORE_TILE_PIXELS - 1] == 0xF800 && tiles.loads == 1);
    CHECK(meshcore_tiles_get(&tiles, 12, 2074, 1409) == a && tiles.loads == 1); /* cached */
    const uint16_t *b = meshcore_tiles_get(&tiles, 12, 2075, 1409);
    CHECK(b != NULL && b[123] == 0x07E0 && tiles.loads == 2);
    CHECK(meshcore_tiles_get(&tiles, 12, 2076, 1409) == NULL && tiles.failures == 1); /* truncated: refused */
    CHECK(meshcore_tiles_get(&tiles, 12, 2076, 1409) == NULL && tiles.loads == 3);   /* miss remembered */
    CHECK(meshcore_tiles_get(&tiles, 12, 9, 9) == NULL && meshcore_tiles_get(&tiles, 12, 4096, 0) == NULL);
    CHECK(meshcore_tiles_get(&tiles, 18, 0, 0) == NULL);
    CHECK(meshcore_tiles_get(&tiles, 12, 2074, 1409) == a); /* a used last: b is the oldest */
    const uint16_t *d = meshcore_tiles_get(&tiles, 12, 2077, 1409);
    CHECK(d != NULL && d[0] == 0xFFFF && d == b);           /* took b's slot */
    CHECK(meshcore_tiles_get(&tiles, 12, 2074, 1409) == a && a[0] == 0xF800);
    write_tile(root, 12, 2076, 1409, false, 0x001F, 0);       /* repaired on the card */
    CHECK(meshcore_tiles_get(&tiles, 12, 2076, 1409) == NULL); /* still a known miss */
    meshcore_tiles_forget(&tiles);
    const uint16_t *c = meshcore_tiles_get(&tiles, 12, 2076, 1409);
    CHECK(c != NULL && c[0] == 0x001F);
    meshcore_tiles_free(&tiles);
    meshcore_tiles_free(&tiles); /* twice: harmless */
    CHECK(meshcore_tiles_get(&tiles, 12, 2074, 1409) == NULL);
    char long_root[400];
    memset(long_root, 'a', sizeof(long_root) - 1);
    long_root[sizeof(long_root) - 1] = '\0';
    CHECK(!meshcore_tiles_init(&tiles, long_root, 1));
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    puts("Geo: Mercator, capitals, coordinates; tiles: decoding, store, cache and misses passed");
    return EXIT_SUCCESS;
}
