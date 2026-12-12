#ifndef MESHCORE_INPUT_H
#define MESHCORE_INPUT_H
/* Pointer helpers shared by the simulator and the Tab5.
 *
 * A mouse wheel (or a two-finger touchpad swipe) scrolls the container under
 * the pointer, never the navigation nor a page hidden behind a sheet:
 * - the object under the point is found as a press would find it (system
 *   layer, top layer, screen; clickable objects only, so a scrim catches it);
 * - from there, the first ancestor that scrolls on that axis and overflows
 *   is the target. When it is already at its end nothing moves: the scroll
 *   is not handed to an outer container (a sheet does not move its page).
 * Drags are LVGL's own (scrollers are clickable, see meshcore_ui_scroller).
 * LVGL thread only. */
#include "lvgl/lvgl.h"

/* Pixels per wheel notch. */
#define MESHCORE_INPUT_WHEEL_STEP 64

/* Container a wheel at point (display coordinates) would scroll by dx/dy
 * pixels (dy > 0: wheel up, shows what is above), or NULL. */
lv_obj_t *meshcore_input_scroll_target(lv_display_t *display, lv_point_t point, int32_t dx, int32_t dy);
/* Scrolls it, bounded to its content; true when something moved. With no
 * container to scroll, a wheel over the registered wheel object (the map)
 * is handed to it instead: wheel(obj, dy, point), dy in pixels as above. */
bool meshcore_input_wheel(lv_display_t *display, lv_point_t point, int32_t dx, int32_t dy);
typedef void (*meshcore_input_wheel_cb_t)(lv_obj_t *obj, int32_t dy, lv_point_t point);
/* One object at a time (NULL clears); forgotten when it is deleted. */
void meshcore_input_set_wheel_object(lv_obj_t *obj, meshcore_input_wheel_cb_t wheel);

/* Two fingers (0.9.5, pinch to zoom on the map). LVGL follows one pointer;
 * the platform tells, for the press being handled, how many fingers are
 * on the panel now and where (display coordinates), and whether the
 * press belongs to a gesture that had two fingers (pinch): such a press is
 * no tap and no long press. Without a source (simulator): one finger. */
typedef struct {
    unsigned int count; /* fingers now; p[] holds the first two */
    lv_point_t p[2];
    bool pinch;         /* the press handled now is part of a two-finger gesture */
} meshcore_input_fingers_t;
typedef bool (*meshcore_input_fingers_cb_t)(meshcore_input_fingers_t *out);
void meshcore_input_set_fingers_source(meshcore_input_fingers_cb_t source);
/* False (count 0, no pinch) without a source. */
bool meshcore_input_fingers(meshcore_input_fingers_t *out);

#endif
