#ifndef MESHCORE_STORAGE_VIEW_H
#define MESHCORE_STORAGE_VIEW_H
/* Options › Storage › Content (0.9.19): what CORE5 keeps on the microSD (or
 * in the Tab5 memory without one), by kind, with the free space, and three
 * clean-ups: the map cache, the logs, every backup but the newest (each asks
 * CONFIRM first). Measured in a thread (meshcore_storage_usage) when the
 * page comes into view, when the card changes, after a clean-up, and on
 * MEASURE AGAIN; the page polls the result twice a second. LVGL thread. */
#include "app/meshcore_storage_usage.h"
#include "lvgl/lvgl.h"
#include <stdbool.h>

/* A section in column; NULL on failure. One view at a time (one thread). */
lv_obj_t *meshcore_storage_view_create(lv_obj_t *column, bool compact);

#define MESHCORE_STORAGE_VIEW_LINE 160U
typedef struct {
    bool measuring, measured;
    char summary[MESHCORE_STORAGE_VIEW_LINE]; /* where, how much, free */
    char status[MESHCORE_STORAGE_VIEW_LINE];  /* after a clean-up */
    char value[MESHCORE_USAGE_COUNT][MESHCORE_STORAGE_VIEW_LINE];
    lv_obj_t *clean[MESHCORE_USAGE_COUNT]; /* NULL where none is offered */
    lv_obj_t *again;
    meshcore_usage_t usage;
} meshcore_storage_view_snapshot_t;
bool meshcore_storage_view_snapshot(lv_obj_t *view, meshcore_storage_view_snapshot_t *out);
/* One look at the thread now (tests; the timer does it every 500 ms). */
void meshcore_storage_view_poll(lv_obj_t *view);

#endif
