#ifndef MESHCORE_RADAR_H
#define MESHCORE_RADAR_H
#include "lvgl/lvgl.h"
#include <stddef.h>

#define MESHCORE_RADAR_MAX_NODES 8
#define MESHCORE_RADAR_PERIOD_MS 40U
/* Without animations (meshcore_motion_set_animated(false), the Tab5): the
 * timer still advances the state twice a second, but the scope is drawn
 * still (no sweep, nodes as plain dots) and never invalidated by it. */
#define MESHCORE_RADAR_STILL_PERIOD_MS 500U
#define MESHCORE_RADAR_REVOLUTION_MS 12000U
#define MESHCORE_RADAR_ECHO_MS 1800U
#define MESHCORE_RADAR_WAVE_MS 1200U
/* Named contacts (SITREP): a pool of identities shown one after another at
 * random places, each with a target box, a leader line and a two-line tag,
 * like a naval radar track. Illustrative only: neither bearing nor range. */
#define MESHCORE_RADAR_MAX_CONTACTS 12
#define MESHCORE_RADAR_MAX_TRACKS 5
#define MESHCORE_RADAR_CALLSIGN_SIZE 12
#define MESHCORE_RADAR_NAME_SIZE 40
#define MESHCORE_RADAR_TRACK_APPEAR_MS 350U
#define MESHCORE_RADAR_TRACK_FADE_MS 600U

/* Purely illustrative coordinates inside a unit disc, in thousandths.
 * These are neither geography nor actual radio measurements. */
typedef struct { int16_t x; int16_t y; } meshcore_radar_node_t;
typedef struct {
    uint32_t updates;
    uint16_t angle_tenths;
    size_t node_count;
    bool running;
    size_t contact_count; /* identities in the pool */
    size_t track_count;   /* contacts on screen now */
} meshcore_radar_snapshot_t;

typedef struct {
    char callsign[MESHCORE_RADAR_CALLSIGN_SIZE]; /* "RPT-4021" */
    char name[MESHCORE_RADAR_NAME_SIZE];         /* "RELAIS CRÊTE" (UTF-8) */
} meshcore_radar_contact_t;

typedef struct {
    size_t contact;     /* index in the pool */
    int16_t x, y;       /* thousandths of the radius, inside the disc */
    uint32_t age_ms, life_ms;
    lv_opa_t opacity;   /* appear flicker, then fade out */
} meshcore_radar_track_snapshot_t;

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
/* Copies the pool (count 0 clears it and the tracks). Contacts then appear
 * one after another, 2 to 4 at a time, each for 4.5-8.5 s at a random
 * place, never two in the same spot nor two tags over each other; time is
 * animation time. Callsigns and
 * names must be non-empty strings that fit, names valid UTF-8. */
bool meshcore_radar_set_contacts(lv_obj_t * radar, const meshcore_radar_contact_t * contacts, size_t count);
/* index < track_count of the snapshot. */
bool meshcore_radar_track_snapshot(lv_obj_t * radar, size_t index, meshcore_radar_track_snapshot_t * output);
bool meshcore_radar_echo_snapshot(lv_obj_t * radar, size_t index,
                                  meshcore_radar_echo_snapshot_t * output);
#endif
