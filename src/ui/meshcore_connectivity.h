#ifndef MESHCORE_CONNECTIVITY_H
#define MESHCORE_CONNECTIVITY_H
/* Glue between the Wi-Fi manager and the rest: a timer steps the manager
 * (meshcore_wifi_step), tells the map whether Internet is reachable
 * (meshcore_map_set_network) and gives the status bar the real Wi-Fi state
 * (meshcore_model_set_wifi). UI thread. The manager and model are borrowed
 * and must outlive meshcore_connectivity_stop(). */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include "app/meshcore_wifi.h"

bool meshcore_connectivity_start(meshcore_wifi_t *wifi, meshcore_model_t *model);
void meshcore_connectivity_set_model(meshcore_model_t *model);
void meshcore_connectivity_stop(void);
/* The manager, or NULL before start. */
meshcore_wifi_t *meshcore_connectivity_wifi(void);
/* One step now (also what the timer does). */
void meshcore_connectivity_step(void);
#endif
