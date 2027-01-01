#ifndef MESHCORE_BASEMAP_H
#define MESHCORE_BASEMAP_H
/* Basemaps ("fonds de carte"): what the map can show, where its tiles live
 * on the microSD card and what its provider allows (docs/MAPS.md).
 *
 * Card layout, under the card root:
 *   core5/maps/geoapify/<style>/   permanent Geoapify tiles (+ layer.json)
 *   core5/maps/custom/<name>/      maps the user prepared   (+ layer.json)
 *   core5/maps/<z>/<x>/<y>.bin     first CORE5 format, still read ("legacy")
 *   core5/cache/carto/<style>/     temporary CARTO tiles   (30 days at most)
 *   core5/cache/geoapify/<style>/  temporary Geoapify tiles
 *   core5/cache/osm/<style>/       temporary OpenStreetMap tiles (0.9.4)
 * Tiles: <z>/<x>/<y>.<png|jpg|jpeg|bin>, 256 × 256, EPSG:3857, XYZ.
 *
 * One basemap never borrows tiles from another: its permanent folder, then
 * its own cache, then (phase 2) its own server. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_BASEMAP_MAX 16
#define MESHCORE_BASEMAP_DIR_SIZE 200
#define MESHCORE_BASEMAP_MAX_ZOOM 19

typedef enum {
    MESHCORE_PROVIDER_LEGACY = 0, /* core5/maps/<z>/<x>/<y>.bin */
    MESHCORE_PROVIDER_CUSTOM,
    MESHCORE_PROVIDER_GEOAPIFY,
    MESHCORE_PROVIDER_CARTO,
    /* 0.9.4: tile.openstreetmap.org, without a key: the map works out of
     * the box. Its tile policy forbids offline and bulk downloads (no zone,
     * no prefetch) and asks for the attribution on the map. */
    MESHCORE_PROVIDER_OSM,
} meshcore_provider_t;

typedef enum {
    MESHCORE_TILE_FORMAT_BIN = 1,
    MESHCORE_TILE_FORMAT_PNG = 2,
    MESHCORE_TILE_FORMAT_JPEG = 4,
} meshcore_tile_format_t;

typedef struct {
    char id[48];            /* "geoapify/dark-matter", "custom/pyrenees", "legacy", "carto/dark_all" */
    char name[48];
    meshcore_provider_t provider;
    char style[32];         /* server style, "" for local maps */
    unsigned int format;    /* the tile format named by layer.json (one bit) */
    unsigned int min_zoom, max_zoom;
    bool has_bounds;
    double west, south, east, north;
    char attribution[128];  /* must stay visible while the map shows its tiles */
    char licence[64];
    char permanent[MESHCORE_BASEMAP_DIR_SIZE]; /* folder of kept tiles, "" for none */
    char cache[MESHCORE_BASEMAP_DIR_SIZE];     /* folder of temporary tiles, "" for none */
    /* What the provider's terms allow (checked in docs/MAPS.md). */
    bool online;            /* tiles can come from a server (phase 2, own key) */
    bool permanent_allowed; /* tiles may be kept without limit (zone download) */
    bool prefetch_allowed;  /* tiles may be fetched ahead around the GPS */
    unsigned int cache_days; /* temporary tiles older than this are removed */
    bool cache_strict;      /* without a trusted clock, cached tiles are not shown */
    bool keyless;           /* no API key needed (OpenStreetMap, 0.9.4) */
    bool darken;            /* light tiles turned dark when decoded (meshcore_tiles_darken) */
    bool dark;              /* 1.0.11: a dark map (Dark Matter, OpenStreetMap sombre): turned light with the DAY theme */
    bool small_cache;       /* 0.9.53: the cache is in the Tab5's memory (MESHCORE_CACHE_RESERVE_SMALL_BYTES) */
    /* Found on the card. */
    bool local;             /* the permanent folder holds tiles */
    bool usable;            /* false: layer.json refused, see problem */
    char problem[64];
} meshcore_basemap_t;

typedef struct {
    meshcore_basemap_t items[MESHCORE_BASEMAP_MAX];
    size_t count;
} meshcore_basemap_list_t;

/* Built-in online basemaps, then what the card holds under core5/maps
 * (sorted by id). card_root NULL or missing card: built-ins only, with
 * empty folders. Returns the count. */
size_t meshcore_basemap_scan(const char *card_root, meshcore_basemap_list_t *list);
/* 0.9.51, a Tab5 without a microSD: the built-in maps only, each with a
 * small cache in the Tab5's own memory (<internal_root>/core5/cache), and
 * no permanent map nor area download there (they would fill the memory). */
size_t meshcore_basemap_scan_internal(const char *internal_root, meshcore_basemap_list_t *list);
/* The size of that cache, whatever Options › Map says for a card. */
#define MESHCORE_BASEMAP_INTERNAL_CACHE_BYTES (1536ULL * 1024ULL)
const meshcore_basemap_t *meshcore_basemap_find(const meshcore_basemap_list_t *list, const char *id);
/* The basemap shown when none was chosen: the first one with tiles on the
 * card (permanent maps first), else Geoapify Dark Matter. (The map picks
 * CARTO or OpenStreetMap sombre instead when the keys say so.) */
const meshcore_basemap_t *meshcore_basemap_default(const meshcore_basemap_list_t *list);
/* 1.0.9: the light style of a dark online basemap ("osm/sombre" ->
 * "osm/standard", "carto/dark_all" -> "carto/light_all", Geoapify Dark
 * Matter -> "geoapify/positron"); NULL when it has none. (1.0.9 and 1.0.10
 * showed it with the DAY theme; since 1.0.11 dark maps are lightened.) */
const char *meshcore_basemap_light_twin(const char *id);

/* Parses a layer.json held in memory into base (fields not in the file are
 * left as they are). False with a reason in base->problem when refused. */
bool meshcore_basemap_parse_layer(const char *json, size_t size, meshcore_basemap_t *base);
/* Extension of a format ("png", "jpg", "bin"). */
const char *meshcore_tile_format_extension(unsigned int format);
#endif
