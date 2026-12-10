#ifndef TAB5_WIFI_H
#define TAB5_WIFI_H
/* Wi-Fi of the Tab5 through its ESP32-C6 (ESP-Hosted over SDIO, the usual
 * esp_wifi API on the P4, served by the C6).
 *
 * Start-up, without blocking the screen: a task powers the C6 (expander
 * 0x44, P0), starts ESP-Hosted and waits for the C6 to answer, and logs its
 * firmware version; an LVGL timer then starts the Wi-Fi manager
 * (app/meshcore_wifi, the esp_wifi backend of src/platform/esp32), the
 * Internet check and the HTTPS transport of the map tiles, and binds them
 * to the status bar and Options > Wi-Fi (ui/meshcore_connectivity).
 *
 * Passwords stay in RAM in this beta: the encrypted NVS the decisions of
 * 9 December plan needs an eFuse key burnt only with Pierre's consent. */
#include "app/meshcore_model.h"
#include "esp_err.h"

esp_err_t tab5_wifi_start(meshcore_model_t *model);
#endif
