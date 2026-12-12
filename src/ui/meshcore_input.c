#include "meshcore_input.h"
#include <string.h>

/* The object a press at point would reach, in LVGL's own order. */
static lv_obj_t *object_at(lv_display_t *display, lv_point_t point)
{
    lv_obj_t *layers[] = {lv_display_get_layer_sys(display), lv_display_get_layer_top(display),
                          lv_display_get_screen_active(display), lv_display_get_layer_bottom(display)};
    for (size_t i = 0; i < sizeof(layers) / sizeof(layers[0]); ++i) {
        if (layers[i] == NULL)
            continue;
        lv_point_t p = point;
        lv_obj_t *found = lv_indev_search_obj(layers[i], &p);
        if (found != NULL)
            return found;
    }
    return NULL;
}

lv_obj_t *meshcore_input_scroll_target(lv_display_t *display, lv_point_t point, int32_t dx, int32_t dy)
{
    if (display == NULL || (dx == 0 && dy == 0))
        return NULL;
    bool vertical = LV_ABS(dy) >= LV_ABS(dx);
    for (lv_obj_t *obj = object_at(display, point); obj != NULL; obj = lv_obj_get_parent(obj)) {
        lv_dir_t dir = lv_obj_get_scroll_dir(obj);
        bool axis = vertical ? (dir & LV_DIR_VER) != 0 : (dir & LV_DIR_HOR) != 0;
        int32_t before = vertical ? lv_obj_get_scroll_top(obj) : lv_obj_get_scroll_left(obj);
        int32_t after = vertical ? lv_obj_get_scroll_bottom(obj) : lv_obj_get_scroll_right(obj);
        if (lv_obj_is_scrollable(obj) && axis && before + after > 0) {
            /* This container owns the gesture; at its end nothing moves. */
            int32_t delta = vertical ? dy : dx;
            bool open = delta > 0 ? before > 0 && (dir & (vertical ? LV_DIR_TOP : LV_DIR_LEFT))
                                  : after > 0 && (dir & (vertical ? LV_DIR_BOTTOM : LV_DIR_RIGHT));
            return open ? obj : NULL;
        }
        if (!lv_obj_is_scrollable(obj) &&
            !(vertical ? lv_obj_is_scroll_chain_ver(obj) : lv_obj_is_scroll_chain_hor(obj)))
            return NULL;
    }
    return NULL;
}

static lv_obj_t *wheel_object;
static meshcore_input_wheel_cb_t wheel_cb;

static void wheel_object_deleted(lv_event_t *e)
{
    if (lv_event_get_current_target(e) == wheel_object) {
        wheel_object = NULL;
        wheel_cb = NULL;
    }
}

void meshcore_input_set_wheel_object(lv_obj_t *obj, meshcore_input_wheel_cb_t wheel)
{
    if (wheel_object != NULL)
        lv_obj_remove_event_cb_with_user_data(wheel_object, wheel_object_deleted, NULL);
    wheel_object = NULL;
    wheel_cb = NULL;
    if (obj == NULL || wheel == NULL || lv_obj_add_event_cb(obj, wheel_object_deleted, LV_EVENT_DELETE, NULL) == NULL)
        return;
    wheel_object = obj;
    wheel_cb = wheel;
}

bool meshcore_input_wheel(lv_display_t *display, lv_point_t point, int32_t dx, int32_t dy)
{
    lv_obj_t *target = meshcore_input_scroll_target(display, point, dx, dy);
    if (target == NULL) {
        if (wheel_object == NULL || dy == 0 || display == NULL)
            return false;
        for (lv_obj_t *o = object_at(display, point); o != NULL; o = lv_obj_get_parent(o))
            if (o == wheel_object) {
                wheel_cb(o, dy, point);
                return true;
            }
        return false;
    }
    bool vertical = LV_ABS(dy) >= LV_ABS(dx);
    int32_t before = vertical ? lv_obj_get_scroll_y(target) : lv_obj_get_scroll_x(target);
    lv_obj_scroll_by_bounded(target, vertical ? 0 : dx, vertical ? dy : 0, LV_ANIM_OFF);
    return before != (vertical ? lv_obj_get_scroll_y(target) : lv_obj_get_scroll_x(target));
}

static meshcore_input_fingers_cb_t fingers_source;

void meshcore_input_set_fingers_source(meshcore_input_fingers_cb_t source) { fingers_source = source; }

bool meshcore_input_fingers(meshcore_input_fingers_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    if (fingers_source == NULL || !fingers_source(out)) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    if (out->count > 10)
        out->count = 10;
    return true;
}
