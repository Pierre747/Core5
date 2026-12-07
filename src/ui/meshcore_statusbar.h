#ifndef MESHCORE_STATUSBAR_H
#define MESHCORE_STATUSBAR_H
/* Status bar contents: clock in the centre, Wi-Fi and battery on the right.
 * Drawn into the top band of the navigation by meshcore_chrome; values come
 * from the device status of the data model. NULL means "unknown". */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

#define MESHCORE_STATUSBAR_CLOCK_SIZE 10U  /* "23:59" or "11:59 PM" + NUL */
#define MESHCORE_STATUSBAR_BATTERY_SIZE 8U /* "100 %" or "—" + NUL */

/* "14:32", or "--:--" when the time is unknown. */
void meshcore_statusbar_clock_text(const meshcore_device_status_t *device, char output[MESHCORE_STATUSBAR_CLOCK_SIZE]);
/* 24-hour clock (default) or 12-hour with AM/PM (Options > Affichage). */
void meshcore_statusbar_set_24h(bool twenty_four);
/* "78 %", or "—" when the battery level is unknown. */
void meshcore_statusbar_battery_text(const meshcore_device_status_t *device,
                                     char output[MESHCORE_STATUSBAR_BATTERY_SIZE]);
/* Lit arcs of the Wi-Fi icon: 0 when not connected or without RSSI, then
 * 1 below -70 dBm, 2 from -70 dBm, 3 from -60 dBm. */
unsigned int meshcore_statusbar_wifi_bars(const meshcore_device_status_t *device);
/* True when a charging cable is detected: a bolt is drawn in the battery. */
bool meshcore_statusbar_cable(const meshcore_device_status_t *device);
/* True when the battery is known, not charging and at 15 % or less. */
bool meshcore_statusbar_battery_low(const meshcore_device_status_t *device);

/* Draws into band, the top bar area. compact omits the battery percentage. */
void meshcore_statusbar_draw(lv_layer_t *layer, const lv_area_t *band, const meshcore_device_status_t *device,
                             bool compact);
#endif
