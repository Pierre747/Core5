#ifndef MESHCORE_SIMULATOR_H
#define MESHCORE_SIMULATOR_H

#include "lvgl/lvgl.h"

#define MESHCORE_SIMULATOR_WIDTH 1280
#define MESHCORE_SIMULATOR_HEIGHT 720
#ifndef MESHCORE_SIMULATOR_ZOOM
#define MESHCORE_SIMULATOR_ZOOM 1.0
#endif

/* LVGL must be initialized. On failure, caller must call lv_deinit(). */
lv_display_t * meshcore_simulator_create(float zoom);

#endif
