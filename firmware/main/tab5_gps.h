#ifndef TAB5_GPS_H
#define TAB5_GPS_H
/* The GPS module (M5-Bus or Grove port, 0.9.51): a task reads its serial
 * port (found by app/meshcore_gps_hunt, NMEA 0183) and hands the bytes
 * to the receiver (app/meshcore_gps). The screens read it from there. */
#include "esp_err.h"
#include <stdbool.h>

esp_err_t tab5_gps_start(void);

/* 0.9.53 (issue #4): the GPS listens on the Grove port now (wanted), or a
 * GPS answers there (found). The radio link then leaves the port alone. */
bool tab5_gps_grove_wanted(void);
bool tab5_gps_grove_found(void);
#endif
