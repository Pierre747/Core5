#ifndef MESHCORE_HOME_H
#define MESHCORE_HOME_H

#include "lvgl/lvgl.h"

/* Call on the LVGL thread with a live parent. NULL is rejected.
 * Returns a container owned by parent, or NULL on allocation failure.
 * Delete it (or its parent) with lv_obj_delete(). Its borrowed radar pointer
 * is cleared before child deletion. user_data is reserved for this module.
 * Initialize LVGL and a display before calling. Starts paused. */
lv_obj_t * meshcore_home_create(lv_obj_t * parent);
lv_obj_t * meshcore_home_get_radar(lv_obj_t * home);
void meshcore_home_set_active(lv_obj_t * home, bool active);

#endif
