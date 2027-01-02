#ifndef MESHCORE_BOOT_GUARD_H
#define MESHCORE_BOOT_GUARD_H
/* 0.9.31: a start that never finishes must not need the user to pull the
 * microSD out (14/12: the large text made 0.9.29 stop at the start-up
 * screen, again at every start).
 *
 * A start is "good" once CORE5 has run MESHCORE_BOOT_GUARD_GOOD_MS after
 * its screens are ready, or when the user restarts it from the Options. The
 * firmware counts the starts in a row that were not good (kept in the
 * flash, so switching off and on counts too) and, before the settings are
 * read:
 *  - after 2: puts back the settings of the last good start (the others are
 *    kept aside, core5/config/prefs.bad.txt);
 *  - after 4: goes back to the program in the other slot (the version
 *    before the last update), once.
 * A start that hangs (no frame drawn for MESHCORE_BOOT_GUARD_STUCK_MS)
 * restarts by itself, so it counts. Pure C: the decision only. */
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_BOOT_GUARD_GOOD_MS 30000U
#define MESHCORE_BOOT_GUARD_STUCK_MS 20000U
#define MESHCORE_BOOT_GUARD_SETTINGS_AFTER 2U
#define MESHCORE_BOOT_GUARD_VERSION_AFTER 4U

typedef enum {
    MESHCORE_BOOT_GUARD_NOTHING,
    MESHCORE_BOOT_GUARD_RESTORE_SETTINGS,
    MESHCORE_BOOT_GUARD_PREVIOUS_VERSION,
} meshcore_boot_guard_action_t;

/* failed: starts in a row that were not good, before this one;
 * previous: the other slot holds a program that can start;
 * rolled_back: this guard already went back to it since the last good start. */
meshcore_boot_guard_action_t meshcore_boot_guard_decide(uint32_t failed, bool previous, bool rolled_back);
/* 1.1.3 (issue #9): a run ended by a brown-out did not fail by itself: the
 * supply dropped. When this start follows a brown-out, that last run is
 * taken off the count, so a Tab5 on a weak supply neither loses its
 * settings (ArtGateOne's theme, put back after two brown-outs) nor goes
 * back to the previous program. */
uint32_t meshcore_boot_guard_own_failures(uint32_t failed, bool after_brownout);
/* 1.1.5 (issue #9): the start follows a power failure: a brown-out, or a
 * USB reset while brown-outs are already counted (brownouts_before > 0, not
 * yet cleared by a good start). On a computer's weak port the USB link drops
 * before the brown-out detector trips, and the chip restarts through USB:
 * that is the same power failure. A USB reset after a good start (the log
 * tool restarting the Tab5) is not.
 * 1.1.6 (ArtGateOne's 1.1.5 log): the port can drop the link every time,
 * with no brown-out at all, so no streak ever began and the guard went back
 * to the previous program. A USB reset that ends a start before it was good
 * (failed_before > 0: the last start had not reached its 30 s) counts too. */
bool meshcore_boot_guard_power_reset(bool brownout, bool usb_reset, uint32_t brownouts_before, uint32_t failed_before);
/* Brown-outs in a row, this start included: one more after a brown-out,
 * back to 0 after any other start (the good start clears it too). */
uint32_t meshcore_boot_guard_brownouts(uint32_t before, bool after_brownout);
#endif
