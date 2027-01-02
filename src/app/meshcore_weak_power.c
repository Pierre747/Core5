#include "meshcore_weak_power.h"
#include <stddef.h>

meshcore_weak_power_t meshcore_weak_power_plan(uint32_t brownouts_in_a_row)
{
    meshcore_weak_power_t p = {100U, MESHCORE_WEAK_WIFI_NOW};
    if (brownouts_in_a_row >= 1U) {
        p.light_max = MESHCORE_WEAK_POWER_LIGHT;
        p.wifi = MESHCORE_WEAK_WIFI_AFTER_RADIO;
    }
    if (brownouts_in_a_row >= 2U)
        p.wifi = MESHCORE_WEAK_WIFI_HELD;
    return p;
}

unsigned int meshcore_weak_power_light(const meshcore_weak_power_t *plan, unsigned int wanted, bool user_moved)
{
    if (wanted > 100U)
        wanted = 100U;
    if (plan == NULL || user_moved || wanted <= plan->light_max)
        return wanted;
    return plan->light_max;
}

bool meshcore_weak_power_wifi_may_start(const meshcore_weak_power_t *plan, bool radio_ready, uint32_t waited_ms)
{
    if (plan == NULL || plan->wifi == MESHCORE_WEAK_WIFI_NOW)
        return true;
    if (plan->wifi == MESHCORE_WEAK_WIFI_HELD)
        return false;
    return radio_ready || waited_ms >= MESHCORE_WEAK_POWER_WIFI_WAIT_MS;
}
