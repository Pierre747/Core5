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
 * Passwords: see tab5_wifi.c (store). Previously: passwords stay in RAM in this beta: the encrypted NVS the decisions of
 * 9 December plan needs an eFuse key burnt only with Pierre's consent. */
#include "app/meshcore_model.h"
#include "esp_err.h"

esp_err_t tab5_wifi_start(meshcore_model_t *model);
/* 1.1.3 (careful start after a brown-out): Wi-Fi not started yet, the C6
 * left off; Options shows reason, and its Wi-Fi switch starts it. A later
 * tab5_wifi_start() starts it too (once: a second start does nothing). */
esp_err_t tab5_wifi_hold(meshcore_model_t *model, const char *reason);
/* Where the sealed passwords live (core5/wifi.bin under root): the microSD,
 * or the internal store without a card (0.9.11); NULL: RAM only. Before
 * tab5_wifi_start. */
void tab5_wifi_set_store(const char *root, bool internal);
/* Called in the LVGL thread with the network time (Unix seconds) a few
 * seconds after each Wi-Fi connection, then every hour. */
void tab5_wifi_set_time_hook(void (*hook)(int64_t epoch));
/* Networks in core5/wifi.bin when last read or written, -1 when the file is
 * not used (no card, Wi-Fi not started); readable: by this Tab5's key. */
int tab5_wifi_card_networks(bool *readable);
/* Reads core5/wifi.bin again (Options > Outils > RÉCUPÉRER), LVGL thread. */
bool tab5_wifi_card_reload(void);
/* 0.9.36: the ESP32-C6 answers over SDIO (its Bluetooth can start). */
bool tab5_wifi_c6_ready(void);
/* 0.9.37: the ESP-Hosted major version of the C6 firmware (1 for the 1.4.1
 * of the Tab5 as sold), 0 when it did not tell. */
int tab5_wifi_c6_major(void);
#endif
