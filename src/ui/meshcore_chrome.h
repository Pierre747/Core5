#ifndef MESHCORE_CHROME_H
#define MESHCORE_CHROME_H
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
/* Chrome drawn directly on the navigation, preserving tabview children:
 * top bar (brand, status bar), footer and rail icons. */
typedef struct meshcore_chrome meshcore_chrome_t;
/* Owned by the navigation and freed with it; NULL on failure. */
meshcore_chrome_t *meshcore_chrome_attach(lv_obj_t *navigation);
/* Borrows model (NULL: show unknown values) and redraws the top bar when its
 * device status changes. The model must outlive the binding: bind NULL or
 * delete the navigation first. False if the model has no free listener. */
bool meshcore_chrome_bind_model(meshcore_chrome_t *chrome, meshcore_model_t *model);
bool meshcore_chrome_style_button(lv_obj_t *button, unsigned int index);
#endif
