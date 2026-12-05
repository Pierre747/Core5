#ifndef MESHCORE_MAP_H
#define MESHCORE_MAP_H
/* Map screen: a dark tactical map over the whole Carte page, behind the
 * titles and the module state (workspace backdrop), fading out towards the
 * edges of the page.
 *
 * - Offline tiles from the microSD card (meshcore_tiles.h, docs/MAPS.md):
 *   OpenStreetMap data in a dark CORE5 style with hill shading, made on a
 *   computer by tools/maps/. "(c) OpenStreetMap" is shown with them (ODbL;
 *   the © glyph is not in the mono font yet).
 *   Without tiles for the view, a graticule (lines of latitude and
 *   longitude) stands in, and a line says where the tiles go.
 * - Drag to move, + and − (or a double tap) to zoom, ⌖ to come back to the
 *   centre. The centre starts on the default position: for now the capital
 *   of the interface language (meshcore_geo_capital); the GPS and a position
 *   set in Options will take over. A default position is never announced.
 * - Reticle at the centre, scale bar, coordinates of the centre and zoom.
 *
 * UI thread only. Tile files are read while drawing (see meshcore_tiles.h). */
#include "lvgl/lvgl.h"
#include "app/meshcore_geo.h"

/* Folder of the tiles for every map made afterwards (copied); NULL: none.
 * Simulator: <MESHCORE_SD or ./sdcard>/core5/maps; Tab5: /sdcard/core5/maps. */
void meshcore_map_set_storage(const char *root);

/* Turns the workspace into a backdrop page and fills it; the handle is the
 * map, child of the workspace body. NULL on failure. */
lv_obj_t *meshcore_map_create(lv_obj_t *workspace);
/* Centre and zoom (MESHCORE_GEO_MIN_ZOOM..MESHCORE_GEO_MAX_ZOOM, clamped);
 * label names the place in the status line ("" for none). */
bool meshcore_map_set_view(lv_obj_t *map, meshcore_geo_point_t centre, unsigned int zoom, const char *label);
/* Zooms by delta steps around the centre; false at a limit. */
bool meshcore_map_zoom(lv_obj_t *map, int delta);
/* Moves the view by a drag of dx, dy screen pixels. */
void meshcore_map_pan(lv_obj_t *map, int32_t dx, int32_t dy);

typedef struct {
    meshcore_geo_point_t centre;
    unsigned int zoom;
    bool storage;            /* a tile folder is set */
    unsigned int tiles_drawn; /* last frame: tiles from the card ... */
    unsigned int tiles_missing; /* ... and places drawn as graticule */
    char status[96];         /* coordinates line */
    char note[128];          /* attribution or where the tiles go */
    lv_obj_t *zoom_in, *zoom_out, *recentre; /* for tests */
} meshcore_map_snapshot_t;
bool meshcore_map_snapshot(lv_obj_t *map, meshcore_map_snapshot_t *output);
#endif
