#ifndef MESHCORE_UI_COMMON_H
#define MESHCORE_UI_COMMON_H
#include "lvgl/lvgl.h"

/* Public LVGL objects, parent owned. NULL return is an allocation failure. */
void meshcore_ui_surface(lv_obj_t * object);
lv_obj_t * meshcore_ui_panel(lv_obj_t * parent);
lv_obj_t * meshcore_ui_label(lv_obj_t * parent, const char * static_text,
                            const lv_font_t * font, uint32_t color);
bool meshcore_ui_compact(lv_obj_t * object);
/* Vertical scrolling in the CORE5 charter: thin violet gradient scrollbar
 * on a dark rail drawn only while the content overflows; right padding keeps
 * content clear of the rail. False if the draw callback cannot be added. */
bool meshcore_ui_scroller(lv_obj_t * obj);

#endif
