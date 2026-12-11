#ifndef MESHCORE_CHROME_H
#define MESHCORE_CHROME_H
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
/* Chrome drawn directly on the navigation, preserving tabview children:
 * top bar (brand, status bar), footer and rail icons. */
typedef struct meshcore_chrome meshcore_chrome_t;
/* Owned by the navigation and freed with it; NULL on failure. */
meshcore_chrome_t *meshcore_chrome_attach(lv_obj_t *navigation);
/* Borrows model (NULL: show unknown values). The owner forwards model
 * changes with meshcore_chrome_refresh(), which redraws the top bar only
 * when its device status changed. */
bool meshcore_chrome_bind_model(meshcore_chrome_t *chrome, const meshcore_model_t *model);
void meshcore_chrome_refresh(meshcore_chrome_t *chrome);
bool meshcore_chrome_style_button(lv_obj_t *button, unsigned int index);
/* The footer tells where the data comes from: the radio module's link on
 * the Tab5 ("DONNÉES RÉELLES • UNIT C6L CONNECTÉ", "AUCUN MODULE RADIO
 * CONNECTÉ"); in the PC simulator (set true there only) its demo data. */
void meshcore_chrome_set_simulated(bool simulated);
/* The footer's right-hand text for this link (tests). */
const char *meshcore_chrome_source_text(const meshcore_model_t *model);
#endif
