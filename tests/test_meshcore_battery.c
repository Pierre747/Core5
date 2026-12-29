/* Battery level of the Tab5 (2S Li-ion pack, INA226 voltage, USB-C). */
#include "app/meshcore_battery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static uint32_t now_ms;
static void feed(meshcore_battery_t *b, uint32_t mv, int32_t ma, bool external)
{
    now_ms += 2000;
    meshcore_battery_feed(b, mv, ma, external, now_ms);
}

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
    feed(&b, 120, 0, true);
    d = status_of(&b);
    CHECK(!d.has_battery && !d.charging && d.external_power);
}

static void test_discharge_hysteresis(void)
{
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    feed(&b, 7600, 0, false);
    meshcore_device_status_t d = status_of(&b);
    CHECK(d.has_battery && d.battery_percent == 50 && !d.charging && !d.external_power);
    /* Noise of ±20 mV around 7.6 V: at most one step down, never flickering. */
    unsigned int changes = 0, last = 50;
    for (int i = 0; i < 40; ++i) {
        feed(&b, i % 2 ? 7620 : 7580, 0, false);
        unsigned int p = status_of(&b).battery_percent;
        CHECK(p == 49 || p == 50);
        changes += p != last;
        last = p;
    }
    CHECK(changes <= 1);
    /* Resting after load: a 1 % rise is ignored, 2 % shows. */
    meshcore_battery_t r;
    meshcore_battery_init(&r);
    feed(&r, 7600, 0, false);
    for (int i = 0; i < 30; ++i)
        feed(&r, 7612, -10, false);
    CHECK(status_of(&r).battery_percent == 50);
    for (int i = 0; i < 30; ++i)
        feed(&r, 7640, -10, false);
    CHECK(status_of(&r).battery_percent == 52);
    /* A real fall shows, filtered. */
    for (int i = 0; i < 30; ++i)
        feed(&b, 7400, 0, false);
    d = status_of(&b);
    CHECK(d.battery_percent >= 31 && d.battery_percent <= 33);
    /* Low battery for the status bar: 15 % or less. */
    for (int i = 0; i < 30; ++i)
        feed(&b, 7150, 0, false);
    d = status_of(&b);
    CHECK(d.battery_percent <= 15);
}

static void test_charge(void)
{
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    /* Pierre's Tab5 (0.4.1): 7.71 V at rest, 58 %, then a cable, 550 mA in,
     * the voltage creeping up to 7.86 V in two minutes. */
    feed(&b, 7710, 0, false);
    CHECK(status_of(&b).battery_percent == 58);
    for (int i = 0; i < 60; ++i) /* 2 minutes, a reading every 2 s */
        feed(&b, 7826 + (uint32_t)i * 40 / 60, 550, true);
    meshcore_device_status_t d = status_of(&b);
    CHECK(d.charging && d.external_power);
    CHECK(d.battery_percent == 58 || d.battery_percent == 59); /* not 69 % */
    /* One hour at 1 A: about +47 % (95 % efficiency), never down. */
    unsigned int last = d.battery_percent;
    for (int i = 0; i < 1800; ++i) {
        feed(&b, i % 2 ? 7950 : 7900, 1000, true);
        unsigned int p = status_of(&b).battery_percent;
        CHECK(p >= last);
        last = p;
    }
    CHECK(last == 99); /* 58 + 47 would pass 100: held at 99 while charging */
    /* Same hour from 30 %: lands near 77 %. */
    meshcore_battery_t h;
    meshcore_battery_init(&h);
    feed(&h, 7330, 0, false);
    unsigned int from = status_of(&h).battery_percent;
    for (int i = 0; i < 1800; ++i)
        feed(&h, 7900, 1000, true);
    unsigned int to = status_of(&h).battery_percent;
    CHECK(to >= from + 46 && to <= from + 48);
    /* Another long hour: capped at 99 % while charging. */
    for (int i = 0; i < 1800; ++i)
        feed(&b, 8300, 600, true);
    d = status_of(&b);
    CHECK(d.charging && d.battery_percent == 99);
    /* The charger stops: full, once it has stayed so for 2 minutes. */
    for (int i = 0; i < 3; ++i)
        feed(&b, 8350, 5, true);
    CHECK(status_of(&b).battery_percent == 99);
    for (unsigned int i = 0; i < MESHCORE_BATTERY_FULL_HOLD_MS / 2000U; ++i)
        feed(&b, 8350, 5, true);
    d = status_of(&b);
    CHECK(!d.charging && d.external_power && d.battery_percent == 100);
    /* A long pause between two readings counts one minute at most. */
    meshcore_battery_t p;
    meshcore_battery_init(&p);
    meshcore_battery_feed(&p, 7600, 0, false, 1000);
    meshcore_battery_feed(&p, 7700, 2000, true, 1000 + 3600000U);
    CHECK(status_of(&p).battery_percent == 51); /* 50 % + 2000 mA × 60 s × 95 % = +1.6 % */
    /* Pack removed with the cable in, then put back. */
    feed(&b, 0, 0, true);
    CHECK(!status_of(&b).has_battery);
    feed(&b, 7072, 600, true); /* 7.0 V at rest once corrected */
    d = status_of(&b);
    CHECK(d.has_battery && d.charging && d.battery_percent == 9);
    meshcore_battery_apply(NULL, &d);
    meshcore_battery_feed(NULL, 7000, 0, false, 0);
}

static void test_load_correction(void)
{
    /* Under a 500 mA load the pack reads 60 mV low: corrected. */
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    feed(&b, 7540, -500, false);
    CHECK(status_of(&b).battery_percent == 50);
}

/* 0.9.45 (Tab5 log, 18/12): at start the cable is seen before the charger
 * begins: 8.15 V and -1 mA for a few seconds. A pack at 87 % stays 87 %,
 * then counts up from there once the current flows. */
static void test_charger_starting(void)
{
    meshcore_battery_t b;
    meshcore_battery_init(&b);
    feed(&b, 8140, 0, false);
    unsigned int before = status_of(&b).battery_percent;
    CHECK(before >= 80 && before < 95);
    for (int i = 0; i < 2; ++i)
        feed(&b, 8150, -1, true);
    CHECK(status_of(&b).battery_percent == before);
    for (int i = 0; i < 30; ++i)
        feed(&b, 8240, 548, true);
    meshcore_device_status_t d = status_of(&b);
    CHECK(d.charging && d.battery_percent >= before && d.battery_percent <= before + 1);
}

int main(void)
{
    test_charger_starting();
    test_curve();
    test_no_pack();
    test_discharge_hysteresis();
    test_charge();
    test_load_correction();
    puts("meshcore_battery: ok");
    return 0;
}
