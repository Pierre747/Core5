#ifndef MESHCORE_MAP_RETICLE_H
#define MESHCORE_MAP_RETICLE_H
/* Tactical reticle of the map: where "I am", drawn only once a position is
 * known (GPS fix, fixed position of Options > Carte, or a point touched on
 * the map). There is no reticle at all before that.
 *
 * When the position is set or changes source, the reticle locks on:
 * - four brackets come in from far, turning, while a dashed ring closes and
 *   long hairlines shrink towards the point (0.55 s);
 * - snap: a flash, a ring bursts out, the brackets bounce once;
 * - the plate beside it types its lines: source (GPS, POSITION FIXE,
 *   POINTÉE), coordinates, what3words address when known.
 * Then it stays still, with a slow pulse every 2.6 s: the only redraws are
 * the small area around it, during the lock-on and the pulses.
 *
 * Drawing only (no LVGL object): called from the map's draw event. */
#include "lvgl/lvgl.h"
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_RETICLE_LOCK_MS 900U
#define MESHCORE_RETICLE_PULSE_PERIOD_MS 2600U
#define MESHCORE_RETICLE_PULSE_MS 900U

typedef enum {
    MESHCORE_RETICLE_GPS = 0,
    MESHCORE_RETICLE_FIXED,
    MESHCORE_RETICLE_POINTED,
} meshcore_reticle_kind_t;

typedef struct {
    uint32_t lock_start; /* lv_tick of the last lock-on */
    bool locked_once;
} meshcore_reticle_t;

void meshcore_reticle_lock(meshcore_reticle_t *reticle, uint32_t now);
/* Lock-on running (the reticle area must be redrawn every frame). */
bool meshcore_reticle_locking(const meshcore_reticle_t *reticle, uint32_t now);
/* Lock-on or a pulse running. */
bool meshcore_reticle_animating(const meshcore_reticle_t *reticle, uint32_t now);
/* Area the reticle and its plate may cover around (x, y). */
void meshcore_reticle_area(int32_t x, int32_t y, bool compact, lv_area_t *out);
/* words: what3words address without "///", or NULL / "". free: where the
 * plate may go (the map minus its controls); it sits on the right of the
 * reticle, else on its left, else under it. */
void meshcore_reticle_draw(const meshcore_reticle_t *reticle, lv_layer_t *layer, int32_t x, int32_t y, bool compact,
                           meshcore_reticle_kind_t kind, const char *coordinates, const char *words,
                           const lv_area_t *free, uint32_t now);

/* The 3 m square of a long press: what3words red corners and a centre dot. */
void meshcore_reticle_draw_square(lv_layer_t *layer, int32_t x, int32_t y, bool compact, uint32_t now);
#endif
