#ifndef MESHCORE_MAP_H
#define MESHCORE_MAP_H
#include "lvgl/lvgl.h"
/* Static offline-map placeholder. Parent owned; no network or timer. */
lv_obj_t * meshcore_map_create(lv_obj_t * parent);
#endif
