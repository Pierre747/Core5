#ifndef TAB5_POWER_H
#define TAB5_POWER_H
/* Battery of the Tab5 in the status bar: every 2 s an LVGL timer reads the
 * INA226 (pack voltage and current) and the USB-C presence, and writes the
 * level, charging and cable into the model (app/meshcore_battery). Charging
 * itself is enabled by tab5_board_power_init. */
#include "app/meshcore_model.h"
#include "esp_err.h"

esp_err_t tab5_power_start(meshcore_model_t *model);
/* Last reading, for the perf line of the serial log. */
void tab5_power_describe(char *out, size_t size);
#endif
