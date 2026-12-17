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
bool meshcore_statusbar_24h(void);
/* A time of day as the clock shows it (0.9.9): "21:05" or "9:05 PM";
 * 9 bytes are enough. */
void meshcore_statusbar_hm_text(unsigned int hour, unsigned int minute, char *out, size_t size);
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

/* Modes shown as small icons right of the clock (0.9.1), so a quiet or
 * cut-off Tab5 says so on every page. */
#define MESHCORE_STATUSBAR_DND 1U     /* Ne pas déranger: crossed-out bell */
#define MESHCORE_STATUSBAR_OFFLINE 2U /* Hors ligne: crossed-out cloud */
#define MESHCORE_STATUSBAR_UPDATE 4U  /* 0.9.29: a new version, lit arrows with a dot */
#define MESHCORE_STATUSBAR_BLUETOOTH 8U /* 0.9.40: the Bluetooth companion, lit when connected */
#define MESHCORE_STATUSBAR_MODES 4U     /* how many can show at once */
/* 0.9.40: not an icon of its own: the Bluetooth icon in amber (connecting,
 * reconnecting, lost) instead of lit. */
#define MESHCORE_STATUSBAR_BLUETOOTH_WAIT 0x100U

/* Where the mode icons go: one square per mode set, right of the clock, in
 * the order DND, Hors ligne, update, Bluetooth. Returns how many were placed (0..4);
 * modes[i] gets the mode of out[i] when modes_out is not NULL. */
unsigned int meshcore_statusbar_mode_areas(const lv_area_t *band, const meshcore_device_status_t *device, bool compact,
                                           unsigned int modes, lv_area_t out[MESHCORE_STATUSBAR_MODES]);
unsigned int meshcore_statusbar_mode_at(const lv_area_t *band, const meshcore_device_status_t *device, bool compact,
                                        unsigned int modes, lv_point_t point);

/* Draws into band, the top bar area. compact omits the battery percentage.
 * modes: MESHCORE_STATUSBAR_DND | _OFFLINE | _UPDATE, or 0. */
void meshcore_statusbar_draw(lv_layer_t *layer, const lv_area_t *band, const meshcore_device_status_t *device,
                             bool compact, unsigned int modes);
#endif
