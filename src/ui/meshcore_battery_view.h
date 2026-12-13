#ifndef MESHCORE_BATTERY_VIEW_H
#define MESHCORE_BATTERY_VIEW_H
/* Options › Diagnostic › Batterie (0.9.8): the level over the last 24 h
 * (meshcore_device_battery_log), the level now and the time left at the
 * current discharge. Drawn by hand (no chart widget): a line per reading,
 * the time on the cable shaded, a gap where readings are missing. Redrawn
 * every 30 s while shown. LVGL thread. */
#include "lvgl/lvgl.h"
#include <stdbool.h>

/* A section in column; NULL on failure. */
lv_obj_t *meshcore_battery_view_create(lv_obj_t *column, bool compact);

typedef struct {
    lv_obj_t *curve;      /* the drawing */
    char now[96];         /* "96 % • sur batterie" */
    char left[64];        /* "Encore environ 6 h" or why not */
    unsigned int points;  /* readings drawn last time */
} meshcore_battery_view_snapshot_t;
bool meshcore_battery_view_snapshot(lv_obj_t *view, meshcore_battery_view_snapshot_t *out);
/* Texts and curve again now (tests; the timer does it every 30 s). */
void meshcore_battery_view_refresh(lv_obj_t *view);

#endif
