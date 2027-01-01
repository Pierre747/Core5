/* 1.1.1: quick charge only with a pack seen for a minute (issue #9). */
#include "app/meshcore_quick_charge.h"
#include <stdio.h>

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

/* ArtGateOne's Tab5 without a battery: present for a few seconds, then
 * not, readings every 2 s. Never allowed. */
static void test_flapping(void)
{
    meshcore_quick_charge_t q;
    meshcore_quick_charge_init(&q, false);
    uint32_t t = 0;
    for (int round = 0; round < 200; ++round) {
        int present_for = 2 + round % 7; /* 4 to 16 s */
        for (int i = 0; i < present_for; ++i, t += 2000) {
            meshcore_quick_charge_feed(&q, true, t);
            CHECK(!q.allowed);
        }
        meshcore_quick_charge_feed(&q, false, t);
        CHECK(!q.allowed);
        t += 2000;
    }
}

static void test_real_pack(void)
{
    meshcore_quick_charge_t q;
    meshcore_quick_charge_init(&q, false);
    CHECK(!q.allowed);
    CHECK(!meshcore_quick_charge_feed(&q, true, 1000));
    CHECK(!meshcore_quick_charge_feed(&q, true, 1000 + MESHCORE_QUICK_CHARGE_SETTLE_MS - 1));
    CHECK(meshcore_quick_charge_feed(&q, true, 1000 + MESHCORE_QUICK_CHARGE_SETTLE_MS));
    CHECK(q.allowed);
    CHECK(!meshcore_quick_charge_feed(&q, true, 500000)); /* no change: nothing to set */
    CHECK(meshcore_quick_charge_feed(&q, false, 502000)); /* pulled out: off at once */
    CHECK(!q.allowed);
    CHECK(!meshcore_quick_charge_feed(&q, true, 504000)); /* back: a minute again */
    CHECK(meshcore_quick_charge_feed(&q, true, 504000 + MESHCORE_QUICK_CHARGE_SETTLE_MS));
}

static void test_brownout_and_wrap(void)
{
    meshcore_quick_charge_t q;
    meshcore_quick_charge_init(&q, true);
    for (uint32_t t = 0; t < 600000; t += 2000)
        CHECK(!meshcore_quick_charge_feed(&q, true, t) && !q.allowed);
    meshcore_quick_charge_init(&q, false);
    meshcore_quick_charge_feed(&q, true, UINT32_MAX - 10000U);
    CHECK(!q.allowed);
    meshcore_quick_charge_feed(&q, true, MESHCORE_QUICK_CHARGE_SETTLE_MS); /* the clock wrapped */
    CHECK(q.allowed);
    CHECK(!meshcore_quick_charge_feed(NULL, true, 0));
    meshcore_quick_charge_init(NULL, false);
}

int main(void)
{
    test_flapping();
    test_real_pack();
    test_brownout_and_wrap();
    if (failures == 0)
        puts("meshcore_quick_charge: ok");
    return failures == 0 ? 0 : 1;
}
