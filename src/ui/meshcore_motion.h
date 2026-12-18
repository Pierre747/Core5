#ifndef MESHCORE_MOTION_H
#define MESHCORE_MOTION_H
#include "lvgl/lvgl.h"
/* Attach once to a live object; one owned timer, no allocation per frame.
 * Does not reserve object user_data.
 * Call only on the LVGL thread. Deletion cancels its timer. */
bool meshcore_motion_attach(lv_obj_t * object);
/* Whether the interface animates (default) or not, for software renderers
 * such as the Tab5's where every effect costs whole repaints. Without
 * animations: no Vector field (the plain background) and no rings under the
 * finger; workspace pages appear in their final state, no subtitle glitch,
 * steady cursor, no signal waves; the radar draws two images a second; the
 * map jumps instead of gliding and its reticle stays at rest; contact action
 * icons do not breathe. Applies at once to what exists and to what is
 * created later. */
void meshcore_motion_set_animated(bool animated);
bool meshcore_motion_animated(void);
/* 0.9.42: the light animations, apart from the ones above: the start-up and
 * closing fades of the backlight and the banners sliding in. Cheap (no full
 * repaint), on the Tab5 too; off with Options › Screen and lock ›
 * Animations (prefs animations). */
bool meshcore_motion_light(void);
/* Restartable native entrance effects. Deletion cancels LVGL animations. */
void meshcore_motion_enter(lv_obj_t * page);
#endif
