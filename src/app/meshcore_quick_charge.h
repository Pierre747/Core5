#ifndef MESHCORE_QUICK_CHARGE_H
#define MESHCORE_QUICK_CHARGE_H

/* 1.1.1 (issue #9): when the Tab5 may ask its USB-C supply for quick
 * charge. Without a battery, a Tab5 powered over USB-C sees its charger
 * look for a pack that is not there: "pack present" 8.37 V at 0 mA for a
 * few seconds, then "no pack", again and again (at most 14 s in a row in
 * ArtGateOne's logs), while the quick-charge handshake with a USB-A
 * adapter made the input drop out (brown-outs). Quick charge is now off
 * until a pack has been seen without a break for
 * MESHCORE_QUICK_CHARGE_SETTLE_MS, off again as soon as it is gone, and off
 * for the whole run after a brown-out start. Charging itself stays on: a
 * pack still charges, at the plain 5 V rate. Pure C, no LVGL. */

#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_QUICK_CHARGE_SETTLE_MS 60000U

typedef struct {
    bool allowed;
    bool brownout; /* this run began after a brown-out: never */
    bool seen;     /* a pack is present since since_ms */
    uint32_t since_ms;
} meshcore_quick_charge_t;

void meshcore_quick_charge_init(meshcore_quick_charge_t *q, bool brownout_start);
/* One battery reading; true when the decision changed (q->allowed then
 * says what to set). */
bool meshcore_quick_charge_feed(meshcore_quick_charge_t *q, bool pack_present, uint32_t now_ms);

#endif
