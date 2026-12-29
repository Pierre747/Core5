#ifndef MESHCORE_RTC_H
#define MESHCORE_RTC_H
/* The Tab5's own clock, an Epson RX8130CE on the internal I2C bus (0.9.51).
 * It keeps counting while the Tab5 is off, as long as the battery is in.
 *
 * Portable part: the registers, read and written by firmware/main/tab5_rtc.c.
 *   10h..16h  seconds, minutes, hours (24 h), weekday (one bit), day,
 *             month, year (00..99 = 2000..2099), in BCD, UTC for CORE5;
 *   1Dh       flags: VLF (bit 1) set when the supply fell so low that the
 *             time may hold anything; cleared when the time is written;
 *   20h..23h  four bytes of user RAM: CORE5 keeps there where the time came
 *             from ("C5" + source), so a time set by hand is never handed to
 *             the radio as a real one. */
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_RTC_TIME_REG  0x10u
#define MESHCORE_RTC_TIME_SIZE 7u
#define MESHCORE_RTC_FLAG_REG  0x1Du
#define MESHCORE_RTC_FLAG_VLF  0x02u
#define MESHCORE_RTC_CTRL0_REG 0x1Eu
#define MESHCORE_RTC_CTRL0_STOP 0x40u
#define MESHCORE_RTC_RAM_REG   0x20u
#define MESHCORE_RTC_RAM_SIZE  4u

typedef enum {
    MESHCORE_RTC_SOURCE_UNKNOWN = 0, /* written by something else */
    MESHCORE_RTC_SOURCE_REAL,        /* GPS or network (NTP) */
    MESHCORE_RTC_SOURCE_HAND,        /* set by hand in Date and time */
} meshcore_rtc_source_t;

/* Seven time registers from a UTC epoch (2000..2099; false outside). */
bool meshcore_rtc_encode(int64_t epoch, uint8_t regs[MESHCORE_RTC_TIME_SIZE]);
/* UTC epoch from the time registers and the flag register; false when the
 * clock lost its time (VLF) or a register holds an impossible value. */
bool meshcore_rtc_decode(const uint8_t regs[MESHCORE_RTC_TIME_SIZE], uint8_t flags, int64_t *epoch);
/* The user RAM bytes for a source, and back. */
void meshcore_rtc_mark(meshcore_rtc_source_t source, uint8_t ram[MESHCORE_RTC_RAM_SIZE]);
meshcore_rtc_source_t meshcore_rtc_source(const uint8_t ram[MESHCORE_RTC_RAM_SIZE]);
/* A read time worth using: after min_epoch (the build of the firmware). */
bool meshcore_rtc_plausible(int64_t epoch, int64_t min_epoch);
/* Whether the clock should be written: it is off by 2 s or more, or its
 * source changes. */
bool meshcore_rtc_needs_write(bool rtc_valid, int64_t rtc_epoch, meshcore_rtc_source_t rtc_source, int64_t epoch,
                              meshcore_rtc_source_t source);
const char *meshcore_rtc_source_name(meshcore_rtc_source_t source);
#endif
