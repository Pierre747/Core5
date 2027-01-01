#ifndef MESHCORE_SCREENSAVER_H
#define MESHCORE_SCREENSAVER_H
/* CORE5 screensaver (0.8.2, model A "Horloge"): on the black sleep screen,
 * the time in large digits, the date, and three pills (unread messages,
 * nodes heard in the last hour, radio). The whole block drifts by a few
 * pixels each minute so nothing stays lit in the same place for hours.
 * Nothing in it takes a touch: the sleep screen under it wakes the device.
 *
 * 1.0.9, two more styles (meshcore_saver_style_t, Options > Screen and
 * lock): B "Radar", a scope whose beam turns slowly over the nodes heard
 * (the Home radar's plots), the time under it; C "Watch board", the time
 * and a short log: unread messages, nodes heard, the last one heard, the
 * radio, the battery. Both drift as A does.
 *
 * UI thread only. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include "app/meshcore_prefs.h"
#include "meshcore_radar.h"
#include <stdbool.h>
#include <stdint.h>
#include <time.h>

typedef struct {
    int unread;            /* messages not read, -1 unknown */
    int heard;             /* nodes heard in the last hour, -1 unknown */
    meshcore_link_state_t link;
    uint32_t frequency_hz; /* 0 unknown */
    /* 1.0.9 */
    int battery;           /* percent, -1 unknown */
    bool charging;
    char last_name[32];    /* the node heard last, "" none */
    uint32_t last_age_s;
    meshcore_radar_plot_t plots[MESHCORE_RADAR_MAX_PLOTS]; /* the radar style's */
    size_t plot_count;
    char range[16];        /* its outer ring, "" none located */
} meshcore_screensaver_info_t;

#define MESHCORE_SAVER_BOARD_ROWS 5U
#define MESHCORE_SAVER_SWEEP_MS 125U /* the beam: 3° a step, a turn in 15 s */

/* Full size in parent, transparent. NULL on failure (nothing left). */
lv_obj_t *meshcore_screensaver_create(lv_obj_t *parent, bool compact);
/* Texts and drift for that moment; info NULL: pills say "—". Labels are
 * only set when their text changes (no redraw otherwise). 1.1.2: true
 * when the time shown changed (a new minute drawn). */
bool meshcore_screensaver_refresh(lv_obj_t *saver, const meshcore_screensaver_info_t *info, bool clock_24h,
                                  time_t now);
/* 1.0.9: which style shows (the others hidden); the beam turns only while
 * the radar is on screen. */
void meshcore_screensaver_set_style(lv_obj_t *saver, meshcore_saver_style_t style);

typedef struct {
    char time[16], date[48], unread[48], heard[48], radio[64], hint[48];
    int32_t drift_x, drift_y;
    bool unread_lit; /* the messages pill stands out (something unread) */
    /* 1.0.9 */
    meshcore_saver_style_t style;
    size_t blips;           /* radar: nodes drawn */
    uint16_t sweep_degrees; /* radar: the beam, 0 = north */
    char radar_info[96];    /* radar: under the time */
    char board[MESHCORE_SAVER_BOARD_ROWS][2][64]; /* board: key, value */
} meshcore_screensaver_snapshot_t;
bool meshcore_screensaver_snapshot(lv_obj_t *saver, meshcore_screensaver_snapshot_t *out);

/* Texts alone, for tests and the simulator. */
void meshcore_screensaver_unread_text(int unread, char *out, size_t size);
void meshcore_screensaver_heard_text(int heard, char *out, size_t size);
void meshcore_screensaver_radio_text(meshcore_link_state_t link, uint32_t frequency_hz, char *out, size_t size);
/* 1.0.9, the board's lines. */
void meshcore_screensaver_last_text(const char *name, uint32_t age_s, char *out, size_t size);
void meshcore_screensaver_battery_text(int percent, bool charging, char *out, size_t size);
#endif
