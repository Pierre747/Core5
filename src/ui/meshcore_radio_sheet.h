#ifndef MESHCORE_RADIO_SHEET_H
#define MESHCORE_RADIO_SHEET_H
/* 0.9.40: the radio in one touch, from the RADIO chip of the home page: a
 * sheet over every screen with the four ports (AUTOMATIC, USB COMPANION,
 * BLUETOOTH COMPANION, UNIT C6L (GROVE)), what answers now, and in the
 * Bluetooth mode the pairing panel (search, PIN). A choice is kept in
 * prefs.txt at once, as in Options > LoRa radio; CLOSE goes back.
 * UI thread only. One sheet at a time. */
#include "lvgl/lvgl.h"
#include "app/meshcore_radio_link.h"
#include <stdbool.h>

/* Opens the sheet on the top layer; NULL when one is open or on failure.
 * It deletes itself on CLOSE. */
lv_obj_t *meshcore_radio_sheet_open(bool compact);
lv_obj_t *meshcore_radio_sheet_current(void);

/* "RADIO · BLUETOOTH": the chip of the home page (the mode chosen; plain
 * "RADIO" without the two ports, as in the simulator). ready: the radio
 * answers on that port. */
void meshcore_radio_sheet_chip_text(const meshcore_radio_link_status_t *link, char *out, size_t size, bool *ready);

/* Tests. */
typedef struct {
    lv_obj_t *modes[MESHCORE_RADIO_LINK_MODES]; /* by mode */
    lv_obj_t *ble, *close;
    char line[400];
} meshcore_radio_sheet_snapshot_t;
bool meshcore_radio_sheet_snapshot(meshcore_radio_sheet_snapshot_t *out);
#endif
