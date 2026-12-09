#ifndef MESHCORE_MOTION_H
#define MESHCORE_MOTION_H
#include "lvgl/lvgl.h"
/* Attach once to a live object; one owned timer, no allocation per frame.
 * Does not reserve object user_data.
 * Call only on the LVGL thread. Deletion cancels its timer. */
bool meshcore_motion_attach(lv_obj_t * object);
/* Whether the interface moves (default) or stays still, for software
 * renderers such as the Tab5's where full-screen effects cost seconds.
 * Still: the Vector field is drawn once and only the touch rings are
 * redrawn, in their own area; workspace pages appear in their final state
 * without their opening, and their subtitle does not glitch. Applies at
 * once to what exists and to what is created later. */
void meshcore_motion_set_animated(bool animated);
bool meshcore_motion_animated(void);
/* Restartable native entrance effects. Deletion cancels LVGL animations. */
void meshcore_motion_enter(lv_obj_t * page);
#endif
