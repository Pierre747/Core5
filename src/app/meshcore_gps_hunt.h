#ifndef MESHCORE_GPS_HUNT_H
#define MESHCORE_GPS_HUNT_H
/* Finding the GPS module (0.9.51): which socket and which speed it talks on.
 * CORE5 only listens to NMEA 0183, so any receiver works as long as the
 * Tab5 hears it at the right speed on the right pins. The hunt tries each
 * line in turn (the M5-Bus, then the Grove port, at 115 200, 38 400 and
 * 9 600 bauds) and keeps the first one where checked sentences arrive. If
 * they stop for a while, it starts again from that line.
 *
 * Portable: the reader (firmware/main/tab5_gps.c) owns the serial port and
 * switches it when meshcore_gps_hunt_tick() says so. Times are any clock in
 * ms (wrapping is fine). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MESHCORE_GPS_PORT_BUS = 0, /* M5-Bus at the back (a Module GPS, GNSS...) */
    MESHCORE_GPS_PORT_GROVE,   /* HY2.0-4P port (a Unit GPS) */
} meshcore_gps_port_t;

typedef struct {
    meshcore_gps_port_t port;
    uint32_t baud;
} meshcore_gps_line_t;

/* How long one line is listened to before the next is tried; how long a
 * found line may stay silent before the hunt starts again. */
#define MESHCORE_GPS_HUNT_DWELL_MS 2500u
#define MESHCORE_GPS_HUNT_LOST_MS  10000u
/* Checked sentences needed on a line to keep it (one could be luck). */
#define MESHCORE_GPS_HUNT_PROOF 2u

typedef struct {
    size_t index;          /* current line */
    bool found;            /* sentences keep arriving on it */
    uint32_t since_ms;     /* when this line was taken (or last heard) */
    uint32_t count_at;     /* sentence count when it was taken */
    uint32_t last_count;   /* latest sentence count seen */
    uint32_t heard_ms;     /* when the count last went up */
} meshcore_gps_hunt_t;

size_t meshcore_gps_hunt_line_count(void);
const meshcore_gps_line_t *meshcore_gps_hunt_line_at(size_t index);

/* Begins on the first line (the M5-Bus at 115 200 bauds, the stock module). */
void meshcore_gps_hunt_start(meshcore_gps_hunt_t *h, uint32_t sentences, uint32_t now_ms);
/* Called often with the count of checked sentences so far. True when the
 * reader must now listen on meshcore_gps_hunt_line(h). */
bool meshcore_gps_hunt_tick(meshcore_gps_hunt_t *h, uint32_t sentences, uint32_t now_ms);
const meshcore_gps_line_t *meshcore_gps_hunt_line(const meshcore_gps_hunt_t *h);
bool meshcore_gps_hunt_found(const meshcore_gps_hunt_t *h);
/* "the M5-Bus" / "the Grove port" (English, for the serial log). */
const char *meshcore_gps_port_name(meshcore_gps_port_t port);
#endif
