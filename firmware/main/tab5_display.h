#ifndef TAB5_DISPLAY_H
#define TAB5_DISPLAY_H
/* LVGL 10 on the Tab5: the 720 × 1280 portrait panel turned to the 1280 × 720
 * landscape CORE5 is designed for (90°, as M5Stack's own firmware does), and
 * the touch controller as a pointer. LVGL turns the touch points itself. */
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "lvgl/lvgl.h"

/* After lv_init(). NULL on failure (no memory). */
lv_display_t *tab5_display_start(esp_lcd_panel_handle_t panel, esp_lcd_touch_handle_t touch);
#endif
