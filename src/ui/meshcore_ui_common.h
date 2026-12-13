#ifndef MESHCORE_UI_COMMON_H
#define MESHCORE_UI_COMMON_H
#include "lvgl/lvgl.h"

/* Public LVGL objects, parent owned. NULL return is an allocation failure. */
void meshcore_ui_surface(lv_obj_t * object);
/* A drop shadow, only with animations on (the PC): blurred shadows are
 * recomputed on every redraw by the software renderer, the main cost of
 * opening a sheet on the Tab5. */
void meshcore_ui_shadow(lv_obj_t * object, int32_t width, lv_style_selector_t selector);
lv_obj_t * meshcore_ui_panel(lv_obj_t * parent);
lv_obj_t * meshcore_ui_label(lv_obj_t * parent, const char * static_text,
                            const lv_font_t * font, uint32_t color);
bool meshcore_ui_compact(lv_obj_t * object);
/* Text cursor of a field, easy to find: a thick light bar, the character
 * under it lit violet, steady (no blink: one redraw less every 400 ms). */
void meshcore_ui_text_cursor(lv_obj_t * textarea);
/* Vertical scrolling in the CORE5 charter: thin violet gradient scrollbar
 * on a dark rail drawn only while the content overflows; right padding keeps
 * content clear of the rail. False if the draw callback cannot be added. */
bool meshcore_ui_scroller(lv_obj_t * obj);
/* A scroller is clickable: a press on it or on a passive child scrolls it
 * by dragging. Its rail can be dragged too: a press within
 * MESHCORE_UI_RAIL_GRAB pixels of its right edge (the padding the rail is
 * drawn in) moves the content with the pointer until release, without a
 * click. Width of that zone, and whether point is in it. */
#define MESHCORE_UI_RAIL_GRAB 14
bool meshcore_ui_rail_hit(lv_obj_t * obj, lv_point_t point);
/* True while a rail is being dragged. */
bool meshcore_ui_rail_dragging(void);

#endif
