#ifndef MESHCORE_NET_ESP_H
#define MESHCORE_NET_ESP_H
/* Network pieces of the Tab5 (ESP-IDF). NOT BUILT NOR TESTED here: to
 * validate on the hardware (docs/archive/VERIFICATION_TAB5.md).
 *
 * Start-up order on the Tab5:
 *   meshcore_keys_nvs_backend(&keys)        encrypted partition core5_keys
 *   meshcore_keys_init(..., test_answers = false); meshcore_map_set_keys()
 *   meshcore_http_esp_transport(&t);        meshcore_map_set_transport(&t)
 *   meshcore_net_probe_init(&probe, &t)
 *   meshcore_wifi_init(&wifi, esp backend, nvs store, probe)
 *   meshcore_connectivity_start(&wifi, &model)
 * Download threads: esp_pthread_set_cfg() before, 16 KiB stack, priority
 * under the MeshCore and LVGL tasks, PSRAM for MESHCORE_TILES_ALLOC. */
#include "app/meshcore_http.h"
#include "app/meshcore_wifi.h"

bool meshcore_http_esp_transport(meshcore_http_transport_t *transport);
meshcore_wifi_backend_t meshcore_wifi_esp_backend(void);
meshcore_wifi_store_t meshcore_wifi_nvs_store(void);
#endif
