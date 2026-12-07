#ifndef MESHCORE_OPTIONS_ICONS_H
#define MESHCORE_OPTIONS_ICONS_H
/* Icons of the three Options families, drawn as strokes like the
 * navigation icons (meshcore_chrome.c), at any size:
 * - Affichage et verrouillage: a screen on its stand, a padlock on it;
 * - Système: a gear;
 * - Mise à jour: a circular arrow around an arrow pointing down. */
#include "lvgl/lvgl.h"

typedef enum {
    MESHCORE_OPTIONS_ICON_DISPLAY = 0,
    MESHCORE_OPTIONS_ICON_SYSTEM,
    MESHCORE_OPTIONS_ICON_UPDATE,
    MESHCORE_OPTIONS_ICON_COUNT
} meshcore_options_icon_t;

/* Draws icon centred on (cx, cy) in a square of size px (designed on a 40
 * grid), strokes of width px. Nothing for an unknown icon. */
void meshcore_options_icon_draw(lv_layer_t *layer, meshcore_options_icon_t icon, int32_t cx, int32_t cy, int32_t size,
                                int32_t width, uint32_t colour);
#endif
