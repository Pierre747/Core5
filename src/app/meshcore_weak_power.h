#ifndef MESHCORE_WEAK_POWER_H
#define MESHCORE_WEAK_POWER_H

/* 1.1.3 (issues #8 and #9): a careful start after a brown-out. A Tab5
 * without its battery on a computer's USB-A port (0.5 to 0.9 A) restarted
 * again and again, whatever the theme: the backlight, Wi-Fi and the USB
 * radio draw together within the first seconds. For the run that follows
 * brown-outs (counted in a row by meshcore_boot_guard_brownouts):
 *  - 1 or more: backlight at most MESHCORE_WEAK_POWER_LIGHT %, until the
 *    user moves the brightness; Wi-Fi starts once the radio is ready (or
 *    after MESHCORE_WEAK_POWER_WIFI_WAIT_MS), not with the radio;
 *  - 2 or more: Wi-Fi stays off for this run (Options can start it).
 * A normal start changes nothing. Pure C. */

#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_WEAK_POWER_LIGHT 30U
#define MESHCORE_WEAK_POWER_WIFI_WAIT_MS 30000U

typedef enum {
    MESHCORE_WEAK_WIFI_NOW = 0,
    MESHCORE_WEAK_WIFI_AFTER_RADIO,
    MESHCORE_WEAK_WIFI_HELD,
} meshcore_weak_wifi_t;

typedef struct {
    unsigned int light_max; /* 100: no limit */
    meshcore_weak_wifi_t wifi;
} meshcore_weak_power_t;

meshcore_weak_power_t meshcore_weak_power_plan(uint32_t brownouts_in_a_row);
/* The backlight to set for the wanted level; user_moved: the brightness was
 * changed during this run (the limit no longer applies). */
unsigned int meshcore_weak_power_light(const meshcore_weak_power_t *plan, unsigned int wanted, bool user_moved);
/* AFTER_RADIO: true once Wi-Fi may start (radio ready, or waited long
 * enough); NOW: always; HELD: never. */
bool meshcore_weak_power_wifi_may_start(const meshcore_weak_power_t *plan, bool radio_ready, uint32_t waited_ms);

#endif
