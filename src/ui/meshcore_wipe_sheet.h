#ifndef MESHCORE_WIPE_SHEET_H
#define MESHCORE_WIPE_SHEET_H
/* Emergency wipe (0.9.21): the sheet over every screen that asks « Erase
 * everything? », then erases and restarts.
 *
 * 1. Radio: every contact and repeater kept by the Unit C6L removed
 *    (meshcore_model_request_wipe), at most RADIO_WAIT_MS; the nodes leave
 *    the model too. Without a radio, skipped.
 * 2. Files: the platform stops writing the history and names the other
 *    storage to clear (meshcore_device_wipe_prepare), then meshcore_wipe
 *    clears both roots in a thread.
 * 3. Restart after 2 s (meshcore_device_restart); without one (simulator),
 *    a CLOSE button.
 * The settings, the PIN, the language packs and the permanent maps stay.
 *
 * UI thread only. One sheet at a time. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include <stdbool.h>

typedef enum {
    MESHCORE_WIPE_SHEET_ASK,     /* « Erase everything? » */
    MESHCORE_WIPE_SHEET_RADIO,   /* removing the radio's contacts */
    MESHCORE_WIPE_SHEET_FILES,   /* removing the files */
    MESHCORE_WIPE_SHEET_DONE,    /* erased: restarting, or CLOSE */
} meshcore_wipe_sheet_step_t;

/* The model whose radio is cleared (NULL: none). */
void meshcore_wipe_sheet_bind_model(meshcore_model_t *model);
/* Opens the sheet on the top layer; NULL when one is open already or on
 * failure. It deletes itself on CANCEL or CLOSE. */
lv_obj_t *meshcore_wipe_sheet_open(bool compact);
/* The sheet open now, or NULL. */
lv_obj_t *meshcore_wipe_sheet_current(void);

typedef struct {
    meshcore_wipe_sheet_step_t step;
    lv_obj_t *erase, *cancel, *close;
    char status[200];
    bool files_ok;
} meshcore_wipe_sheet_snapshot_t;
bool meshcore_wipe_sheet_snapshot(meshcore_wipe_sheet_snapshot_t *out);

#endif
