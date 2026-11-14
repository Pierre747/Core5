#ifndef MESHCORE_MOTION_H
#define MESHCORE_MOTION_H
#include "lvgl/lvgl.h"
/* Attach once to a live object; one owned timer, no allocation per frame.
 * Does not reserve object user_data.
 * Call only on the LVGL thread. Deletion cancels its timer. */
bool meshcore_motion_attach(lv_obj_t * object);
/* Restartable native entrance effects. Deletion cancels LVGL animations. */
void meshcore_motion_enter(lv_obj_t * page);
#endif
