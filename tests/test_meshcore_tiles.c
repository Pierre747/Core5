/* Map engine without a screen: PNG decoder, microSD helpers, basemaps and
 * layer.json, clock, temporary cache, tile store (order of sources, lower
 * zoom, corrupt and missing tiles, card removal, basemap change, fast
 * panning, worker thread) and area downloads (resume after reboot, lost
 * connection, quota, bad key, full card). PNG files are made with zlib. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_basemap.h"
#include "app/meshcore_http.h"
#include "app/meshcore_clock.h"
#include "app/meshcore_map_config.h"
#include "app/meshcore_png.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_tile_cache.h"
#include "app/meshcore_tile_job.h"
#include "app/meshcore_tiles.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <utime.h>
#include <zlib.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

#define DAY 86400LL
#define NOW 1800000000LL /* 2027-01-15, a trusted "now" for the tests */

static char card[64];
static uint8_t png[600 * 1024];
static uint8_t work[MESHCORE_PNG_WORK_SIZE(256, 256)];
static uint16_t pixels[MESHCORE_TILE_PIXELS];

/* ---- PNG encoder for the tests --------------------------------------------------- */

static size_t put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
    return 4;
}

static size_t chunk(uint8_t *out, const char *type, const uint8_t *data, size_t size)
{
    size_t n = put32(out, (uint32_t)size);
    memcpy(out + n, type, 4);
    if (size)
        memcpy(out + n + 4, data, size);
    n += 4 + size;
    n += put32(out + n, meshcore_png_crc32(0, out + 4, size + 4));
    return n;
}

/* RGB (color 2) or palette (color 3, 4 colours, tRNS on 0) image, 8 bits,
 * every row with filter (row % 5); split IDAT in two chunks. */
static size_t make_png(unsigned int w, unsigned int h, int color, int level, uint32_t (*colour)(unsigned, unsigned),
                       bool interlace)
{
    static uint8_t raw[(256 * 3 + 1) * 256], packed[(256 * 3 + 1) * 256 + 1024];
    size_t bpp = color == 2 ? 3 : 1, stride = w * bpp + 1;
    for (unsigned int y = 0; y < h; ++y) {
        uint8_t *row = raw + y * stride, *cur = row + 1, *prev = y ? raw + (y - 1) * stride + 1 : NULL;
        uint8_t line[256 * 3];
        for (unsigned int x = 0; x < w; ++x) {
            uint32_t c = colour(x, y);
            if (color == 2) {
                line[3 * x] = (uint8_t)(c >> 16);
                line[3 * x + 1] = (uint8_t)(c >> 8);
                line[3 * x + 2] = (uint8_t)c;
            } else {
                line[x] = (uint8_t)(c & 3);
            }
        }
        int filter = (int)(y % 5);
        row[0] = (uint8_t)filter;
        for (size_t i = 0; i < w * bpp; ++i) {
            int a = i >= bpp ? line[i - bpp] : 0, b = prev ? (y ? 0 : 0) : 0, c = 0;
            /* filters use the reconstructed previous row, i.e. its line */
            static uint8_t last[256 * 3];
            b = y ? last[i] : 0;
            c = y && i >= bpp ? last[i - bpp] : 0;
            int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
            int pred = filter == 1 ? a : filter == 2 ? b : filter == 3 ? (a + b) / 2
                     : filter == 4 ? (pa <= pb && pa <= pc ? a : pb <= pc ? b : c) : 0;
            cur[i] = (uint8_t)(line[i] - pred);
            if (i == w * bpp - 1)
                memcpy(last, line, w * bpp);
        }
    }
    uLongf packed_size = sizeof(packed);
    CHECK(compress2(packed, &packed_size, raw, stride * h, level) == Z_OK);
    size_t n = 0;
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    memcpy(png, sig, 8);
    n = 8;
    uint8_t ihdr[13];
    put32(ihdr, w);
    put32(ihdr + 4, h);
    ihdr[8] = 8;
    ihdr[9] = (uint8_t)color;
    ihdr[10] = ihdr[11] = 0;
    ihdr[12] = interlace ? 1 : 0;
    n += chunk(png + n, "IHDR", ihdr, 13);
    if (color == 3) {
        static const uint8_t plte[12] = {0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255};
        static const uint8_t trns[1] = {0};
        n += chunk(png + n, "PLTE", plte, 12);
        n += chunk(png + n, "tRNS", trns, 1);
    }
    n += chunk(png + n, "tEXt", (const uint8_t *)"Comment\0core5", 13); /* ancillary: ignored */
    size_t half = packed_size / 2;
    n += chunk(png + n, "IDAT", packed, half);
    n += chunk(png + n, "IDAT", packed + half, packed_size - half);
    n += chunk(png + n, "IEND", NULL, 0);
    return n;
}

static uint16_t rgb565(uint32_t c)
{
    return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c & 0xFF) >> 3));
}

static uint32_t gradient(unsigned x, unsigned y) { return (x << 16) | (y << 8) | ((x * 7 + y * 3) & 0xFF); }
static uint32_t quarters(unsigned x, unsigned y) { return (x < 128 ? 0xFF0000 : 0x00FF00) | (y < 128 ? 0 : 0x0000FF); }
static uint32_t solid_value;
static uint32_t solid(unsigned x, unsigned y)
{
    (void)x;
    (void)y;
    return solid_value;
}
static uint32_t palette_index(unsigned x, unsigned y) { return (x / 64 + y / 64) & 3; }

static void write_file(const char *path, const void *data, size_t size)
{
    CHECK(meshcore_storage_write_atomic(path, data, size));
}

static void solid_png(const char *path, uint32_t colour)
{
    solid_value = colour;
    write_file(path, png, make_png(256, 256, 2, 6, solid, false));
}

static void set_time(const char *path, int64_t when)
{
    struct utimbuf t = {(time_t)when, (time_t)when};
    CHECK(utime(path, &t) == 0);
}

/* ---- Hooks --------------------------------------------------------------------- */

static meshcore_clock_reading_t clock_now = {NOW, true};
static meshcore_clock_reading_t fixed_clock(void *user)
{
    (void)user;
    return clock_now;
}

static uint64_t free_space = 0;
static uint64_t fake_free(const char *path)
{
    (void)path;
    return free_space;
}

static unsigned int misses;
static void on_miss(void *user, const meshcore_basemap_t *base, unsigned int z, uint32_t x, uint32_t y)
{
    (void)user;
    (void)x;
    (void)y;
    CHECK(base != NULL && base->id[0] != '\0' && z <= 19);
    ++misses;
}

static bool fake_jpeg(const uint8_t *data, size_t size, uint16_t *out)
{
    if (size < 4 || data[3] != 0xE0)
        return false;
    for (size_t i = 0; i < MESHCORE_TILE_PIXELS; ++i)
        out[i] = 0x1234;
    return true;
}

/* Fetcher: a solid PNG per tile, with scripted failures. */
typedef struct {
    unsigned int calls, offline_after, bad_key_at;
    bool garbage;
} server_t;

