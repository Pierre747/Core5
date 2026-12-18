#ifndef MESHCORE_BATTERY_H
#define MESHCORE_BATTERY_H
/* Battery level of the Tab5 from its power monitor: the NP-F550 is a 2S
 * lithium-ion pack (7.4 V nominal, about 6.0 V empty, 8.4 V full) whose
 * voltage the INA226 reads, plus the USB-C presence the second I/O
 * expander reports. Plain C, no allocation, testable on the host.
 *
 * The level follows the open-circuit voltage curve of a Li-ion cell (×2),
 * filtered (readings are noisy and the voltage sags under load). Off charge
 * a drop shows at once and a rise only after 2 %, so the status bar does
 * not flicker between two values and the 15 % alert never lags. The
 * voltage is corrected for the pack's internal resistance (it sags under
 * load and rises on charge).
 *
 * On charge the voltage says little (0.4.1 on Pierre's Tab5: 58 % to 69 %
 * in two minutes at 550 mA, about 1 % in fact): the level then counts the
 * charge that goes in (current × time, 2000 mAh, 95 % efficiency) from the
 * level at plug-in, never goes down, stays at 99 % at most and reaches
 * 100 % when the charger stops. */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_BATTERY_ABSENT_MV 5500U  /* below: no pack (USB only; the pack cuts off near 6 V) */
#define MESHCORE_BATTERY_FULL_MV 8150U    /* at or above with a cable: full */
#define MESHCORE_BATTERY_CHARGE_MA 40     /* current into the pack that means charging */
#define MESHCORE_BATTERY_CAPACITY_MAH 2000U /* NP-F550 */
#define MESHCORE_BATTERY_RESISTANCE_MOHM 120 /* pack and wiring, for the voltage correction */
#define MESHCORE_BATTERY_MAX_STEP_MS 60000U /* a longer gap counts as this (no jump after a pause) */
/* 0.9.45: "full" only after this long at FULL_MV with no current. At start
 * the charger takes a few seconds to begin: 8.15 V and -1 mA read as full
 * showed 100 % for a pack at 87 % (Tab5, 18/12), then held there. */
#define MESHCORE_BATTERY_FULL_HOLD_MS 120000U

typedef struct {
    bool has_reading;
    uint32_t filtered_mv;  /* filtered voltage, millivolts */
    int32_t current_ma;    /* last reading, positive into the pack */
    bool external;         /* USB-C power present */
    bool present;          /* a pack is there */
    bool charging;
    uint8_t shown;         /* level shown, 0..100 */
    bool has_shown;
    uint32_t counted;      /* on charge: level in thousandths of a percent */
    uint32_t last_ms;      /* time of the last reading */
    bool has_time;
    uint32_t full_since_ms; /* 0.9.45: start of a run of "full" readings */
    bool full_timing;
} meshcore_battery_t;

void meshcore_battery_init(meshcore_battery_t *b);
/* One reading: pack voltage (mV), current (mA, positive = charging the
 * pack), USB-C present, at now_ms (monotonic). */
void meshcore_battery_feed(meshcore_battery_t *b, uint32_t pack_mv, int32_t current_ma, bool external,
                           uint32_t now_ms);
/* Battery fields of the device status (has_battery, battery_percent,
 * charging, external_power); the other fields are left as they are. */
void meshcore_battery_apply(const meshcore_battery_t *b, meshcore_device_status_t *device);
/* Level of a 2S pack at rest, 0..100. */
uint8_t meshcore_battery_percent_2s(uint32_t pack_mv);
#endif
