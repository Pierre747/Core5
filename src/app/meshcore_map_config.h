#ifndef MESHCORE_MAP_CONFIG_H
#define MESHCORE_MAP_CONFIG_H
/* Map settings (Options > Carte) and the small computations behind them:
 * steps of the controls, size texts, download estimates. No LVGL. */
#include "meshcore_geo.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char basemap[48];          /* basemap id; "" = the default one */
    bool auto_cache;           /* keep the tiles seen online (phase 2) */
    unsigned int cache_mib;    /* temporary cache budget */
    bool offline_only;         /* no Internet request at all */
    bool prefetch;             /* GPS prefetch, off by default */
    unsigned int radius_km;    /* prefetch and zone download */
    unsigned int zoom_min, zoom_max;
    /* Position (Options > Carte > POSITION). */
    bool gps_enabled;           /* use the GPS module when there is one (on by default) */
    bool fixed_set;             /* a fixed position was typed */
    meshcore_geo_point_t fixed; /* ... here */
    char fixed_words[96];       /* its what3words address ("" when typed as coordinates) */
} meshcore_map_config_t;

void meshcore_map_config_defaults(meshcore_map_config_t *config);
/* Clamps every field to its allowed values. */
void meshcore_map_config_sanitize(meshcore_map_config_t *config);

/* Next allowed value in direction dir (−1, +1); the same at a limit. */
unsigned int meshcore_map_cache_step(unsigned int mib, int dir);   /* 128 … 4096 MiB */
unsigned int meshcore_map_radius_step(unsigned int km, int dir);   /* 5, 10, 25, 50 km */

/* "820 Kio", "17 Mio", "1,5 Gio" (binary units, French decimal comma). */
void meshcore_map_format_bytes(uint64_t bytes, char *out, size_t size);
/* "1 234" (thin groups with a plain space). */
void meshcore_map_format_count(uint64_t count, char *out, size_t size);
/* One line: "env. 1 234 tuiles • 17 Mio • 41 % du quota du jour" (no "≈":
 * not in the interface fonts). tiles_per_day
 * 0: no quota part. */
void meshcore_map_format_estimate(uint64_t tiles, uint64_t bytes, unsigned int tiles_per_day, char *out, size_t size);
#endif
