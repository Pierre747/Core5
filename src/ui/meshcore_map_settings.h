#ifndef MESHCORE_MAP_SETTINGS_H
#define MESHCORE_MAP_SETTINGS_H
/* Options > Carte: a section of the Options screen (basemap shown, where
 * its tiles come from, cache used) and RÉGLER, which opens the map sheet:
 *
 * - FOND DE CARTE: the basemaps of meshcore_map_basemaps(); a refused
 *   layer.json is listed, disabled, with its reason.
 * - CONNEXION: indicator; "hors ligne strict" forbids every Internet request.
 * - CLÉS API (CARTO, Geoapify): entered with the Wi-Fi, phase 2, kept
 *   encrypted in the NVS of the Tab5; never on the card, never in a log.
 * - CACHE TEMPORAIRE: keep the tiles seen, size budget (512 Mio by
 *   default), space used, VIDER (core5/cache only).
 * - PRÉCHARGEMENT ET ZONES: GPS prefetch (off by default), radius 5 / 10 /
 *   25 / 50 km, zooms, estimate (tiles, size, share of the daily quota),
 *   zone download with its progress, pause, resume, cancel.
 * - CARTES PERMANENTES: what the card keeps under core5/maps.
 * What the provider of the basemap does not allow is disabled, with the
 * reason in plain words. Network parts wait for phase 2 and say so.
 *
 * UI thread only. Settings go through meshcore_map_set_config(). */
#include "lvgl/lvgl.h"

/* Adds the section at the end of column (the Options screen) and its sheet
 * over workspace. Returns the section or NULL. */
lv_obj_t *meshcore_map_settings_create(lv_obj_t *column, lv_obj_t *workspace);
/* Summary of the section (basemap, indicator, cache). */
void meshcore_map_settings_update(lv_obj_t *section);
bool meshcore_map_settings_open(lv_obj_t *section);
void meshcore_map_settings_dismiss(lv_obj_t *section);

#define MESHCORE_MAP_SETTINGS_ROWS 16
typedef struct {
    bool open;
    char basemap[48];       /* selected id */
    char summary[160];      /* section line */
    char estimate[160];
    char download_reason[160];
    char prefetch_reason[160];
    char used[160];
    unsigned int rows, permanent_rows;
    lv_obj_t *configure, *close, *strict, *keep, *prefetch, *cache_less, *cache_more, *clear, *download,
        *pause, *resume, *cancel, *zoom_min_less, *zoom_min_more, *zoom_max_less, *zoom_max_more, *progress;
    lv_obj_t *radius[4];
    lv_obj_t *row[MESHCORE_MAP_SETTINGS_ROWS];
    lv_obj_t *sheet, *content; /* for layout checks */
} meshcore_map_settings_snapshot_t;
bool meshcore_map_settings_snapshot(lv_obj_t *section, meshcore_map_settings_snapshot_t *output);
#endif
