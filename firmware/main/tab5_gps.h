#ifndef TAB5_GPS_H
#define TAB5_GPS_H
/* The GPS module on the M5-Bus (M5Stack GPS v2.1): a task reads its serial
 * port (Tab5 RX G7, TX G6, 115 200 bauds 8N1, NMEA 0183) and hands the bytes
 * to the receiver (app/meshcore_gps). The screens read it from there. */
#include "esp_err.h"

esp_err_t tab5_gps_start(void);
#endif
