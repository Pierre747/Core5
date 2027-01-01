#ifndef TAB5_BOOT_GUARD_H
#define TAB5_BOOT_GUARD_H
/* 0.9.31: starts that never finish (src/app/meshcore_boot_guard.h): the
 * count kept in the flash (NVS), the settings of the last good start put
 * back, the previous program, and a start-up watchdog. */
#include <stdbool.h>
#include <stdint.h>

/* Right after the storage is mounted, before the settings are read. root:
 * SD_MOUNT, FLASH_MOUNT or NULL. May restart the Tab5 on the previous
 * program (it does not return then). */
void tab5_boot_guard_begin(const char *root);
/* "Still alive": the main loop and the start-up steps call it. */
void tab5_boot_guard_beat(void);
/* The start went well: count back to 0, these settings become the good ones. */
void tab5_boot_guard_good(void);
/* This start put back the settings of the last good start. */
bool tab5_boot_guard_restored(void);
/* 1.1.3: brown-outs in a row, this start included (0 after any other start;
 * kept in the flash, back to 0 once a start is good). 1.1.5: a USB reset
 * during brown-outs counts as one. Known after tab5_boot_guard_begin. */
uint32_t tab5_boot_guard_brownouts(void);
#endif
