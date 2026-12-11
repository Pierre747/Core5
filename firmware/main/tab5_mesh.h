#ifndef TAB5_MESH_H
#define TAB5_MESH_H
/* The Unit C6L on the Tab5's Grove port (PORT.A: G53 yellow, G54 white),
 * running the MeshCore companion firmware with its hardware serial
 * interface on its own Grove pins (G5 yellow, G4 white), 115 200 bauds.
 *
 * Which end transmits on which wire depends on how the C6L firmware was
 * built (SERIAL_RX/SERIAL_TX): the Tab5 starts with RX on G53 and swaps the
 * two pins after each start-up check that got no answer at all.
 *
 * Everything runs in the LVGL thread (an LVGL timer every 20 ms reads the
 * UART driver's buffer without waiting): the model needs no lock. */
#include "app/meshcore_model.h"
#include "esp_err.h"
#include <stdint.h>

esp_err_t tab5_mesh_start(meshcore_model_t *model);
/* UTC from the GPS (not a time set by hand): given to the radio. */
void tab5_mesh_set_time(int64_t epoch);
/* Same, and the radio's clock is set from it now (network time). */
void tab5_mesh_sync_clock(int64_t epoch);
/* Microseconds spent in the link's LVGL timer since start (perf line). */
uint32_t tab5_mesh_busy_us(void);
#endif
