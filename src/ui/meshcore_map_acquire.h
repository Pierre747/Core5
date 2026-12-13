#ifndef MESHCORE_MAP_ACQUIRE_H
#define MESHCORE_MAP_ACQUIRE_H
/* Tactical acquisition sequence of the Carte page, drawn over the map while
 * its tiles arrive (no LVGL object, no timer of its own: the map's draw
 * callback draws it and its poll timer redraws it).
 *
 * - SEARCH: four corner brackets hunt around the reticle (breathing, small
 *   jumps), a dashed ring turns, scanlines over a dimmed sector, and a
 *   status block types itself with the real values: basemap, link, tiles
 *   received n/N with a segmented bar, sector (zoom, centre); glitch bursts
 *   shift lines and tear the block.
 * - LOCK (1.1 s): the brackets snap tight, violet flash and expanding ring,
 *   "VERROUILLÉ", then everything fades.
 * - FAIL (1.6 s): nothing came: the brackets blink pink, "ACQUISITION
 *   IMPOSSIBLE"; the map note says why.
 * Starts only when at least half the view is missing (first display,
 * another basemap, a far jump), never for the few tiles of a small pan.
 * Shown for 0.9 s at least, so that it reads even when tiles come fast.
 * LVGL thread only. */
#include "lvgl/lvgl.h"

typedef enum {
    MESHCORE_ACQUIRE_IDLE = 0,
    MESHCORE_ACQUIRE_SEARCH,
    MESHCORE_ACQUIRE_LOCK,
    MESHCORE_ACQUIRE_FAIL,
} meshcore_acquire_phase_t;

#define MESHCORE_ACQUIRE_MIN_SEARCH_MS 900U
#define MESHCORE_ACQUIRE_LOCK_MS 1100U
#define MESHCORE_ACQUIRE_FAIL_MS 1600U
#define MESHCORE_ACQUIRE_QUIET_MS 1200U /* nothing coming any more for this long: it ends */

typedef struct {
    unsigned int wanted, drawn; /* tiles of the view, tiles drawn */
    bool loading;               /* tiles being read or downloaded */
    const char *basemap;        /* name */
    const char *link;           /* "HTTPS • EN LIGNE", "MICROSD"... */
    const char *sector;         /* "Z12 • 48.8566 N 2.3522 E" */
} meshcore_acquire_input_t;

typedef struct {
    meshcore_acquire_phase_t phase;
    uint32_t start, phase_start, quiet_since;
    bool quiet, forced;
    unsigned int wanted, drawn;
    float spread; /* bracket opening (0 tight .. 1 wide) when the lock began */
    char basemap[56], link[40], sector[48];
} meshcore_acquire_t;

void meshcore_acquire_init(meshcore_acquire_t *acquire);
/* The next loading view starts a sequence even if less than half is
 * missing (another basemap). */
void meshcore_acquire_force(meshcore_acquire_t *acquire);
/* Phase changes from the state of the view at time now (ms). */
void meshcore_acquire_update(meshcore_acquire_t *acquire, const meshcore_acquire_input_t *input, uint32_t now);
bool meshcore_acquire_active(const meshcore_acquire_t *acquire);
/* Draws it over area (the map), centred on its middle. */
void meshcore_acquire_draw(const meshcore_acquire_t *acquire, lv_layer_t *layer, const lv_area_t *area, bool compact,
                           uint32_t now);

#endif
