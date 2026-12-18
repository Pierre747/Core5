#ifndef MESHCORE_BLE_PANEL_H
#define MESHCORE_BLE_PANEL_H
/* 0.9.36: pairing a MeshCore companion over Bluetooth, in Options › LoRa
 * radio › Radio module and in the set-up assistant (the same panel):
 *   a line: the companion paired and its state, or what to do;
 *   SEARCH (8 s) and FORGET;
 *   the companions found, one button each (name, signal);
 *   a touch on one: its PIN on a keypad (123456 by default, or the one on
 *   the companion's screen), then CONNECT goes to the firmware.
 * It reads meshcore_ble_status() and the settings (the companion paired)
 * and sends requests (meshcore_ble_request_*). UI thread. */
#include "lvgl/lvgl.h"
#include "app/meshcore_ble_link.h"
#include "app/meshcore_prefs.h"
#include <stdbool.h>

lv_obj_t *meshcore_ble_panel_create(lv_obj_t *parent, bool compact);
/* Again from the status (a timer of the panel does it every 500 ms). */
void meshcore_ble_panel_update(lv_obj_t *panel);
/* 0.9.37: the Bluetooth mode was just chosen: with no companion paired,
 * the search starts at once (it waits for Bluetooth if it is starting). */
void meshcore_ble_panel_activate(lv_obj_t *panel);

typedef struct {
    lv_obj_t *search, *forget, *pad;
    lv_obj_t *found[MESHCORE_BLE_FOUND_MAX]; /* NULL past the end */
    lv_obj_t *others[MESHCORE_BLE_OTHERS_MAX]; /* 0.9.37 */
    bool waiting;                              /* a search waits for Bluetooth */
    lv_obj_t *cancel;                          /* 0.9.38: CANCEL (PIN, connection, pairing) */
    lv_obj_t *known[MESHCORE_PREFS_BLE_OTHERS]; /* 0.9.40: other companions paired before */
    bool connecting;                           /* a pairing started here is under way */
    char line[300];
    bool pin_shown;
} meshcore_ble_panel_snapshot_t;
bool meshcore_ble_panel_snapshot(lv_obj_t *panel, meshcore_ble_panel_snapshot_t *out);
#endif
