#ifndef MESHCORE_RADAR_H
#define MESHCORE_RADAR_H
#include "lvgl/lvgl.h"
#include <stddef.h>

#define MESHCORE_RADAR_MAX_NODES 8
#define MESHCORE_RADAR_PERIOD_MS 40U
#define MESHCORE_RADAR_REVOLUTION_MS 12000U
#define MESHCORE_RADAR_ECHO_MS 1800U
#define MESHCORE_RADAR_WAVE_MS 1200U

/* Purely illustrative coordinates inside a unit disc, in thousandths.
 * These are neither geography nor actual radio measurements. */
typedef struct { int16_t x; int16_t y; } meshcore_radar_node_t;
typedef struct {
    uint32_t updates;
    uint16_t angle_tenths;
    size_t node_count;
    bool running;
} meshcore_radar_snapshot_t;

/* Read-only diagnostic of the same envelope used by the renderer. Time is
 * animation time: echoes freeze while the radar is paused. */
typedef struct {
    uint32_t detections;
    uint16_t age_ms;
    uint16_t wave_progress; /* 0..1000 */
    lv_opa_t brightness;
    lv_opa_t wave_opacity;
    bool active;
} meshcore_radar_echo_snapshot_t;

/* LVGL thread only. Parent must be live. Starts paused; host controls visibility.
 * One checked state allocation + one owned timer; Vector style optionally owns
 * a 64 KiB decoration mask. Delete via lv_obj_delete().
 * Object user_data is reserved. Do not call any API with a deleted object. */
lv_obj_t * meshcore_radar_create(lv_obj_t * parent);
/* Presentation only: preserves the V2 detection and echo state machine. */
void meshcore_radar_set_opacity(lv_obj_t * radar, lv_opa_t opacity);
bool meshcore_radar_set_vector_style(lv_obj_t * radar, bool enabled);
void meshcore_radar_set_active(lv_obj_t * radar, bool active);
/* Validates and copies the array, retaining no caller pointer; count 0 clears it. */
bool meshcore_radar_set_nodes(lv_obj_t * radar, const meshcore_radar_node_t * nodes, size_t count);
bool meshcore_radar_snapshot(lv_obj_t * radar, meshcore_radar_snapshot_t * output);
bool meshcore_radar_echo_snapshot(lv_obj_t * radar, size_t index,
                                  meshcore_radar_echo_snapshot_t * output);
#endif
