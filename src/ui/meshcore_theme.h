#ifndef MESHCORE_THEME_H
#define MESHCORE_THEME_H
/* 1.0.7: the colours of CORE5 in one place. The screens are drawn with the
 * colours of the violet design; each colour goes through the palette chosen
 * in Options (meshcore_prefs_t.palette), set once at start:
 *
 *   violet   as drawn;
 *   amber    the violets turned to amber, the pinks to red, the ambers
 *            of the design (warnings) to orange;
 *   glacier  the violets turned to an icy blue, the cyans to mint;
 *   day      light: every lightness turned over (dark ground, light text
 *            become light ground, dark text), the violets to a deep blue.
 *
 * Every file of src/ui that writes lv_color_hex() includes this header
 * after LVGL: lv_color_hex() is then meshcore_theme_color(). Pictures (map
 * tiles, emoji, camera) are not colours and are never changed. Night vision
 * stays a filter over the whole screen, whatever the palette. */
#include "lvgl/lvgl.h"
#include "app/meshcore_prefs.h"
#include <stdint.h>

/* The palette of the screens built from now on (Options: at start). */
void meshcore_theme_use(meshcore_palette_t palette);
meshcore_palette_t meshcore_theme_used(void);

/* A colour of the violet design (0xRRGGBB) in a palette. No LVGL. */
uint32_t meshcore_theme_map(meshcore_palette_t palette, uint32_t rgb);

/* lv_color_hex() through the palette in use. */
lv_color_t meshcore_theme_color(uint32_t rgb);

#ifndef MESHCORE_THEME_IMPLEMENTATION
#undef lv_color_hex
#define lv_color_hex(rgb) meshcore_theme_color(rgb)
#endif

#endif
