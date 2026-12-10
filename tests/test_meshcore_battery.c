/* Battery level of the Tab5 (2S Li-ion pack, INA226 voltage, USB-C). */
#include "app/meshcore_battery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static meshcore_device_status_t status_of(const meshcore_battery_t *b)
{
    meshcore_device_status_t d;
    memset(&d, 0, sizeof(d));
    d.has_clock = true;
    d.hour = 12;
    meshcore_battery_apply(b, &d);
    CHECK(d.has_clock && d.hour == 12); /* other fields untouched */
    return d;
}

static void test_curve(void)
{
    CHECK(meshcore_battery_percent_2s(0) == 0);
    CHECK(meshcore_battery_percent_2s(6000) == 0);
    CHECK(meshcore_battery_percent_2s(7600) == 50);
    CHECK(meshcore_battery_percent_2s(7700) == 57);
    CHECK(meshcore_battery_percent_2s(8400) == 100);
    CHECK(meshcore_battery_percent_2s(9000) == 100);
    unsigned int last = 0;
    for (uint32_t mv = 5800; mv <= 8600; mv += 10) { /* never goes down */
        unsigned int p = meshcore_battery_percent_2s(mv);
        CHECK(p >= last && p <= 100);
        last = p;
    }
}

static void test_no_pack(void)
{
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    meshcore_device_status_t d = status_of(&b);
    CHECK(!d.has_battery && !d.charging && !d.external_power);
    /* USB only: the bolt, no level. */
    meshcore_battery_feed(&b, 120, 0, true);
    d = status_of(&b);
    CHECK(!d.has_battery && !d.charging && d.external_power);
}

static void test_discharge_hysteresis(void)
{
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    meshcore_battery_feed(&b, 7600, -300, false);
    meshcore_device_status_t d = status_of(&b);
    CHECK(d.has_battery && d.battery_percent == 50 && !d.charging && !d.external_power);
    /* Noise of ±20 mV around 7.6 V: at most one step down, never flickering. */
    unsigned int changes = 0, last = 50;
    for (int i = 0; i < 40; ++i) {
        meshcore_battery_feed(&b, i % 2 ? 7620 : 7580, -300, false);
        unsigned int p = status_of(&b).battery_percent;
        CHECK(p == 49 || p == 50);
        changes += p != last;
        last = p;
    }
    CHECK(changes <= 1);
    /* Resting after load: a 1 % rise is ignored, 2 % shows. */
    meshcore_battery_t r;
    meshcore_battery_init(&r);
    meshcore_battery_feed(&r, 7600, -300, false);
    for (int i = 0; i < 30; ++i)
        meshcore_battery_feed(&r, 7612, -10, false);
    CHECK(status_of(&r).battery_percent == 50);
    for (int i = 0; i < 30; ++i)
        meshcore_battery_feed(&r, 7640, -10, false);
    CHECK(status_of(&r).battery_percent == 52);
    /* A real fall shows, filtered. */
    for (int i = 0; i < 30; ++i)
        meshcore_battery_feed(&b, 7400, -300, false);
    d = status_of(&b);
    CHECK(d.battery_percent >= 31 && d.battery_percent <= 33);
    /* Low battery for the status bar: 15 % or less. */
    for (int i = 0; i < 30; ++i)
        meshcore_battery_feed(&b, 7150, -300, false);
    d = status_of(&b);
    CHECK(d.battery_percent <= 15);
}

static void test_charge(void)
{
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    meshcore_battery_feed(&b, 7600, -200, false);
    CHECK(status_of(&b).battery_percent == 50);
    /* Cable in: the voltage jumps under charge, the level never goes down. */
    meshcore_battery_feed(&b, 7900, 900, true);
    meshcore_device_status_t d = status_of(&b);
    CHECK(d.charging && d.external_power && d.battery_percent >= 50);
    unsigned int before = d.battery_percent;
    meshcore_battery_feed(&b, 7700, 900, true); /* a dip while charging */
    CHECK(status_of(&b).battery_percent >= before);
    /* Near the top on charge: 99 % at most. */
    for (int i = 0; i < 40; ++i)
        meshcore_battery_feed(&b, 8420, 400, true);
    d = status_of(&b);
    CHECK(d.charging && d.battery_percent == 99);
    /* The charger stops: full. */
    for (int i = 0; i < 5; ++i)
        meshcore_battery_feed(&b, 8350, 5, true);
    d = status_of(&b);
    CHECK(!d.charging && d.external_power && d.battery_percent == 100);
    /* Pack removed with the cable in, then put back. */
    meshcore_battery_feed(&b, 0, 0, true);
    CHECK(!status_of(&b).has_battery);
    meshcore_battery_feed(&b, 7000, 600, true);
    d = status_of(&b);
    CHECK(d.has_battery && d.charging && d.battery_percent == 9);
    meshcore_battery_apply(NULL, &d);
    meshcore_battery_feed(NULL, 7000, 0, false);
}

int main(void)
{
    test_curve();
    test_no_pack();
    test_discharge_hysteresis();
    test_charge();
    puts("meshcore_battery: ok");
    return 0;
}
