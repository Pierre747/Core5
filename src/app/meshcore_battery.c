#include "meshcore_battery.h"

#include <string.h>

/* Open-circuit voltage of one Li-ion cell (mV) and its charge (%). */
static const struct {
    uint16_t mv;
    uint8_t percent;
} curve[] = {
    {3000, 0}, {3300, 1}, {3400, 4}, {3500, 9}, {3600, 18}, {3700, 32},
    {3800, 50}, {3900, 65}, {4000, 78}, {4100, 90}, {4200, 100},
};

uint8_t meshcore_battery_percent_2s(uint32_t pack_mv)
{
    uint32_t cell = pack_mv / 2U;
    const size_t n = sizeof(curve) / sizeof(curve[0]);
    if (cell <= curve[0].mv)
        return 0;
    if (cell >= curve[n - 1].mv)
        return 100;
    for (size_t i = 1; i < n; ++i) {
        if (cell <= curve[i].mv) {
            uint32_t span_mv = curve[i].mv - curve[i - 1].mv;
            uint32_t span_pc = curve[i].percent - curve[i - 1].percent;
            return (uint8_t)(curve[i - 1].percent + (cell - curve[i - 1].mv) * span_pc / span_mv);
        }
    }
    return 100;
}

void meshcore_battery_init(meshcore_battery_t *b)
{
    if (b != NULL)
        memset(b, 0, sizeof(*b));
}

void meshcore_battery_feed(meshcore_battery_t *b, uint32_t pack_mv, int32_t current_ma, bool external,
                           uint32_t now_ms)
{
    if (b == NULL)
        return;
    uint32_t step_ms = b->has_time ? now_ms - b->last_ms : 0;
    if (step_ms > MESHCORE_BATTERY_MAX_STEP_MS)
        step_ms = MESHCORE_BATTERY_MAX_STEP_MS;
    b->last_ms = now_ms;
    b->has_time = true;
    b->external = external;
    b->current_ma = current_ma;
    bool present = pack_mv >= MESHCORE_BATTERY_ABSENT_MV;
    if (!present) {
        b->present = false;
        b->has_reading = false;
        b->has_shown = false;
        b->charging = false;
        return;
    }
    /* Voltage at rest: remove the drop (or rise) across the resistance. */
    int64_t rest = (int64_t)pack_mv - (int64_t)current_ma * MESHCORE_BATTERY_RESISTANCE_MOHM / 1000;
    uint32_t rest_mv = rest < 0 ? 0U : (uint32_t)rest;
    /* A pack just inserted, or the first reading: no history to filter. */
    if (!b->has_reading || !b->present)
        b->filtered_mv = rest_mv;
    else /* exponential filter, 1/4 of each new reading */
        b->filtered_mv = (b->filtered_mv * 3U + rest_mv + 2U) / 4U;
    b->has_reading = true;
    b->present = true;
    bool was_charging = b->charging;
    bool full_now = external && pack_mv >= MESHCORE_BATTERY_FULL_MV && current_ma < MESHCORE_BATTERY_CHARGE_MA;
    if (!full_now) {
        b->full_timing = false;
    } else if (!b->full_timing) {
        b->full_timing = true;
        b->full_since_ms = now_ms;
    }
    bool full = full_now && now_ms - b->full_since_ms >= MESHCORE_BATTERY_FULL_HOLD_MS;
    b->charging = external && !full;
    uint8_t level = full ? 100 : meshcore_battery_percent_2s(b->filtered_mv);
    if (!b->has_shown) {
        b->shown = level;
        b->has_shown = true;
    }
    if (b->charging) {
        if (!was_charging) /* plugged in: count from what was shown */
            b->counted = (uint32_t)b->shown * 1000U;
        if (current_ma > 0) {
            /* thousandths of a percent = mA × ms × 100000 / (3 600 000 × mAh), × 95 % */
            uint64_t add = (uint64_t)current_ma * step_ms * 95U / (36U * MESHCORE_BATTERY_CAPACITY_MAH * 100U);
            b->counted += (uint32_t)(add > 100000U ? 100000U : add);
        }
        if (b->counted > 99000U)
            b->counted = 99000U;
        if (b->counted / 1000U > b->shown) /* on charge, never down */
            b->shown = (uint8_t)(b->counted / 1000U);
    } else if (level < b->shown || level >= b->shown + 2U || level == 100) {
        /* Off charge a drop shows at once (the 15 % alert never lags);
         * a rise needs 2 % (the pack recovers a little at rest). */
        b->shown = level;
    }
}

void meshcore_battery_apply(const meshcore_battery_t *b, meshcore_device_status_t *device)
{
    if (b == NULL || device == NULL)
        return;
    device->external_power = b->external;
    device->has_battery = b->present && b->has_shown;
    device->battery_percent = device->has_battery ? b->shown : 0;
    device->charging = device->has_battery && b->charging;
}
