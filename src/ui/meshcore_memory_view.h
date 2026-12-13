#ifndef MESHCORE_MEMORY_VIEW_H
#define MESHCORE_MEMORY_VIEW_H
/* Options › Diagnostic › Memory (0.9.15): two gauges, drawn by hand.
 * - TAB5: concentric rings, free share of each memory in colour: internal
 *   RAM (outside, its free percentage in the middle), PSRAM, then the
 *   internal storage when it is in use (no microSD at start); a line each,
 *   with the least free RAM since start.
 * - MICROSD: one ring, free share of the card; free and total under it, or
 *   why there is none.
 * Read from meshcore_device_memory() when built, when it comes into view,
 * every 10 s while shown, and at once when the card is pulled out or put
 * back (checked every half second). LVGL thread. */
#include "lvgl/lvgl.h"
#include <stdbool.h>
#include <stdint.h>

/* A section in column; NULL on failure. */
lv_obj_t *meshcore_memory_view_create(lv_obj_t *column, bool compact);

#define MESHCORE_MEMORY_VIEW_LINE 128U
typedef struct {
    lv_obj_t *device, *card;           /* the two drawings */
    unsigned int device_rings;         /* 2, or 3 with the internal storage */
    unsigned int ram_free_pct, card_free_pct; /* in the middles (0 with no card) */
    bool card_present;
    char ram[MESHCORE_MEMORY_VIEW_LINE], psram[MESHCORE_MEMORY_VIEW_LINE], flash[MESHCORE_MEMORY_VIEW_LINE];
    char card_line[MESHCORE_MEMORY_VIEW_LINE];
} meshcore_memory_view_snapshot_t;
bool meshcore_memory_view_snapshot(lv_obj_t *view, meshcore_memory_view_snapshot_t *out);
/* Read again now (tests; the timer does it every 10 s). */
void meshcore_memory_view_refresh(lv_obj_t *view);
/* "168 KB", "23.0 MB", "56.2 GB" (1024 steps, decimal mark of the language). */
void meshcore_memory_view_size(uint64_t bytes, char *out, size_t size);

#endif
