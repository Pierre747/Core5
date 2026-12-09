#ifndef MESHCORE_MOTION_H
#define MESHCORE_MOTION_H
#include "lvgl/lvgl.h"
/* Attach once to a live object; one owned timer, no allocation per frame.
 * Does not reserve object user_data.
 * Call only on the LVGL thread. Deletion cancels its timer. */
bool meshcore_motion_attach(lv_obj_t * object);
/* Whether the Vector field moves (default) or stays still. Still, the field
 * is drawn once and only the touch rings are redrawn, in their own area:
 * for software renderers such as the Tab5's, where moving it repaints the
 * whole screen 25 times a second. Applies to fields attached later and to
 * those already attached. */
void meshcore_motion_set_animated(bool animated);
bool meshcore_motion_animated(void);
/* Restartable native entrance effects. Deletion cancels LVGL animations. */
void meshcore_motion_enter(lv_obj_t * page);
#endif
