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
 * not flicker between two values and the 15 % alert never lags. While a cable charges the pack its voltage reads high: the level
 * then never goes down, and only reaches 100 % once the charger stops. */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_BATTERY_ABSENT_MV 5500U  /* below: no pack (USB only; the pack cuts off near 6 V) */
#define MESHCORE_BATTERY_FULL_MV 8150U    /* at or above with a cable: full */
#define MESHCORE_BATTERY_CHARGE_MA 40     /* current into the pack that means charging */

typedef struct {
    bool has_reading;
    uint32_t filtered_mv;  /* filtered voltage, millivolts */
    int32_t current_ma;    /* last reading, positive into the pack */
    bool external;         /* USB-C power present */
    bool present;          /* a pack is there */
    bool charging;
    uint8_t shown;         /* level shown, 0..100 */
    bool has_shown;
} meshcore_battery_t;

void meshcore_battery_init(meshcore_battery_t *b);
/* One reading: pack voltage (mV), current (mA, positive = charging the
 * pack), USB-C present. */
void meshcore_battery_feed(meshcore_battery_t *b, uint32_t pack_mv, int32_t current_ma, bool external);
/* Battery fields of the device status (has_battery, battery_percent,
 * charging, external_power); the other fields are left as they are. */
void meshcore_battery_apply(const meshcore_battery_t *b, meshcore_device_status_t *device);
/* Level of a 2S pack at rest, 0..100. */
uint8_t meshcore_battery_percent_2s(uint32_t pack_mv);
#endif
