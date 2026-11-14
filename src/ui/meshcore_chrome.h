#ifndef MESHCORE_CHROME_H
#define MESHCORE_CHROME_H
#include "lvgl/lvgl.h"
/* Static chrome drawn directly on the navigation, preserving tabview children. */
bool meshcore_chrome_attach(lv_obj_t *navigation);
bool meshcore_chrome_style_button(lv_obj_t *button, unsigned int index);
#endif
