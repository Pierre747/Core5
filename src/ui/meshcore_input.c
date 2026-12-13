#include "meshcore_input.h"
#include "lvgl/src/misc/lv_event_private.h" /* event filters: which objects answer a click */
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

/* Taps (0.9.6). */
static void (*tap_cb)(void);
static void (*press_cb)(void);
static lv_indev_t *tap_indev;

static bool is_matrix(lv_obj_t *obj)
{
    return lv_obj_check_type(obj, &lv_buttonmatrix_class) || lv_obj_check_type(obj, &lv_keyboard_class);
}

static bool listens_for_click(lv_obj_t *obj)
{
    uint32_t n = lv_obj_get_event_count(obj);
    for (uint32_t i = 0; i < n; ++i) {
        lv_event_dsc_t *d = lv_obj_get_event_dsc(obj, i);
        if (d == NULL)
            continue;
        uint32_t f = d->filter & ~(uint32_t)LV_EVENT_PREPROCESS;
        if (f == LV_EVENT_CLICKED || f == LV_EVENT_SHORT_CLICKED || f == LV_EVENT_SINGLE_CLICKED ||
            f == LV_EVENT_VALUE_CHANGED)
            return true;
    }
    return false;
}

bool meshcore_input_tappable(lv_obj_t *obj)
{
    if (obj == NULL || lv_obj_check_type(obj, &lv_slider_class) || lv_obj_has_state(obj, LV_STATE_DISABLED))
        return false;
    if (lv_obj_check_type(obj, &lv_switch_class) || lv_obj_check_type(obj, &lv_checkbox_class) ||
        lv_obj_check_type(obj, &lv_button_class))
        return true;
    for (lv_obj_t *o = obj; o != NULL; o = lv_obj_get_parent(o)) {
        if (listens_for_click(o))
            return true;
        if (!lv_obj_is_event_bubble(o))
            break;
    }
    return false;
}

static void tap_event(lv_event_t *e)
{
    if (tap_cb == NULL)
        return;
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *obj = lv_event_get_param(e);
    if (code == LV_EVENT_PRESSED && press_cb != NULL)
        press_cb();
    if (obj == NULL)
        return;
    if (is_matrix(obj)) {
        /* Key down, at once (the matrix has not taken the press yet). */
        if (code == LV_EVENT_PRESSED && !lv_obj_has_state(obj, LV_STATE_DISABLED))
            tap_cb();
        return;
    }
    if (code == LV_EVENT_CLICKED && meshcore_input_tappable(obj))
        tap_cb();
}

static void tap_indev_deleted(lv_event_t *e)
{
    (void)e;
    tap_indev = NULL; /* its callbacks go with it */
}

void meshcore_input_watch_taps(lv_indev_t *indev, void (*tap)(void), void (*press)(void))
{
    if (tap_indev != NULL) {
        lv_indev_remove_event_cb_with_user_data(tap_indev, tap_event, NULL);
        lv_indev_remove_event_cb_with_user_data(tap_indev, tap_indev_deleted, NULL);
        tap_indev = NULL;
    }
    tap_cb = tap;
    press_cb = tap != NULL ? press : NULL;
    if (indev == NULL || tap == NULL)
        return;
    lv_indev_add_event_cb(indev, tap_event, LV_EVENT_PRESSED, NULL);
    lv_indev_add_event_cb(indev, tap_event, LV_EVENT_CLICKED, NULL);
    lv_indev_add_event_cb(indev, tap_indev_deleted, LV_EVENT_DELETE, NULL);
    tap_indev = indev;
}
