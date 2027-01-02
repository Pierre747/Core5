#ifndef MESHCORE_POINTING_SHEET_H
#define MESHCORE_POINTING_SHEET_H
/* 1.2.1: antenna pointing, opened from a repeater's sheet (POINT THE
 * ANTENNA). Over the Contacts workspace: the repeater is measured again and
 * again (meshcore_pointing.h, a trace-route each time); two big numbers, the
 * SNR it hears you with and the one you hear it with, coloured from poor to
 * strong, the best of each, the RSSI of the answer, the last 40 measures as
 * bars, and a beep per measure whose pitch rises with the weaker of the two.
 * BEEP turns it off, START AGAIN clears the history. Measures run only while
 * the sheet shows. UI thread only; the model is borrowed. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include "app/meshcore_pointing.h"

/* Hidden at start; the handle is the scrim (child of workspace). */
lv_obj_t *meshcore_pointing_sheet_create(lv_obj_t *workspace, bool compact);
void meshcore_pointing_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model);
/* False for a node the model does not know, or not a repeater. */
bool meshcore_pointing_sheet_open(lv_obj_t *sheet, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
void meshcore_pointing_sheet_close(lv_obj_t *sheet);
/* Takes the measures and redraws (the sheet's own timer calls it too). */
void meshcore_pointing_sheet_update(lv_obj_t *sheet, uint32_t now_ms);

typedef struct {
    bool shown, beep;
    char title[96], up[32], down[32], best[96], rssi[96], status[160];
    unsigned int bars;   /* bars shown */
    unsigned int beeps;  /* beeps asked since it opened */
    lv_obj_t *close, *beep_button, *again;
    const meshcore_pointing_t *pointing;
} meshcore_pointing_sheet_snapshot_t;
bool meshcore_pointing_sheet_snapshot(lv_obj_t *sheet, meshcore_pointing_sheet_snapshot_t *output);
#endif
