/* 0.9.51: finding the GPS module on the M5-Bus or the Grove port, at
 * 115 200, 38 400 or 9 600 bauds. */
#include "app/meshcore_gps.h"
#include "app/meshcore_gps_hunt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* With 200 ms steps, a line is left 2.6 s after it was taken. */
#define LINE_MS (MESHCORE_GPS_HUNT_DWELL_MS + 100u)

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static void line_is(const meshcore_gps_hunt_t *h, meshcore_gps_port_t port, uint32_t baud)
{
    CHECK(meshcore_gps_hunt_line(h)->port == port);
    CHECK(meshcore_gps_hunt_line(h)->baud == baud);
}

/* Lets time pass in 200 ms steps (the reader's read timeout); returns how
 * many times the line was switched. */
static int wait(meshcore_gps_hunt_t *h, uint32_t *now, uint32_t sentences, uint32_t ms)
{
    int switches = 0;
    for (uint32_t t = 0; t < ms; t += 200) {
        *now += 200;
        switches += meshcore_gps_hunt_tick(h, sentences, *now);
    }
    return switches;
}

static void stock_module_found_at_once(void)
{
    meshcore_gps_hunt_t h;
    uint32_t now = 1000, n = 0;
    meshcore_gps_hunt_start(&h, n, now);
    line_is(&h, MESHCORE_GPS_PORT_BUS, 115200);
    CHECK(!meshcore_gps_hunt_found(&h));
    now += 900;
    CHECK(!meshcore_gps_hunt_tick(&h, ++n, now));
    CHECK(!meshcore_gps_hunt_found(&h)); /* one sentence may be luck */
    now += 900;
    CHECK(!meshcore_gps_hunt_tick(&h, ++n, now));
    CHECK(meshcore_gps_hunt_found(&h));
    /* Kept for as long as sentences come, even past the dwell time. */
    for (int i = 0; i < 60; ++i) {
        now += 1000;
        CHECK(!meshcore_gps_hunt_tick(&h, ++n, now));
    }
    CHECK(meshcore_gps_hunt_found(&h));
    line_is(&h, MESHCORE_GPS_PORT_BUS, 115200);
}

static void nothing_plugged_cycles_every_line(void)
{
    meshcore_gps_hunt_t h;
    uint32_t now = 0;
    meshcore_gps_hunt_start(&h, 0, now);
    CHECK(meshcore_gps_hunt_line_count() == 6);
    for (size_t i = 1; i <= meshcore_gps_hunt_line_count(); ++i) {
        CHECK(wait(&h, &now, 0, MESHCORE_GPS_HUNT_DWELL_MS) == 1);
        CHECK(h.index == i % meshcore_gps_hunt_line_count());
    }
    line_is(&h, MESHCORE_GPS_PORT_BUS, 115200); /* back to the start */
    /* The whole round, then again: no line is skipped or stuck. */
    CHECK(wait(&h, &now, 0, 6 * LINE_MS) == 6);
}

static void slow_module_on_the_bus(void)
{
    meshcore_gps_hunt_t h;
    uint32_t now = 500, n = 0;
    meshcore_gps_hunt_start(&h, n, now);
    CHECK(wait(&h, &now, n, 2 * LINE_MS) == 2);
    line_is(&h, MESHCORE_GPS_PORT_BUS, 9600);
    n += 2; /* NEO-M8N at 9 600 bauds */
    CHECK(wait(&h, &now, n, 400) == 0);
    CHECK(meshcore_gps_hunt_found(&h));
    line_is(&h, MESHCORE_GPS_PORT_BUS, 9600);
}

static void unit_on_the_grove_port(void)
{
    meshcore_gps_hunt_t h;
    uint32_t now = 0, n = 7; /* the count need not start at 0 */
    meshcore_gps_hunt_start(&h, n, now);
    CHECK(wait(&h, &now, n, 3 * LINE_MS) == 3);
    line_is(&h, MESHCORE_GPS_PORT_GROVE, 115200);
    CHECK(strcmp(meshcore_gps_port_name(meshcore_gps_hunt_line(&h)->port), "the Grove port") == 0);
    n += 3;
    CHECK(wait(&h, &now, n, 200) == 0);
    CHECK(meshcore_gps_hunt_found(&h));
}

