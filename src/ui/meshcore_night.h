#ifndef MESHCORE_NIGHT_H
#define MESHCORE_NIGHT_H
/* 0.9.44: night vision on the Tab5. Each pixel sent to the screen becomes a
 * red of its own brightness (the brightest of its red, green and blue):
 * every colour stays readable in red, cyan and green included. The former
 * filter multiplied the screen by a red and so kept only the red part: a
 * cyan (Options: Position, Wi-Fi, Date and time) went grey (photo of the
 * 18/12). Pure C, no LVGL: applied in the firmware's flush, on each band,
 * before the PPA turns it. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* RGB565 pixels (native order), w x h, stride in bytes, changed in place. */
void meshcore_night_rgb565(uint8_t *pixels, int32_t w, int32_t h, uint32_t stride);
/* One pixel (for tests). */
uint16_t meshcore_night_pixel(uint16_t rgb565);
/* 1.0.9 (issue #8, the DAY theme in night vision "in negative"): a light
 * theme's brightness is turned over first, so its white ground goes black
 * and its dark text bright red, as with the dark themes. Set at start with
 * the palette (meshcore_device_apply_palette). */
void meshcore_night_set_light(bool light);
bool meshcore_night_light(void);
#endif