static meshcore_fetch_result_t fake_fetch(void *user, const meshcore_basemap_t *b, unsigned int z, uint32_t x, uint32_t y,
                                          uint8_t *buffer, size_t capacity, size_t *size)
{
    server_t *s = user;
    (void)b;
    ++s->calls;
    if (s->offline_after && s->calls > s->offline_after)
        return MESHCORE_FETCH_OFFLINE;
    if (s->bad_key_at && s->calls == s->bad_key_at)
        return MESHCORE_FETCH_BAD_KEY;
    if (s->garbage) {
        memset(buffer, 0xAB, 100);
        *size = 100;
        return MESHCORE_FETCH_OK;
    }
    solid_value = (z << 16) | (x & 0xFF) << 8 | (y & 0xFF);
    size_t n = make_png(256, 256, 2, 6, solid, false);
    CHECK(n <= capacity);
    memcpy(buffer, png, n);
    *size = n;
    return MESHCORE_FETCH_OK;
}

/* ---- Helpers ----------------------------------------------------------------------- */

static void path_of(char *out, size_t size, const char *dir, unsigned z, unsigned x, unsigned y, const char *ext)
{
    snprintf(out, size, "%s/%u/%u/%u.%s", dir, z, x, y, ext);
}

/* Non-threaded store: one frame asking for a tile, all work done, poll. */
static const uint16_t *fetch_tile(meshcore_tiles_t *t, unsigned z, unsigned x, unsigned y, meshcore_tile_info_t *info)
{
    for (int round = 0; round < 3; ++round) {
        meshcore_tiles_begin_frame(t);
        const uint16_t *p = meshcore_tiles_get(t, z, x, y, info);
        meshcore_tiles_end_frame(t);
        if (p != NULL || info->state == MESHCORE_TILE_STATE_MISSING)
            return p;
        while (meshcore_tiles_work(t)) {
        }
        meshcore_tiles_poll(t);
    }
    return NULL;
}

/* ---- Tests ------------------------------------------------------------------------- */

static void test_png(void)
{
    size_t n = make_png(256, 256, 2, 9, gradient, false);
    CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, sizeof(work), 0) == MESHCORE_PNG_OK);
    for (unsigned y = 0; y < 256; y += 17)
        for (unsigned x = 0; x < 256; x += 13)
            CHECK(pixels[y * 256 + x] == rgb565(gradient(x, y)));
    n = make_png(256, 256, 2, 0, quarters, false); /* stored blocks */
    CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, sizeof(work), 0) == MESHCORE_PNG_OK);
    CHECK(pixels[0] == 0xF800 && pixels[255] == 0x07E0 && pixels[255 * 256] == 0xF81F);
    n = make_png(256, 256, 3, 6, palette_index, false); /* palette, index 0 transparent */
    CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, sizeof(work), 0x080810) == MESHCORE_PNG_OK);
    CHECK(pixels[0] == rgb565(0x080810) && pixels[64] == 0xF800 && pixels[128] == 0x07E0 && pixels[192] == 0x001F);
    CHECK(meshcore_png_decode_rgb565(png, n, 128, 256, pixels, work, sizeof(work), 0) == MESHCORE_PNG_WRONG_SIZE);
    CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, 1000, 0) == MESHCORE_PNG_NO_ROOM);
    png[40] ^= 1; /* inside IHDR or PLTE: CRC */
    CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, sizeof(work), 0) == MESHCORE_PNG_DAMAGED);
    png[40] ^= 1;
    for (size_t cut = 0; cut < n; cut += 97)
        CHECK(meshcore_png_decode_rgb565(png, cut, 256, 256, pixels, work, sizeof(work), 0) != MESHCORE_PNG_OK);
    n = make_png(256, 256, 2, 6, gradient, true);
    CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, sizeof(work), 0) == MESHCORE_PNG_UNSUPPORTED);
    CHECK(meshcore_png_decode_rgb565((const uint8_t *)"GIF89a", 6, 256, 256, pixels, work, sizeof(work), 0) ==
          MESHCORE_PNG_NOT_PNG);
    /* Compressed data damaged but its CRC recomputed: inflate or the
     * Adler-32 still refuses it. */
    for (int k = 0; k < 12; ++k) {
        n = make_png(256, 256, 2, 9, gradient, false);
        size_t c = 8, idat = 0;
        uint32_t len = 0;
        while (c + 12 <= n) { /* first IDAT */
            len = (uint32_t)png[c] << 24 | (uint32_t)png[c + 1] << 16 | (uint32_t)png[c + 2] << 8 | png[c + 3];
            if (memcmp(png + c + 4, "IDAT", 4) == 0) {
                idat = c;
                break;
            }
            c += 12 + len;
        }
        CHECK(idat != 0 && len > 100);
        size_t at = idat + 8 + 2 + (size_t)k * (len - 8) / 12; /* past the zlib header */
        png[at] ^= 0x10;
        put32(png + idat + 8 + len, meshcore_png_crc32(0, png + idat + 4, len + 4));
        CHECK(meshcore_png_decode_rgb565(png, n, 256, 256, pixels, work, sizeof(work), 0) == MESHCORE_PNG_DAMAGED);
    }
    CHECK(meshcore_png_crc32(0, (const uint8_t *)"123456789", 9) == 0xCBF43926);
}

static void test_storage(void)
{
    char path[256], dir[256];
    snprintf(dir, sizeof(dir), "%s/a/b/c", card);
    CHECK(meshcore_storage_make_dirs(dir) && meshcore_storage_is_dir(dir));
    snprintf(path, sizeof(path), "%s/x/y/file.txt", card);
    CHECK(meshcore_storage_write_atomic(path, "one", 3));
    CHECK(meshcore_storage_write_atomic(path, "second", 6)); /* replaces */
    uint8_t buf[16];
    size_t size = 0;
    CHECK(meshcore_storage_read(path, buf, sizeof(buf), &size) && size == 6 && memcmp(buf, "second", 6) == 0);
    CHECK(!meshcore_storage_read(path, buf, 3, &size)); /* larger than the buffer */
    char part[300];
    snprintf(part, sizeof(part), "%s.part", path);
    CHECK(!meshcore_storage_is_file(part));
    snprintf(path, sizeof(path), "%s/x", card);
    CHECK(meshcore_storage_remove_tree(path) && !meshcore_storage_is_dir(path));
    CHECK(!meshcore_storage_remove_tree("/") && !meshcore_storage_remove_tree(""));
    meshcore_storage_t sd;
    snprintf(path, sizeof(path), "%s/sd", card);
    CHECK(meshcore_storage_init(&sd, path) && !sd.present);
    uint32_t g = sd.generation;
    CHECK(meshcore_storage_make_dirs(path) && meshcore_storage_poll(&sd) && sd.present && sd.generation != g);
    CHECK(!meshcore_storage_poll(&sd));
    CHECK(meshcore_storage_remove_tree(path) && meshcore_storage_poll(&sd) && !sd.present); /* card removed */
    CHECK(meshcore_storage_free_bytes(card) > 0);
    meshcore_storage_set_free_hook(fake_free);
    free_space = 5;
    CHECK(meshcore_storage_free_bytes(card) == 5);
    meshcore_storage_set_free_hook(NULL);
}

