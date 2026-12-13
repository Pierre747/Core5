#ifndef MESHCORE_SIMULATOR_H
#define MESHCORE_SIMULATOR_H

#include <stdbool.h>
#include <string.h>
#include "lvgl/lvgl.h"

#define MESHCORE_SIMULATOR_WIDTH 1280
#define MESHCORE_SIMULATOR_HEIGHT 720
#ifndef MESHCORE_SIMULATOR_ZOOM
#define MESHCORE_SIMULATOR_ZOOM 1.0
#endif

/* LVGL must be initialized. On failure, caller must call lv_deinit().
 * The logical resolution is 1280x720; zoom (1, 0.75, 0.5) only scales the
 * window. Also attaches the simulator input (simulator_input.h). */
lv_display_t * meshcore_simulator_create(float zoom);
/* Same with another logical size (multiples of 4, e.g. 320x480 for the
 * compact layout checks). */
lv_display_t * meshcore_simulator_create_sized(int32_t width, int32_t height, float zoom);
/* "320x480" into width and height; false if malformed. */
bool meshcore_simulator_parse_size(const char * text, int32_t * width, int32_t * height);
/* "1", "1.0", "0.75" or "0.5"; false otherwise. */
bool meshcore_simulator_parse_zoom(const char * text, float * zoom);

#endif
