/* LVGL 10 display and touch for the Tab5.
 *
 * Partial rendering into two screen-sized buffers in PSRAM. (Bands in
 * internal RAM, faster to draw into, are built only with
 * TAB5_INTERNAL_BANDS=1: in 0.3.1 they left too little internal RAM, where
 * every allocation under 4 KB goes, and the Tab5 restarted in a loop.)
 * Each area LVGL draws is turned 90°
 * (lv_draw_rotate) into a third buffer and copied to the panel's frame
 * buffer by esp_lcd (DMA2D). The copy being asynchronous, the panel's
 * "colour transfer done" event tells LVGL the area is flushed.
 * Pattern of Espressif's esp_lvgl_port (software rotation, MIPI-DSI). */
#include "tab5_display.h"
#include "tab5_board.h"
#include "esp_heap_caps.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "tab5-lvgl";

/* ../lv_conf.h must have loaded lv_conf_tab5.h (not the simulator's values). */
#if LV_COLOR_DEPTH != 16 || LV_USE_SDL || LV_USE_STDLIB_MALLOC != LV_STDLIB_CLIB
#error "LVGL is not configured for the Tab5: check ../lv_conf.h and lv_conf_tab5.h"
#endif

#define ROTATION LV_ROTATION_90
#define BUFFER_ALIGN 64 /* cache line of the PSRAM; DMA2D reads it */
#ifndef TAB5_INTERNAL_BANDS
#define TAB5_INTERNAL_BANDS 0
#endif
#define BAND_LINES 32    /* of the 720 landscape lines: 80 KB a buffer */

typedef struct {
    esp_lcd_panel_handle_t panel;
    esp_lcd_touch_handle_t touch;
    uint8_t *turned; /* the area turned to the panel's orientation */
} glue_t;

static glue_t glue;
static tab5_display_stats_t stats;

void tab5_display_stats(tab5_display_stats_t *out)
{
    if (out != NULL)
        *out = stats;
}

static bool copied(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t *data, void *user)
{
    (void)panel;
    (void)data;
    lv_display_flush_ready((lv_display_t *)user);
    return false;
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    lv_area_t a = *area;
    int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    lv_color_format_t cf = lv_display_get_color_format(display);
    uint32_t w_stride = lv_draw_buf_width_to_stride((uint32_t)w, cf);
    uint32_t h_stride = lv_draw_buf_width_to_stride((uint32_t)h, cf);
    lv_draw_rotate(pixels, glue.turned, w, h, (int32_t)w_stride, (int32_t)h_stride, ROTATION, cf);
    lv_display_rotate_area(display, &a);
    stats.pixels += (uint32_t)(w * h);
    if (lv_display_flush_is_last(display))
        ++stats.frames;
    esp_err_t err = esp_lcd_panel_draw_bitmap(glue.panel, a.x1, a.y1, a.x2 + 1, a.y2 + 1, glue.turned);
    if (err != ESP_OK) { /* no transfer: no event coming either */
        ESP_LOGW(TAG, "draw_bitmap: %s", esp_err_to_name(err));
        lv_display_flush_ready(display);
    }
}

static void touch_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    esp_lcd_touch_point_data_t point = {0};
    uint8_t count = 0;
    data->state = LV_INDEV_STATE_RELEASED;
    if (glue.touch == NULL)
        return;
    esp_err_t err = esp_lcd_touch_read_data(glue.touch);
    if (err != ESP_OK) {
        if (stats.touch_errors++ == 0)
            ESP_LOGW(TAG, "touch: read failed (%s)", esp_err_to_name(err));
        return;
    }
    if (esp_lcd_touch_get_data(glue.touch, &point, &count, 1) == ESP_OK && count > 0) {
        data->point.x = point.x; /* panel coordinates: LVGL applies the rotation */
        data->point.y = point.y;
        data->state = LV_INDEV_STATE_PRESSED;
        if (!stats.pressed) {
            stats.pressed = true;
            if (stats.presses++ < 5) /* the first ones: is the finger where it should be? */
                ESP_LOGI(TAG, "touch: finger at panel %u,%u", (unsigned)point.x, (unsigned)point.y);
        }
    } else {
        stats.pressed = false;
    }
}

static void *buffer(size_t size, bool internal)
{
    if (internal)
        return heap_caps_aligned_calloc(BUFFER_ALIGN, 1, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    void *p = heap_caps_aligned_calloc(BUFFER_ALIGN, 1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    if (p == NULL)
        p = heap_caps_aligned_calloc(BUFFER_ALIGN, 1, size, MALLOC_CAP_SPIRAM);
    return p;
}

/* Three buffers of size bytes, all in the same memory; false if one fails. */
static bool buffers(size_t size, bool internal, void **a, void **b, void **turned)
{
    *a = buffer(size, internal);
    *b = buffer(size, internal);
    *turned = buffer(size, internal);
    if (*a != NULL && *b != NULL && *turned != NULL)
        return true;
    heap_caps_free(*a);
    heap_caps_free(*b);
    heap_caps_free(*turned);
    *a = *b = *turned = NULL;
    return false;
}

lv_display_t *tab5_display_start(esp_lcd_panel_handle_t panel, esp_lcd_touch_handle_t touch)
{
    /* RGB565; the landscape lines are the panel's height. */
    size_t bytes = (size_t)TAB5_PANEL_HEIGHT * BAND_LINES * 2;
    bool internal = TAB5_INTERNAL_BANDS;
    void *a = NULL, *b = NULL, *turned = NULL;
    if (!internal || !buffers(bytes, true, &a, &b, &turned)) {
        internal = false;
        bytes = (size_t)TAB5_PANEL_WIDTH * TAB5_PANEL_HEIGHT * 2;
        if (!buffers(bytes, false, &a, &b, &turned)) {
            ESP_LOGE(TAG, "no memory for the display buffers");
            return NULL;
        }
    }
    glue.panel = panel;
    glue.touch = touch;
    glue.turned = turned;
    lv_display_t *display = lv_display_create(TAB5_PANEL_WIDTH, TAB5_PANEL_HEIGHT);
    if (display == NULL) {
        ESP_LOGE(TAG, "no memory for the display");
        heap_caps_free(a);
        heap_caps_free(b);
        heap_caps_free(turned);
        glue.turned = NULL;
        return NULL;
    }
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, a, b, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_rotation(display, ROTATION);
    const esp_lcd_dpi_panel_event_callbacks_t events = {.on_color_trans_done = copied};
    if (esp_lcd_dpi_panel_register_event_callbacks(panel, &events, display) != ESP_OK)
        ESP_LOGW(TAG, "no transfer event: flushes may stall");
    if (touch != NULL) {
        lv_indev_t *indev = lv_indev_create();
        if (indev != NULL) {
            lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
            lv_indev_set_read_cb(indev, touch_read);
            lv_indev_set_display(indev, display);
        }
    }
    ESP_LOGI(TAG, "internal RAM left: %u KB", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    if (internal)
        ESP_LOGI(TAG, "LVGL %dx%d (turned 90°), buffers in internal RAM: bands of %d lines, %u KB each",
                 (int)lv_display_get_horizontal_resolution(display), (int)lv_display_get_vertical_resolution(display),
                 BAND_LINES, (unsigned)(bytes / 1024));
    else
        ESP_LOGI(TAG, "LVGL %dx%d (turned 90°), whole-screen buffers in PSRAM",
                 (int)lv_display_get_horizontal_resolution(display), (int)lv_display_get_vertical_resolution(display));
    return display;
}