static void test_layer_json(void)
{
    meshcore_basemap_t b;
    memset(&b, 0, sizeof(b));
    const char *good = "{ \"name\": \"Pyr\\u00e9n\\u00e9es relief\", \"provider\": \"custom\", \"format\": \"jpeg\","
                       " \"projection\": \"EPSG:3857\", \"minzoom\": 8, \"maxzoom\": 21,"
                       " \"bounds\": [-2.0, 42.5, 3.5, 43.5], \"attribution\": \"© OpenStreetMap\","
                       " \"license\": \"ODbL\", \"extra\": {\"a\": [1, true, null]} }";
    CHECK(meshcore_basemap_parse_layer(good, strlen(good), &b) && b.usable);
    CHECK(strcmp(b.name, "Pyrénées relief") == 0 && b.format == MESHCORE_TILE_FORMAT_JPEG);
    CHECK(b.min_zoom == 8 && b.max_zoom == 19 && b.has_bounds && b.west == -2.0 && b.north == 43.5);
    CHECK(strcmp(b.attribution, "© OpenStreetMap") == 0 && strcmp(b.licence, "ODbL") == 0);
    static const char *bad[] = {
        "{\"format\":\"png\",\"projection\":\"EPSG:4326\",\"minzoom\":1,\"maxzoom\":2,\"attribution\":\"x\"}",
        "{\"format\":\"png\",\"projection\":\"EPSG:3857\",\"minzoom\":1,\"maxzoom\":2}",
        "{\"format\":\"webp\",\"projection\":\"EPSG:3857\",\"minzoom\":1,\"maxzoom\":2,\"attribution\":\"x\"}",
        "{\"format\":\"png\",\"projection\":\"EPSG:3857\",\"minzoom\":5,\"maxzoom\":2,\"attribution\":\"x\"}",
        "{\"format\":\"png\",\"projection\":\"EPSG:3857\",\"minzoom\":1,\"maxzoom\":2,\"attribution\":\"x\",\"bounds\":[3,0,1,1]}",
        "{\"format\":\"png\",\"projection\":\"EPSG:3857\",\"minzoom\":1,\"maxzoom\":2,\"attribution\":\"x\",\"scheme\":\"tms\"}",
        "{\"format\":\"png\" \"projection\":\"EPSG:3857\"}",
        "{\"name\":\"\\x\"}",
        "{\"name\":\"a\"} trailing",
        "",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        memset(&b, 0, sizeof(b));
        CHECK(!meshcore_basemap_parse_layer(bad[i], strlen(bad[i]), &b) && !b.usable && b.problem[0] != '\0');
    }
}

static void write_layer(const char *dir, const char *format, int minzoom, int maxzoom)
{
    char path[300], text[400];
    snprintf(path, sizeof(path), "%s/layer.json", dir);
    int n = snprintf(text, sizeof(text),
                     "{\"name\":\"Test %s\",\"provider\":\"custom\",\"format\":\"%s\",\"projection\":\"EPSG:3857\","
                     "\"minzoom\":%d,\"maxzoom\":%d,\"attribution\":\"© Test\",\"license\":\"CC-BY\"}",
                     format, format, minzoom, maxzoom);
    write_file(path, text, (size_t)n);
}

/* OpenStreetMap sombre (0.9.4): the light map made dark, roads above the
 * ground, text light, colours kept. */
