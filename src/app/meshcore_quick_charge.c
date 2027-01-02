#include "meshcore_quick_charge.h"
#include <string.h>

void meshcore_quick_charge_init(meshcore_quick_charge_t *q, bool brownout_start)
{
    if (q == NULL)
        return;
    memset(q, 0, sizeof(*q));
    q->brownout = brownout_start;
}

bool meshcore_quick_charge_feed(meshcore_quick_charge_t *q, bool pack_present, uint32_t now_ms)
{
    if (q == NULL)
        return false;
    bool was = q->allowed;
    if (!pack_present) {
        q->seen = false;
        q->allowed = false;
    } else {
        if (!q->seen) {
            q->seen = true;
            q->since_ms = now_ms;
        }
        /* Unsigned difference: right across the 49-day wrap of the clock. */
        q->allowed = !q->brownout && (uint32_t)(now_ms - q->since_ms) >= MESHCORE_QUICK_CHARGE_SETTLE_MS;
    }
    return q->allowed != was;
}