static void lost_then_hunted_again(void)
{
    meshcore_gps_hunt_t h;
    uint32_t now = 0, n = 0;
    meshcore_gps_hunt_start(&h, n, now);
    n += 2;
    CHECK(wait(&h, &now, n, 200) == 0);
    CHECK(meshcore_gps_hunt_found(&h));
    /* Unplugged: still kept just short of the limit... */
    CHECK(wait(&h, &now, n, MESHCORE_GPS_HUNT_LOST_MS - 400) == 0);
    CHECK(meshcore_gps_hunt_found(&h));
    /* ...then the same line is listened to again first (no switch)... */
    CHECK(wait(&h, &now, n, 400) == 0);
    CHECK(!meshcore_gps_hunt_found(&h));
    line_is(&h, MESHCORE_GPS_PORT_BUS, 115200);
    /* ...and the hunt moves on if it stays silent. */
    CHECK(wait(&h, &now, n, MESHCORE_GPS_HUNT_DWELL_MS) == 1);
    line_is(&h, MESHCORE_GPS_PORT_BUS, 38400);
}

static void clock_wraps(void)
{
    meshcore_gps_hunt_t h;
    uint32_t now = UINT32_MAX - 1000, n = 0;
    meshcore_gps_hunt_start(&h, n, now);
    CHECK(wait(&h, &now, n, 1000) == 0); /* crosses 0 */
    CHECK(wait(&h, &now, n, MESHCORE_GPS_HUNT_DWELL_MS - 1000) == 1);
    n += 2;
    CHECK(wait(&h, &now, n, 200) == 0);
    CHECK(meshcore_gps_hunt_found(&h));
}

/* With the real receiver: garbage (a wrong speed) proves nothing, real
 * sentences do. */
static void with_the_receiver(void)
{
    static const char garbage[] = "\x9e\xf3$\x81\x7f*\xe0\xfe\x1a$GP\x93\x80\xff\r\n\xfe\xfe";
    static const char good[] =
        "$GPTXT,01,01,02,ANTSTATUS=OK*3B\r\n"
        "$GNRMC,120000.00,V,,,,,,,190126,,,N*6D\r\n";
    meshcore_gps_snapshot_t s;
    meshcore_gps_hunt_t h;
    uint32_t now = 0;
    meshcore_gps_reset();
    meshcore_gps_hunt_start(&h, 0, now);
    for (int i = 0; i < 20; ++i) {
        meshcore_gps_feed((const uint8_t *)garbage, sizeof(garbage) - 1, now);
        meshcore_gps_snapshot(&s);
        now += 200;
        (void)meshcore_gps_hunt_tick(&h, s.sentences, now);
    }
    CHECK(!meshcore_gps_hunt_found(&h));
    CHECK(h.index != 0); /* moved on */
    size_t at = h.index;
    meshcore_gps_feed((const uint8_t *)good, sizeof(good) - 1, now);
    meshcore_gps_snapshot(&s);
    CHECK(s.sentences >= 2);
    now += 200;
    CHECK(!meshcore_gps_hunt_tick(&h, s.sentences, now));
    CHECK(meshcore_gps_hunt_found(&h));
    CHECK(h.index == at);
}

int main(void)
{
    stock_module_found_at_once();
    nothing_plugged_cycles_every_line();
    slow_module_on_the_bus();
    unit_on_the_grove_port();
    lost_then_hunted_again();
    clock_wraps();
    with_the_receiver();
    CHECK(meshcore_gps_hunt_line_at(6) == NULL);
    meshcore_gps_hunt_tick(NULL, 0, 0);
    meshcore_gps_hunt_start(NULL, 0, 0);
    CHECK(!meshcore_gps_hunt_found(NULL));
    puts("gps hunt: ok");
    return 0;
}
