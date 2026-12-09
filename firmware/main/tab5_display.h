#ifndef TAB5_DISPLAY_H
#define TAB5_DISPLAY_H
/* LVGL 10 on the Tab5: the 720 × 1280 portrait panel turned to the 1280 × 720
 * landscape CORE5 is designed for (90°, as M5Stack's own firmware does), and
 * the touch controller as a pointer. LVGL turns the touch points itself. */
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "lvgl/lvgl.h"

/* What the display and touch did since start, for the serial log. */
typedef struct {
    uint32_t frames;       /* complete refreshes sent to the panel */
    uint32_t pixels;       /* drawn, turned and copied */
    uint32_t presses;      /* finger put down */
    uint32_t touch_errors; /* failed reads of the touch controller */
    bool pressed;
} tab5_display_stats_t;
void tab5_display_stats(tab5_display_stats_t *out);

/* After lv_init(). NULL on failure (no memory). */
lv_display_t *tab5_display_start(esp_lcd_panel_handle_t panel, esp_lcd_touch_handle_t touch);
#endif
