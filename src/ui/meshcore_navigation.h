#ifndef MESHCORE_NAVIGATION_H
#define MESHCORE_NAVIGATION_H

#include "lvgl/lvgl.h"

enum {
    MESHCORE_TAB_HOME,
    MESHCORE_TAB_MESSAGES,
    MESHCORE_TAB_CONTACTS,
    MESHCORE_TAB_NETWORK,
    MESHCORE_TAB_SETTINGS,
    MESHCORE_TAB_COUNT
};

/* Create a native LVGL tabview on the LVGL thread after display initialization.
 * Parent must be live and non-NULL. Returns NULL on failure.
 * Parent owns the entire tree, including LVGL's navigation callbacks.
 * No application pointers are retained; delete the result or its parent.
 * Use lv_tabview_* with this object for programmatic navigation; indices must
 * be less than MESHCORE_TAB_COUNT. */
lv_obj_t * meshcore_navigation_create(lv_obj_t * parent);

#endif
