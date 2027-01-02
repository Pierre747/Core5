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
    uint32_t frames;       /* refreshes that drew something */
    uint32_t pixels;       /* drawn, turned and copied */
    uint32_t presses;      /* finger put down */
    uint32_t pinches_logged; /* two-finger gestures logged (the first three) */
    uint32_t touch_errors; /* failed reads of the touch controller */
    uint32_t touch_stuck;  /* reports frozen on one point, treated as released */
    uint32_t refresh_us;   /* spent in LVGL refreshes (layout, rendering, flushing) */
    uint32_t flush_us;     /* of which turning and writing to the panel */
    uint32_t night_us;     /* 0.9.44: of which the night vision filter (in the flush) */
    uint32_t layout_us;    /* of which updating layouts (before drawing) */
    uint32_t render_us;    /* of which drawing (all the areas) */
    uint32_t touch_us;     /* reading the touch controller (I2C) */
    uint32_t int_polls, int_low;              /* polls, and those with the INT line low */
    uint32_t touch_int_low, touch_int_high;   /* polls with a finger, by INT level */
    uint32_t lost;         /* transfers whose end never came (given up) */
    uint32_t cpu_areas;    /* 1.0.8: thin or odd areas the CPU turned instead of the PPA */
    bool pressed;
} tab5_display_stats_t;
void tab5_display_stats(tab5_display_stats_t *out);
/* 1.1.2 (diagnostic): from the main loop, each pass; logs the panel's late
 * frames and MIPI-DSI link errors as they come, and a frame-rate line once
 * a minute. */
void tab5_display_watch(void);
/* While the camera streams (0.9.12): no PPA, the CPU turns the areas. */
void tab5_display_pause_ppa(bool pause);

/* After lv_init(). NULL on failure (no memory). */
lv_display_t *tab5_display_start(esp_lcd_panel_handle_t panel, esp_lcd_touch_handle_t touch);
#endif
