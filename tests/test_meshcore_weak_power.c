/* 1.1.3: the careful start after brown-outs (issues #8 and #9). */
#include "app/meshcore_boot_guard.h"
#include "app/meshcore_weak_power.h"
#include <stdio.h>

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static void test_plan(void)
{
    meshcore_weak_power_t p = meshcore_weak_power_plan(0);
    CHECK(p.light_max == 100 && p.wifi == MESHCORE_WEAK_WIFI_NOW);
    CHECK(meshcore_weak_power_light(&p, 100, false) == 100);
    CHECK(meshcore_weak_power_wifi_may_start(&p, false, 0));
    p = meshcore_weak_power_plan(1);
    CHECK(p.light_max == MESHCORE_WEAK_POWER_LIGHT && p.wifi == MESHCORE_WEAK_WIFI_AFTER_RADIO);
    CHECK(meshcore_weak_power_light(&p, 100, false) == MESHCORE_WEAK_POWER_LIGHT);
    CHECK(meshcore_weak_power_light(&p, 10, false) == 10); /* the sleep screen's 10 % stays */
    CHECK(meshcore_weak_power_light(&p, 0, false) == 0);
    CHECK(meshcore_weak_power_light(&p, 80, true) == 80); /* the user moved it */
    CHECK(meshcore_weak_power_light(&p, 250, true) == 100);
    CHECK(!meshcore_weak_power_wifi_may_start(&p, false, MESHCORE_WEAK_POWER_WIFI_WAIT_MS - 1));
    CHECK(meshcore_weak_power_wifi_may_start(&p, true, 0));
    CHECK(meshcore_weak_power_wifi_may_start(&p, false, MESHCORE_WEAK_POWER_WIFI_WAIT_MS));
    p = meshcore_weak_power_plan(2);
    CHECK(p.light_max == MESHCORE_WEAK_POWER_LIGHT && p.wifi == MESHCORE_WEAK_WIFI_HELD);
    CHECK(!meshcore_weak_power_wifi_may_start(&p, true, 999999));
    p = meshcore_weak_power_plan(UINT32_MAX);
    CHECK(p.wifi == MESHCORE_WEAK_WIFI_HELD);
    CHECK(meshcore_weak_power_light(NULL, 70, false) == 70);
    CHECK(meshcore_weak_power_wifi_may_start(NULL, false, 0));
}

/* ArtGateOne's loop: brown-out after brown-out. Before 1.1.3 the guard put
 * the settings back after two and went back to the previous program after
 * four; now the brown-outs are not the program's fault. */
static void test_guard(void)
{
    uint32_t failed = 0, brownouts = 0; /* kept in the flash */
    for (int start = 0; start < 10; ++start) {
        bool after_brownout = start > 0;
        uint32_t own = meshcore_boot_guard_own_failures(failed, after_brownout);
        brownouts = meshcore_boot_guard_brownouts(brownouts, after_brownout);
        CHECK(meshcore_boot_guard_decide(own, true, false) == MESHCORE_BOOT_GUARD_NOTHING);
        failed = own + 1U; /* this start counts as failed until it is good */
        CHECK(brownouts == (uint32_t)start);
    }
    /* A real failure after a brown-out still counts. */
    CHECK(meshcore_boot_guard_own_failures(3, false) == 3);
    CHECK(meshcore_boot_guard_own_failures(3, true) == 2);
    CHECK(meshcore_boot_guard_own_failures(0, true) == 0);
    CHECK(meshcore_boot_guard_brownouts(5, false) == 0);
    CHECK(meshcore_boot_guard_brownouts(UINT32_MAX, true) == UINT32_MAX);
}

/* 1.1.5: ArtGateOne's 1.1.3 log on a computer's port: a normal start, a
 * brown-out, then USB resets (the port dropped the link first). Each one
 * now counts: the second start after the brown-out keeps Wi-Fi off, and no
 * older program comes back. */
static void test_usb_resets(void)
{
    enum { NORMAL, BROWNOUT, USB } seq[] = {NORMAL, BROWNOUT, USB, USB, USB, USB, USB};
    uint32_t failed = 1, brownouts = 0; /* one unfinished start before, as in his log */
    uint32_t expected[] = {0, 1, 2, 3, 4, 5, 6};
    for (unsigned i = 0; i < sizeof(seq) / sizeof(seq[0]); ++i) {
        bool power = meshcore_boot_guard_power_reset(seq[i] == BROWNOUT, seq[i] == USB, brownouts, failed);
        uint32_t own = meshcore_boot_guard_own_failures(failed, power);
        brownouts = meshcore_boot_guard_brownouts(brownouts, power);
        CHECK(brownouts == expected[i]);
        CHECK(meshcore_boot_guard_decide(own, true, false) != MESHCORE_BOOT_GUARD_PREVIOUS_VERSION);
        if (i >= 2)
            CHECK(meshcore_weak_power_plan(brownouts).wifi == MESHCORE_WEAK_WIFI_HELD);
        failed = own + 1U;
    }
    /* The log tool restarting a Tab5 that runs well: not a power failure. */
    CHECK(!meshcore_boot_guard_power_reset(false, true, 0, 0));
    CHECK(meshcore_boot_guard_power_reset(true, false, 0, 0));
    CHECK(!meshcore_boot_guard_power_reset(false, false, 3, 2)); /* a crash: not power */
    CHECK(meshcore_boot_guard_power_reset(false, true, 0, 1)); /* 1.1.6: before the start was good */
}

/* 1.1.6: ArtGateOne's 1.1.5 log: a Xiao S3 companion on the USB-A port, the
 * computer's port drops the USB link about 9 s into every start (rst 0x17),
 * never a brown-out. Before: 4 "failed" starts, back to 1.1.3, then around
 * forever. Now the first USB reset starts the count, the next start waits
 * for the radio before Wi-Fi, the one after keeps Wi-Fi off, and no older
 * program comes back. */
static void test_usb_resets_alone(void)
{
    uint32_t failed = 1, brownouts = 0; /* the first start of his log had not finished */
    for (unsigned i = 0; i < 10; ++i) {
        bool power = meshcore_boot_guard_power_reset(false, true, brownouts, failed);
        CHECK(power);
        uint32_t own = meshcore_boot_guard_own_failures(failed, power);
        brownouts = meshcore_boot_guard_brownouts(brownouts, power);
        CHECK(brownouts == i + 1U);
        CHECK(meshcore_boot_guard_decide(own, true, false) == MESHCORE_BOOT_GUARD_NOTHING);
        CHECK(meshcore_weak_power_plan(brownouts).wifi ==
              (i == 0 ? MESHCORE_WEAK_WIFI_AFTER_RADIO : MESHCORE_WEAK_WIFI_HELD));
        failed = own + 1U;
    }
    /* Once a start is good, a USB reset (the log tool) is nothing again. */
    CHECK(!meshcore_boot_guard_power_reset(false, true, 0, 0));
}

int main(void)
{
    test_usb_resets();
    test_usb_resets_alone();
    test_plan();
    test_guard();
    if (failures == 0)
        puts("meshcore_weak_power: ok");
    return failures == 0 ? 0 : 1;
}
