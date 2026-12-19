#ifndef TAB5_GPS_H
#define TAB5_GPS_H
/* The GPS module (M5-Bus or Grove port, 0.9.51): a task reads its serial
 * port (found by app/meshcore_gps_hunt, NMEA 0183) and hands the bytes
 * to the receiver (app/meshcore_gps). The screens read it from there. */
#include "esp_err.h"

esp_err_t tab5_gps_start(void);
#endif