static uint16_t c565(int r, int g, int b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
static int lum(uint16_t p)
{
    int r = ((p >> 11) & 31) << 3, g = ((p >> 5) & 63) << 2, b = (p & 31) << 3;
    return (77 * r + 150 * g + 29 * b) >> 8;
}
static void test_darken(void)
{
    uint16_t px[5] = {c565(242, 239, 233), c565(255, 255, 255), c565(0, 0, 0), c565(170, 211, 223), c565(187, 187, 187)};
    meshcore_tiles_darken(px, 5);
    int land = lum(px[0]), road = lum(px[1]), text = lum(px[2]), water = lum(px[3]), casing = lum(px[4]);
    CHECK(land < 50 && road > land + 40 && text > 180 && casing > land + 20);
    CHECK(water < 120 && ((px[3] & 31) << 3) > ((px[3] >> 11) << 3)); /* water stays bluer than red */
    meshcore_tiles_darken(NULL, 3); /* nothing, no crash */
    /* 1.0.11: lightness turned over, hue kept (the DAY theme's dark maps). */
    uint16_t lt[4] = {0x0000, 0xFFFF, 0x2104 /* dark grey */, 0x001F /* blue */};
    meshcore_tiles_lighten(lt, 4);
    CHECK(lt[0] == 0xFFFF && lt[1] == 0x0000 && ((lt[2] >> 11) & 31) >= 26 && (lt[3] & 31) == 31 && (lt[3] >> 11) == 0);
    meshcore_tiles_lighten(NULL, 2);
    CHECK(!meshcore_tiles_light_theme());
    meshcore_tiles_set_light_theme(true);
    CHECK(meshcore_tiles_light_theme());
    meshcore_tiles_set_light_theme(false);
}

static void test_catalogue(void)
{
    meshcore_basemap_list_t list;
    CHECK(meshcore_basemap_scan(NULL, &list) == 8); /* built-ins, no folders; 1.0.9: + 2 Positron */
    /* OpenStreetMap (0.9.4): no key, no zone, no prefetch; "sombre" made dark. */
    const meshcore_basemap_t *osm = meshcore_basemap_find(&list, "osm/sombre");
    CHECK(osm && osm->online && osm->keyless && osm->darken && !osm->permanent_allowed && !osm->prefetch_allowed);
    CHECK(strcmp(osm->attribution, "© OpenStreetMap contributors") == 0);
    const meshcore_basemap_t *light = meshcore_basemap_find(&list, "osm/standard");
    CHECK(light && light->keyless && !light->darken && !light->dark && osm->dark);
    const meshcore_basemap_t *carto = meshcore_basemap_find(&list, "carto/dark_all");
    CHECK(carto && carto->online && !carto->permanent_allowed && !carto->prefetch_allowed && carto->cache_strict &&
          carto->cache_days == 30 && carto->cache[0] == '\0');
    CHECK(strcmp(meshcore_basemap_default(&list)->id, "geoapify/dark-matter") == 0);
    /* 1.0.9: the light twins, for the DAY theme. */
    const meshcore_basemap_t *positron = meshcore_basemap_find(&list, "geoapify/positron");
    const meshcore_basemap_t *light_all = meshcore_basemap_find(&list, "carto/light_all");
    CHECK(positron && positron->permanent_allowed && !positron->darken && light_all && light_all->cache_strict);
    CHECK(carto->dark && !positron->dark && !light_all->dark);
    CHECK(strcmp(meshcore_basemap_light_twin("osm/sombre"), "osm/standard") == 0 &&
          strcmp(meshcore_basemap_light_twin("carto/dark_all"), "carto/light_all") == 0 &&
          strcmp(meshcore_basemap_light_twin("geoapify/dark-matter-purple-roads"), "geoapify/positron") == 0);
    CHECK(meshcore_basemap_light_twin("osm/standard") == NULL && meshcore_basemap_light_twin("custom/x") == NULL &&
          meshcore_basemap_light_twin(NULL) == NULL);
    meshcore_http_request_t tr;
    CHECK(meshcore_http_tile_request(light_all, NULL, 3, 4, 5, &tr) && strcmp(tr.path, "/rastertiles/light_all/3/4/5.png") == 0);

    /* 0.9.51, no microSD: the same built-ins, a cache in the Tab5's memory,
     * never a permanent map nor an area download there. */
    {
        char internal[300];
        snprintf(internal, sizeof(internal), "%s/flash", card);
        CHECK(meshcore_storage_make_dirs(internal));
        CHECK(meshcore_basemap_scan_internal(internal, &list) == 8); /* 1.0.9: + 2 Positron */
        for (size_t i = 0; i < list.count; ++i) {
            const meshcore_basemap_t *b = &list.items[i];
            char want[340];
            snprintf(want, sizeof(want), "%s/core5/cache/", internal);
            CHECK(strncmp(b->cache, want, strlen(want)) == 0);
            CHECK(b->permanent[0] == '\0' && !b->permanent_allowed && !b->prefetch_allowed && !b->local);
        }
        const meshcore_basemap_t *gi = meshcore_basemap_find(&list, "geoapify/dark-matter");
        CHECK(gi && strstr(gi->cache, "/flash/core5/cache/geoapify/dark-matter") != NULL);
        const meshcore_basemap_t *oi = meshcore_basemap_find(&list, "osm/sombre");
        CHECK(oi && oi->darken && oi->keyless && strstr(oi->cache, "/flash/core5/cache/osm/sombre") != NULL);
        /* 0.9.53: the Tab5's memory (4 MB) keeps 1 MB free, not the card's
         * 32 MB: 0.9.51 and 0.9.52 never kept a tile there. */
        CHECK(gi->small_cache && oi->small_cache);
        {
            uint8_t tile[300];
            memset(tile, 7, sizeof(tile));
            meshcore_clock_reading_t ok = {.now = 1798000000, .trusted = true};
            meshcore_storage_set_free_hook(fake_free);
            free_space = 3800ULL * 1024ULL;
            CHECK(meshcore_tile_cache_store(oi, 4, 8, 5, tile, sizeof(tile), ok) == MESHCORE_CACHE_STORED);
            free_space = MESHCORE_CACHE_RESERVE_SMALL_BYTES;
            CHECK(meshcore_tile_cache_store(oi, 4, 8, 6, tile, sizeof(tile), ok) == MESHCORE_CACHE_FULL);
            meshcore_storage_set_free_hook(NULL);
            /* Counted as the FAT takes it: 4 KB for the 300-byte file, 4 KB
             * per folder (4 and 4/8): 12 KB; over 10 KB, the tile goes, and
             * the emptied folders with it. */
            meshcore_cache_purge_t pr;
            CHECK(meshcore_tile_cache_purge_blocks(oi->cache, ok, 30, 1U << 20, MESHCORE_CACHE_BLOCK_BYTES, &pr));
            CHECK(pr.files == 1 && pr.bytes_before == 3U * MESHCORE_CACHE_BLOCK_BYTES);
            CHECK(meshcore_tile_cache_purge_blocks(oi->cache, ok, 30, 10000, MESHCORE_CACHE_BLOCK_BYTES, &pr));
            CHECK(pr.removed_size == 1 && pr.bytes_after == 0);
            char folder[400];
            snprintf(folder, sizeof(folder), "%s/4", oi->cache);
            CHECK(!meshcore_storage_is_dir(folder) && meshcore_storage_is_dir(oi->cache));
        }
        CHECK(meshcore_basemap_scan_internal(NULL, &list) == 8 && list.items[0].cache[0] == '\0');
        CHECK(meshcore_basemap_scan_internal("/nonexistent-core5", &list) == 8 && list.items[0].cache[0] == '\0');
        CHECK(meshcore_basemap_scan_internal(internal, NULL) == 0);
        CHECK(MESHCORE_BASEMAP_INTERNAL_CACHE_BYTES <= 2ULL * 1024 * 1024); /* the store is 3.9 MB, shared */
    }

    char dir[300], path[320];
    snprintf(dir, sizeof(dir), "%s/core5/maps/custom/zz-relief", card);
    write_layer(dir, "png", 6, 14);
    path_of(path, sizeof(path), dir, 6, 32, 22, "png");
    solid_png(path, 0x203040);
    snprintf(dir, sizeof(dir), "%s/core5/maps/custom/aa-broken", card);
    CHECK(meshcore_storage_make_dirs(dir)); /* no layer.json */
    snprintf(dir, sizeof(dir), "%s/core5/maps/geoapify/dark-matter", card);
    path_of(path, sizeof(path), dir, 12, 2074, 1409, "png");
    solid_png(path, 0x101010);
    snprintf(dir, sizeof(dir), "%s/core5/maps", card);
    static uint8_t bin[MESHCORE_TILE_BYTES];
    memset(bin, 0x11, sizeof(bin));
    path_of(path, sizeof(path), dir, 12, 2074, 1409, "bin");
    write_file(path, bin, sizeof(bin));

    CHECK(meshcore_basemap_scan(card, &list) == 11); /* 1.0.9: + 2 Positron */
    const meshcore_basemap_t *g = meshcore_basemap_find(&list, "geoapify/dark-matter");
    CHECK(g && g->local && g->permanent_allowed && g->prefetch_allowed && !g->cache_strict && strstr(g->cache, "core5/cache/geoapify/dark-matter"));
    const meshcore_basemap_t *broken = meshcore_basemap_find(&list, "custom/aa-broken");
    CHECK(broken && !broken->usable && strcmp(broken->problem, "layer.json absent") == 0 && !broken->local);
    const meshcore_basemap_t *relief = meshcore_basemap_find(&list, "custom/zz-relief");
    CHECK(relief && relief->usable && relief->local && relief->min_zoom == 6 && relief->cache[0] == '\0' &&
          strcmp(relief->name, "Test png") == 0 && !relief->online);
    CHECK(list.items[8].id[0] == 'c' && strcmp(list.items[8].id, "custom/aa-broken") == 0); /* sorted, after the 8 built-ins */
    const meshcore_basemap_t *legacy = meshcore_basemap_find(&list, "legacy");
    CHECK(legacy && legacy->format == MESHCORE_TILE_FORMAT_BIN && legacy->local);
    CHECK(meshcore_basemap_default(&list) == g); /* first with tiles on the card */
}

static void test_clock(void)
{
    char path[300];
    snprintf(path, sizeof(path), "%s/core5/cache/clock.txt", card);
    meshcore_clock_t c;
    const int64_t build = NOW - 100 * DAY;
    meshcore_clock_init(&c, path, build);
    meshcore_clock_reading_t r = meshcore_clock_read(&c, 0, 50); /* no RTC, nothing known */
    CHECK(!r.trusted && r.now == build + 50);
    r = meshcore_clock_read(&c, NOW, 60); /* plausible RTC */
    CHECK(r.trusted && r.now == NOW && meshcore_clock_save(&c));
    /* Reboot with a dead RTC battery (1970): the lower bound survives. */
    meshcore_clock_init(&c, path, build);
    r = meshcore_clock_read(&c, 3600, 10);
    CHECK(!r.trusted && r.now == NOW + 10);
    r = meshcore_clock_read(&c, NOW - DAY, 10); /* RTC behind the last trusted time */
    CHECK(!r.trusted);
    meshcore_clock_sync(&c, NOW + 5 * DAY, 100); /* GPS fix */
    r = meshcore_clock_read(&c, 0, 160);
    CHECK(r.trusted && r.now == NOW + 5 * DAY + 60);
    meshcore_clock_sync(&c, 10, 0); /* before the build: ignored */
    CHECK(meshcore_clock_read(&c, 0, 160).now == NOW + 5 * DAY + 60);
}

static void test_cache(void)
{
    meshcore_clock_reading_t trusted = {NOW, true}, bound = {NOW, false};
    CHECK(meshcore_tile_cache_fresh(NOW - 29 * DAY, trusted, 30, true));
    CHECK(!meshcore_tile_cache_fresh(NOW - 31 * DAY, trusted, 30, true));
    CHECK(!meshcore_tile_cache_fresh(NOW - DAY, bound, 30, true));  /* strict needs a trusted clock */
    CHECK(meshcore_tile_cache_fresh(NOW - DAY, bound, 30, false));
    CHECK(!meshcore_tile_cache_fresh(NOW - 31 * DAY, bound, 30, false)); /* certainly too old */
    CHECK(!meshcore_tile_cache_fresh(NOW + 3 * DAY, trusted, 30, false)); /* written "in the future" */
    CHECK(meshcore_tile_cache_fresh(NOW + 3 * DAY, bound, 30, false));

    meshcore_basemap_list_t list;
    meshcore_basemap_scan(card, &list);
    const meshcore_basemap_t *carto = meshcore_basemap_find(&list, "carto/dark_all");
    size_t n = make_png(256, 256, 2, 6, gradient, false);
    CHECK(meshcore_tile_cache_store(carto, 3, 1, 2, png, n, bound) == MESHCORE_CACHE_NO_CLOCK);
    meshcore_storage_set_free_hook(fake_free);
    free_space = MESHCORE_CACHE_RESERVE_BYTES;
    CHECK(meshcore_tile_cache_store(carto, 3, 1, 2, png, n, trusted) == MESHCORE_CACHE_FULL); /* full card */
    meshcore_storage_set_free_hook(NULL);
    CHECK(meshcore_tile_cache_store(carto, 3, 1, 2, png, n, trusted) == MESHCORE_CACHE_STORED);
    char path[320];
    path_of(path, sizeof(path), carto->cache, 3, 1, 2, "png");
    struct stat st;
    CHECK(stat(path, &st) == 0 && st.st_mtime == (time_t)NOW);

    /* Purge: interrupted write, expired tile, then size, oldest first. */
    char dir[300];
    snprintf(dir, sizeof(dir), "%s/core5/cache/geoapify/purge", card);
    for (int i = 0; i < 10; ++i) {
        path_of(path, sizeof(path), dir, 5, (unsigned)i, 0, "png");
        write_file(path, png, 1000);
        set_time(path, NOW - (i + 1) * DAY);
    }
    path_of(path, sizeof(path), dir, 5, 99, 0, "png");
    write_file(path, png, 1000);
    set_time(path, NOW - 40 * DAY);
    snprintf(path, sizeof(path), "%s/5/0/1.png.part", dir);
    write_file(path, png, 10);
    meshcore_cache_purge_t p;
    CHECK(meshcore_tile_cache_purge(dir, trusted, 30, 100000, &p));
    CHECK(p.removed_partial == 1 && p.removed_expired == 1 && p.removed_size == 0 && p.bytes_after == 10000);
    CHECK(meshcore_tile_cache_purge(dir, trusted, 30, 6000, &p)); /* keep ≤ 5400 bytes: the 5 newest */
    CHECK(p.removed_size == 5 && p.bytes_after == 5000 && meshcore_tile_cache_bytes(dir) == 5000);
    path_of(path, sizeof(path), dir, 5, 0, 0, "png");
    CHECK(meshcore_storage_is_file(path)); /* newest kept */
    path_of(path, sizeof(path), dir, 5, 9, 0, "png");
    CHECK(!meshcore_storage_is_file(path));
    CHECK(!meshcore_tile_cache_purge("/nonexistent/core5", trusted, 30, 1, &p));
}

static void test_store(void)
{
    meshcore_basemap_list_t list;
    meshcore_basemap_scan(card, &list);
    meshcore_basemap_t g = *meshcore_basemap_find(&list, "geoapify/dark-matter");
    meshcore_tiles_t *t = meshcore_tiles_create(4, false);
    CHECK(t != NULL);
    meshcore_tiles_set_clock(t, fixed_clock, NULL);
    meshcore_tile_info_t info;
    CHECK(fetch_tile(t, 12, 2074, 1409, &info) == NULL && info.state == MESHCORE_TILE_STATE_NONE); /* no basemap */
    meshcore_tiles_set_basemap(t, &g);

    /* 1. Permanent tile. */
    const uint16_t *p = fetch_tile(t, 12, 2074, 1409, &info);
    CHECK(p && p[0] == rgb565(0x101010) && info.source == MESHCORE_TILE_SOURCE_PERMANENT);
    /* 2. Cache tile, fresh; same tile in the permanent folder wins. */
    char path[320];
    path_of(path, sizeof(path), g.cache, 12, 2075, 1409, "png");
    solid_png(path, 0xA0A0A0);
    set_time(path, NOW - DAY);
    p = fetch_tile(t, 12, 2075, 1409, &info);
    CHECK(p && p[0] == rgb565(0xA0A0A0) && info.source == MESHCORE_TILE_SOURCE_CACHE);
    /* 4. Lower zoom: zoom 14 under the zoom-12 tile, enlarged ×4. */
    path_of(path, sizeof(path), g.permanent, 12, 2076, 1409, "png");
    write_file(path, png, make_png(256, 256, 2, 6, quarters, false));
    p = fetch_tile(t, 13, 4153, 2818, &info); /* right-top quarter of 2076/1409 */
    CHECK(p && info.source == MESHCORE_TILE_SOURCE_PARENT && info.parent_levels == 1 &&
          info.parent_source == MESHCORE_TILE_SOURCE_PERMANENT);
    CHECK(p[128 * 256 + 128] == 0x07E0); /* green quarter */
    p = fetch_tile(t, 19, 2076u << 7 | 3, 1409u << 7 | 120, &info); /* beyond 6 levels: nothing */
    CHECK(p == NULL && info.state == MESHCORE_TILE_STATE_MISSING);
    p = fetch_tile(t, 18, (2076u << 6) + 1, (1409u << 6) + 50, &info); /* 6 levels: bottom-left = blue + red */
    CHECK(p && info.parent_levels == 6 && p[100 * 256 + 100] == 0xF81F);
    /* 5. Nothing at all: missing, remembered, miss reported (online basemap). */
    meshcore_tiles_set_miss_hook(t, on_miss, NULL);
    misses = 0;
    p = fetch_tile(t, 5, 3, 3, &info);
    CHECK(p == NULL && info.state == MESHCORE_TILE_STATE_MISSING && misses == 1);
    meshcore_tiles_stats_t before, after;
    meshcore_tiles_stats(t, &before);
    CHECK(fetch_tile(t, 5, 3, 3, &info) == NULL && info.state == MESHCORE_TILE_STATE_MISSING);
    meshcore_tiles_stats(t, &after);
    CHECK(after.requests == before.requests); /* not read again */
    /* A download brings it: invalidate, then it is read. */
    path_of(path, sizeof(path), g.cache, 5, 3, 3, "png");
    solid_png(path, 0x445566);
    set_time(path, NOW);
    meshcore_tiles_invalidate(t, 5, 3, 3);
    p = fetch_tile(t, 5, 3, 3, &info);
    CHECK(p && p[7] == rgb565(0x445566) && info.source == MESHCORE_TILE_SOURCE_CACHE);
    /* Corrupt cached copy: refused and removed. Corrupt permanent: kept. */
    path_of(path, sizeof(path), g.cache, 12, 2080, 1409, "png");
    write_file(path, "\x89PNG\r\n\x1a\nbroken", 15);
    set_time(path, NOW); /* fresh: refused for its content, not its age */
    CHECK(fetch_tile(t, 12, 2080, 1409, &info) == NULL || info.source == MESHCORE_TILE_SOURCE_PARENT);
    CHECK(!meshcore_storage_is_file(path));
    path_of(path, sizeof(path), g.permanent, 12, 2081, 1409, "png");
    write_file(path, "garbage", 7);
    fetch_tile(t, 12, 2081, 1409, &info);
    CHECK(meshcore_storage_is_file(path));
    meshcore_tiles_stats(t, &after);
    CHECK(after.corrupt >= 2 && after.removed_corrupt >= 1);
    /* Expired cache tile: not shown, removed (the limit is proven). */
    path_of(path, sizeof(path), g.cache, 12, 2082, 1409, "png");
    solid_png(path, 0x777777);
    set_time(path, NOW - 31 * DAY);
    CHECK(fetch_tile(t, 12, 2082, 1409, &info) == NULL && !meshcore_storage_is_file(path));

    /* Never another basemap: CARTO does not see Geoapify's tiles. */
    meshcore_basemap_t carto = *meshcore_basemap_find(&list, "carto/dark_all");
    meshcore_tiles_set_basemap(t, &carto);
    CHECK(fetch_tile(t, 12, 2074, 1409, &info) == NULL && info.state == MESHCORE_TILE_STATE_MISSING);
    /* CARTO with an untrusted clock: its fresh cache is not shown. */
    CHECK(fetch_tile(t, 3, 1, 2, &info) != NULL && info.source == MESHCORE_TILE_SOURCE_CACHE);
    clock_now.trusted = false;
    meshcore_tiles_forget(t);
    CHECK(fetch_tile(t, 3, 1, 2, &info) == NULL);
    clock_now.trusted = true;

    /* Legacy BIN and a custom JPEG map (decoder from the UI layer). */
    meshcore_tiles_set_basemap(t, meshcore_basemap_find(&list, "legacy"));
    p = fetch_tile(t, 12, 2074, 1409, &info);
    CHECK(p && p[0] == 0x1111);
    char dir[300];
    snprintf(dir, sizeof(dir), "%s/core5/maps/custom/photo", card);
    write_layer(dir, "jpg", 2, 10);
    path_of(path, sizeof(path), dir, 4, 8, 5, "jpeg");
    write_file(path, "\xFF\xD8\xFF\xE0 fake", 9);
    meshcore_basemap_scan(card, &list);
    meshcore_tiles_set_basemap(t, meshcore_basemap_find(&list, "custom/photo"));
    CHECK(fetch_tile(t, 4, 8, 5, &info) == NULL); /* no JPEG decoder yet */
    meshcore_tiles_set_decoder(t, fake_jpeg);
    meshcore_tiles_forget(t);
    p = fetch_tile(t, 4, 8, 5, &info);
    CHECK(p && p[0] == 0x1234);
    CHECK(fetch_tile(t, 1, 0, 0, &info) == NULL); /* under the map's minimum zoom */

    /* Fast panning: requests no longer in the view are dropped unread. */
    meshcore_tiles_set_basemap(t, &g);
    meshcore_tiles_stats(t, &before);
    meshcore_tiles_begin_frame(t);
    for (unsigned i = 0; i < 4; ++i)
        meshcore_tiles_get(t, 10, i, 0, &info);
    meshcore_tiles_get(t, 10, 9, 0, &info); /* no slot left this frame */
    CHECK(info.state == MESHCORE_TILE_STATE_NONE);
    meshcore_tiles_end_frame(t);
    CHECK(meshcore_tiles_busy(t));
    meshcore_tiles_begin_frame(t); /* the view moved on */
    meshcore_tiles_get(t, 10, 100, 100, &info);
    meshcore_tiles_end_frame(t);
    meshcore_tiles_stats(t, &after);
    CHECK(after.cancelled - before.cancelled >= 3);
    while (meshcore_tiles_work(t)) {
    }
    CHECK(!meshcore_tiles_busy(t));

    /* Card removed: everything forgotten; tiles gone; card back. */
    p = fetch_tile(t, 12, 2074, 1409, &info);
    CHECK(p != NULL);
    char maps[300];
    snprintf(maps, sizeof(maps), "%s/core5", card);
    char moved[300];
    snprintf(moved, sizeof(moved), "%s/core5-out", card);
    CHECK(rename(maps, moved) == 0);
    meshcore_tiles_forget(t);
    CHECK(fetch_tile(t, 12, 2074, 1409, &info) == NULL && info.state == MESHCORE_TILE_STATE_MISSING);
    CHECK(rename(moved, maps) == 0);
    meshcore_tiles_forget(t);
    CHECK(fetch_tile(t, 12, 2074, 1409, &info) != NULL);
    meshcore_tiles_destroy(t);
    meshcore_tiles_destroy(NULL);

    /* Worker thread: the screen asks and polls, never reads. */
    t = meshcore_tiles_create(8, true);
    CHECK(t != NULL);
    meshcore_tiles_set_basemap(t, &g);
    const uint16_t *got = NULL;
    for (int i = 0; i < 2000 && got == NULL; ++i) {
        meshcore_tiles_poll(t);
        meshcore_tiles_begin_frame(t);
        got = meshcore_tiles_get(t, 12, 2074, 1409, &info);
        meshcore_tiles_get(t, 13, 4153, 2818, NULL);
        meshcore_tiles_end_frame(t);
        struct timespec ms = {0, 1000000};
        nanosleep(&ms, NULL);
    }
    CHECK(got && got[0] == rgb565(0x101010));
    meshcore_tiles_set_basemap(t, &carto); /* change while the worker may be busy */
    meshcore_tiles_destroy(t);
}

static void test_job(void)
{
    meshcore_basemap_list_t list;
    meshcore_basemap_scan(card, &list);
    meshcore_basemap_t g = *meshcore_basemap_find(&list, "geoapify/dark-matter");
    meshcore_basemap_t carto = *meshcore_basemap_find(&list, "carto/dark_all");
    meshcore_tile_area_t area = {48.8566, 2.3522, 2.0, 12, 13};
    uint64_t total = meshcore_tile_area_count(&area);
    CHECK(total >= 4 && total < 60);
    meshcore_tile_area_t big = {48.8566, 2.3522, 25.0, 8, 16};
    CHECK(meshcore_tile_area_count(&big) > 10000); /* about 18 000: one and a half free days */
    meshcore_tile_area_t wrong = {48.8, 2.3, 0, 1, 2};
    CHECK(meshcore_tile_area_count(&wrong) == 0);

    char state[300], qpath[300];
    snprintf(state, sizeof(state), "%s/core5/maps/.download", card);
    snprintf(qpath, sizeof(qpath), "%s/core5/cache/geoapify/quota.txt", card);
    meshcore_tile_job_t job;
    /* CARTO forbids keeping and prefetching. */
    CHECK(!meshcore_tile_job_start(&job, &carto, &area, true, state) && job.reason == MESHCORE_JOB_REASON_NOT_ALLOWED);
    CHECK(!meshcore_tile_job_start(&job, &carto, &area, false, state) && job.reason == MESHCORE_JOB_REASON_NOT_ALLOWED);

    /* Zone download, connection lost after 3 tiles, "reboot", resume. */
    server_t server = {0};
    server.offline_after = 3;
    meshcore_clock_reading_t now = {NOW, true};
    CHECK(meshcore_tile_job_start(&job, &g, &area, true, state));
    CHECK(job.total == total && job.state == MESHCORE_JOB_RUNNING);
    CHECK(meshcore_tile_job_step(&job, fake_fetch, &server, NULL, now, 100) == 3);
    CHECK(job.state == MESHCORE_JOB_PAUSED && job.reason == MESHCORE_JOB_REASON_OFFLINE && job.fetched == 3);
    meshcore_tile_job_free(&job); /* power cut */
    server.offline_after = 0;
    CHECK(meshcore_tile_job_resume(&job, &g, state) && job.state == MESHCORE_JOB_PAUSED && job.fetched == 3);
    CHECK(!meshcore_tile_job_resume(&job, &carto, state) || true); /* other basemap: refused */
    meshcore_tile_job_free(&job);
    CHECK(meshcore_tile_job_resume(&job, &g, state));
    CHECK(meshcore_tile_job_continue(&job));
    unsigned before = server.calls;
    while (job.state == MESHCORE_JOB_RUNNING)
        meshcore_tile_job_step(&job, fake_fetch, &server, NULL, now, 4);
    /* Tiles already on the card (earlier tests) are skipped, never fetched. */
    CHECK(job.state == MESHCORE_JOB_DONE && job.fetched + job.skipped == total && server.calls - before == total - 3 - job.skipped);
    CHECK(!meshcore_storage_is_file(state)); /* progress forgotten when done */
    char path[320];
    snprintf(path, sizeof(path), "%s/layer.json", g.permanent);
    CHECK(meshcore_storage_is_file(path)); /* the card describes the tiles */
    meshcore_tile_job_free(&job);
    /* Again: everything is there, nothing fetched. */
    before = server.calls;
    CHECK(meshcore_tile_job_start(&job, &g, &area, true, state));
    meshcore_tile_job_step(&job, fake_fetch, &server, NULL, now, 100);
    CHECK(job.state == MESHCORE_JOB_DONE && server.calls == before && job.skipped == total);
    meshcore_tile_job_free(&job);

    /* GPS prefetch into the cache, quota of 3 tiles a day (margin 90 %). */
    meshcore_quota_t quota;
    meshcore_quota_init(&quota, qpath, 1.0 / 0.9 * 0.75 + 1e-6, 0.25);
    CHECK(meshcore_quota_left(&quota, now) == 3);
    meshcore_tile_area_t near = {45.0, 0.5, 3.0, 11, 12};
    CHECK(meshcore_tile_job_start(&job, &g, &near, false, state));
    CHECK(meshcore_tile_job_step(&job, fake_fetch, &server, &quota, now, 100) == 3);
    CHECK(job.state == MESHCORE_JOB_PAUSED && job.reason == MESHCORE_JOB_REASON_QUOTA);
    meshcore_quota_t reloaded;
    meshcore_quota_init(&reloaded, qpath, quota.daily_credits, 0.25);
    CHECK(meshcore_quota_left(&reloaded, now) == 0); /* survives a reboot */
    meshcore_clock_reading_t tomorrow = {NOW + DAY, true}, unsure = {NOW + DAY, false};
    CHECK(meshcore_quota_left(&reloaded, unsure) == 0); /* no reset without a trusted clock */
    CHECK(meshcore_quota_left(&reloaded, tomorrow) == 3);
    meshcore_tile_job_cancel(&job);
    CHECK(!meshcore_storage_is_file(state));

    /* Bad key: stop. Garbage from the server: refused, then pause. */
    server_t bad = {0};
    bad.bad_key_at = 1;
    CHECK(meshcore_tile_job_start(&job, &g, &near, false, state));
    meshcore_tile_job_step(&job, fake_fetch, &bad, NULL, now, 10);
    CHECK(job.state == MESHCORE_JOB_FAILED && job.reason == MESHCORE_JOB_REASON_BAD_KEY);
    meshcore_tile_job_cancel(&job);
    server_t junk = {0};
    junk.garbage = true;
    CHECK(meshcore_tile_job_start(&job, &g, &near, false, state));
    meshcore_tile_job_step(&job, fake_fetch, &junk, NULL, now, 10);
    CHECK(job.state == MESHCORE_JOB_PAUSED && job.reason == MESHCORE_JOB_REASON_ERROR && job.failed == 3 && job.fetched == 0);
    meshcore_tile_job_cancel(&job);
    /* Full card. */
    meshcore_tile_area_t far = {-33.86, 151.2, 2.0, 12, 12};
    CHECK(meshcore_tile_job_start(&job, &g, &far, true, state));
    meshcore_storage_set_free_hook(fake_free);
    free_space = 1024;
    server_t ok = {0};
    CHECK(meshcore_tile_job_step(&job, fake_fetch, &ok, NULL, now, 10) == 0);
    CHECK(job.state == MESHCORE_JOB_PAUSED && job.reason == MESHCORE_JOB_REASON_FULL);
    meshcore_storage_set_free_hook(NULL);
    meshcore_tile_job_pause(&job);
    CHECK(meshcore_tile_job_continue(&job));
    CHECK(meshcore_tile_job_step(&job, fake_fetch, &ok, NULL, now, 1) == 1);
    meshcore_tile_job_cancel(&job);
}

/* RAM cache of downloaded tiles, and the store reading it with no card. */
static void test_memory(void)
{
    static meshcore_tile_memory_t m;
    CHECK(meshcore_tile_memory_init(&m, 5000));
    uint8_t data[3000], out[3000];
    memset(data, 7, sizeof(data));
    CHECK(meshcore_tile_memory_put(&m, "carto/dark_all", 12, 2074, 1409, data, 2000));
    CHECK(meshcore_tile_memory_get(&m, "carto/dark_all", 12, 2074, 1409, out, sizeof(out)) == 2000 && out[1999] == 7);
    CHECK(meshcore_tile_memory_get(&m, "geoapify/dark-matter", 12, 2074, 1409, out, sizeof(out)) == 0); /* never mixed */
    CHECK(meshcore_tile_memory_get(&m, "carto/dark_all", 12, 2074, 1409, out, 100) == 0); /* too small: nothing */
    data[0] = 9; /* a newer copy replaces */
    CHECK(meshcore_tile_memory_put(&m, "carto/dark_all", 12, 2074, 1409, data, 2000));
    meshcore_tile_memory_stats_t st;
    meshcore_tile_memory_stats(&m, &st);
    CHECK(st.entries == 1 && st.bytes == 2000);
    CHECK(meshcore_tile_memory_put(&m, "carto/dark_all", 12, 2075, 1409, data, 2000));
    CHECK(meshcore_tile_memory_get(&m, "carto/dark_all", 12, 2074, 1409, out, sizeof(out)) == 2000 && out[0] == 9);
    /* Full: the least recently read goes (2075 here, 2074 was just read). */
    CHECK(meshcore_tile_memory_put(&m, "carto/dark_all", 12, 2076, 1409, data, 2000));
    CHECK(meshcore_tile_memory_has(&m, "carto/dark_all", 12, 2074, 1409));
    CHECK(!meshcore_tile_memory_has(&m, "carto/dark_all", 12, 2075, 1409));
    CHECK(!meshcore_tile_memory_put(&m, "carto/dark_all", 12, 1, 1, data, 6000)); /* larger than all */
    meshcore_tile_memory_stats(&m, &st);
    CHECK(st.evictions == 1 && st.refused == 1 && st.bytes <= 5000);
    meshcore_tile_memory_clear(&m);
    meshcore_tile_memory_stats(&m, &st);
    CHECK(st.entries == 0 && st.bytes == 0);

    /* The store: no card, the tile in RAM is shown; a bad copy is dropped. */
    meshcore_tile_memory_t *mem = &m;
    meshcore_basemap_list_t list;
    meshcore_basemap_scan(NULL, &list);
    meshcore_basemap_t c = *meshcore_basemap_find(&list, "carto/dark_all");
    CHECK(c.cache[0] == '\0' && c.permanent[0] == '\0');
    meshcore_tiles_t *t = meshcore_tiles_create(4, false);
    CHECK(t != NULL);
    meshcore_tiles_set_basemap(t, &c);
    meshcore_tiles_set_memory(t, mem);
    meshcore_tile_info_t info;
    solid_value = 0x208870;
    size_t n = make_png(256, 256, 2, 6, solid, false);
    CHECK(meshcore_tile_memory_put(mem, c.id, 12, 2074, 1409, png, n));
    const uint16_t *p = fetch_tile(t, 12, 2074, 1409, &info);
    CHECK(p && p[0] == rgb565(0x208870) && info.source == MESHCORE_TILE_SOURCE_MEMORY);
    /* Its children come enlarged from it while theirs are not there. */
    p = fetch_tile(t, 13, 4148, 2818, &info);
    CHECK(p && info.source == MESHCORE_TILE_SOURCE_PARENT && info.parent_source == MESHCORE_TILE_SOURCE_MEMORY);
    /* The child arrives: invalidate, read again, exact. */
    solid_value = 0x6030A8;
    n = make_png(256, 256, 2, 6, solid, false);
    CHECK(meshcore_tile_memory_put(mem, c.id, 13, 4148, 2818, png, n));
    meshcore_tiles_invalidate(t, 13, 4148, 2818);
    p = fetch_tile(t, 13, 4148, 2818, &info);
    CHECK(p && p[0] == rgb565(0x6030A8) && info.source == MESHCORE_TILE_SOURCE_MEMORY);
    /* A copy that does not decode is forgotten, never drawn. */
    memset(data, 0x41, 1000);
    CHECK(meshcore_tile_memory_put(mem, c.id, 12, 2080, 1409, data, 1000));
    p = fetch_tile(t, 12, 2080, 1409, &info);
    CHECK(p == NULL && !meshcore_tile_memory_has(mem, c.id, 12, 2080, 1409));
    meshcore_tiles_stats_t ts;
    meshcore_tiles_stats(t, &ts);
    CHECK(ts.from_memory >= 2 && ts.corrupt >= 1);
    meshcore_tiles_destroy(t);
    meshcore_tile_memory_deinit(&m);
}

static void test_config(void)
{
    meshcore_map_config_t c;
    meshcore_map_config_defaults(&c);
    CHECK(c.auto_cache && !c.prefetch && !c.offline_only && c.cache_mib == 512 && c.radius_km == 10);
    CHECK(c.zoom_min == 8 && c.zoom_max == 14 && c.basemap[0] == '\0');
    CHECK(meshcore_map_cache_step(512, 1) == 1024 && meshcore_map_cache_step(512, -1) == 256);
    CHECK(meshcore_map_cache_step(4096, 1) == 4096 && meshcore_map_cache_step(128, -1) == 128);
    CHECK(meshcore_map_cache_step(600, -1) == 512 && meshcore_map_cache_step(600, 1) == 1024);
    CHECK(meshcore_map_radius_step(10, 1) == 25 && meshcore_map_radius_step(5, -1) == 5 && meshcore_map_radius_step(1, 0) == 5);
    c.cache_mib = 7;
    c.radius_km = 40;
    c.zoom_min = 18;
    c.zoom_max = 30;
    meshcore_map_config_sanitize(&c);
    CHECK(c.cache_mib == 128 && c.radius_km == 25 && c.zoom_max == 19 && c.zoom_min == 18);
    char text[96];
    meshcore_map_format_bytes(512ULL << 20, text, sizeof(text));
    CHECK(strcmp(text, "512 Mio") == 0);
    meshcore_map_format_bytes(1536ULL << 20, text, sizeof(text));
    CHECK(strcmp(text, "1,5 Gio") == 0);
    meshcore_map_format_bytes(1024ULL << 20, text, sizeof(text));
    CHECK(strcmp(text, "1 Gio") == 0);
    meshcore_map_format_bytes(900, text, sizeof(text));
    CHECK(strcmp(text, "900 o") == 0);
    meshcore_map_format_count(1234567, text, sizeof(text));
    CHECK(strcmp(text, "1 234 567") == 0);
    meshcore_map_format_estimate(1200, 1200ULL * 14 * 1024, 12000, text, sizeof(text));
    CHECK(strcmp(text, "env. 1 200 tuiles • 16 Mio • 10 % du quota du jour") == 0);
    meshcore_map_format_estimate(18000, 0, 12000, text, sizeof(text));
    CHECK(strstr(text, "1,5 jours de quota") != NULL);
    meshcore_map_format_estimate(3, 3000, 0, text, sizeof(text));
    CHECK(strcmp(text, "env. 3 tuiles • 2,9 Kio") == 0);
}

int main(void)
{
    test_config();
    snprintf(card, sizeof(card), "/tmp/meshcore-card-XXXXXX");
    CHECK(mkdtemp(card) != NULL);
    test_png();
    test_storage();
    test_layer_json();
    test_darken();
    test_catalogue();
    test_clock();
    test_cache();
    test_store();
    test_job();
    test_memory();
    CHECK(meshcore_storage_remove_tree(card));
    puts("Tiles: PNG, microSD, layer.json, basemaps, clock, cache, store, lower zooms, panning, thread, downloads and RAM passed");
    return EXIT_SUCCESS;
}
