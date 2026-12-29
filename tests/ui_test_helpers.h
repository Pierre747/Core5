#ifndef MESHCORE_UI_TEST_HELPERS_H
#define MESHCORE_UI_TEST_HELPERS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static inline unsigned int timer_count(void)
{
    unsigned int count = 0;
    for(lv_timer_t * timer = lv_timer_get_next(NULL); timer != NULL; timer = lv_timer_get_next(timer)) ++count;
    return count;
}

static inline lv_obj_t * find_text(lv_obj_t * root, const char * text)
{
    if(lv_obj_check_type(root, &lv_label_class) && strcmp(lv_label_get_text(root), text) == 0) return root;
    for(uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t * found = find_text(lv_obj_get_child(root, (int32_t)i), text);
        if(found != NULL) return found;
    }
    return NULL;
}

static inline void check_inside(lv_obj_t * object, lv_obj_t * parent)
{
    CHECK(object != NULL && parent != NULL);
    lv_area_t area, bounds;
    lv_obj_get_coords(object, &area);
    lv_obj_get_coords(parent, &bounds);
    if(area.x1 < bounds.x1 || area.x2 > bounds.x2 || area.y1 < bounds.y1 || area.y2 > bounds.y2) {
        fprintf(stderr, "Bounds: (%d,%d)-(%d,%d) parent (%d,%d)-(%d,%d)\n",
                (int)area.x1, (int)area.y1, (int)area.x2, (int)area.y2,
                (int)bounds.x1, (int)bounds.y1, (int)bounds.x2, (int)bounds.y2);
        if(lv_obj_check_type(object, &lv_label_class)) fprintf(stderr, "Label: %s\n", lv_label_get_text(object));
        CHECK(false);
    }
    CHECK(lv_obj_get_width(object) > 0 && lv_obj_get_height(object) > 0);
}

/* In a vertical scroller (meshcore_ui_scroller) children may run past the
 * bottom: only their width is checked against it. */
static inline void check_inside_width(lv_obj_t * object, lv_obj_t * parent)
{
    lv_area_t area, bounds;
    lv_obj_get_coords(object, &area);
    lv_obj_get_coords(parent, &bounds);
    if(area.x1 < bounds.x1 || area.x2 > bounds.x2) {
        fprintf(stderr, "Width: (%d..%d) parent (%d..%d)\n", (int)area.x1, (int)area.x2, (int)bounds.x1, (int)bounds.x2);
        if(lv_obj_check_type(object, &lv_label_class)) fprintf(stderr, "Label: %s\n", lv_label_get_text(object));
        CHECK(false);
    }
    CHECK(lv_obj_get_width(object) > 0 && lv_obj_get_height(object) > 0);
}

static inline void check_tree(lv_obj_t * root)
{
    bool scroller = lv_obj_get_scroll_dir(root) == LV_DIR_VER;
    for(uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t * child = lv_obj_get_child(root, (int32_t)i);
        if(lv_obj_is_hidden(child)) continue;
        if(scroller) check_inside_width(child, root);
        else check_inside(child, root);
        check_tree(child);
    }
}
/* 0.9.44: what a finger on the middle of object would touch, as LVGL
 * finds it on the Tab5 (system layer, top layer, then the screen). True
 * when it is object or one of its children: nothing drawn over it takes
 * the touch. lv_obj_send_event() in the tests skips this search. */
static inline bool reaches(lv_obj_t * object)
{
    if(object == NULL)
        return false;
    lv_obj_update_layout(lv_obj_get_screen(object));
    lv_area_t a;
    lv_obj_get_coords(object, &a);
    lv_point_t p = {(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
    lv_obj_t * roots[] = {lv_layer_sys(), lv_layer_top(), lv_obj_get_screen(object)};
    lv_obj_t * hit = NULL;
    for(size_t i = 0; i < sizeof(roots) / sizeof(roots[0]) && hit == NULL; ++i)
        hit = roots[i] != NULL ? lv_indev_search_obj(roots[i], &p) : NULL;
    for(lv_obj_t * o = hit; o != NULL; o = lv_obj_get_parent(o))
        if(o == object)
            return true;
    fprintf(stderr, "reaches: the touch at %d,%d lands on another object (%p), not on %p\n", (int)p.x, (int)p.y,
            (void *)hit, (void *)object);
    return false;
}
#endif
