/* 0.9.51: the Tab5's RX8130CE clock, registers in and out. */
#include "app/meshcore_rtc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static void round_trip(int64_t epoch)
{
    uint8_t regs[MESHCORE_RTC_TIME_SIZE];
    int64_t back = 0;
    CHECK(meshcore_rtc_encode(epoch, regs));
    CHECK(meshcore_rtc_decode(regs, 0, &back));
    CHECK(back == epoch);
    /* Same calendar as the C library (UTC). */
    time_t t = (time_t)epoch;
    struct tm tm;
    CHECK(gmtime_r(&t, &tm) != NULL);
    CHECK(regs[0] == (((tm.tm_sec / 10) << 4) | (tm.tm_sec % 10)));
    CHECK(regs[2] == (((tm.tm_hour / 10) << 4) | (tm.tm_hour % 10)));
    CHECK(regs[3] == (1u << tm.tm_wday));
    CHECK(regs[4] == (((tm.tm_mday / 10) << 4) | (tm.tm_mday % 10)));
    CHECK(regs[5] == (((tm.tm_mon + 1) / 10 << 4) | ((tm.tm_mon + 1) % 10)));
    CHECK(regs[6] == (((tm.tm_year - 100) / 10 << 4) | ((tm.tm_year - 100) % 10)));
}

int main(void)
{
    /* 2026-12-20 21:20:05 UTC, a Sunday. */
    uint8_t regs[MESHCORE_RTC_TIME_SIZE];
    CHECK(meshcore_rtc_encode(1797801605LL, regs));
    const uint8_t want[] = {0x05, 0x20, 0x21, 0x01, 0x20, 0x12, 0x26};
    CHECK(memcmp(regs, want, sizeof(want)) == 0);
    int64_t e = 0;
    CHECK(meshcore_rtc_decode(want, 0x00, &e) && e == 1797801605LL);
    /* Other flags do not matter; VLF does. */
    CHECK(meshcore_rtc_decode(want, 0x3D & ~MESHCORE_RTC_FLAG_VLF, &e));
    CHECK(!meshcore_rtc_decode(want, MESHCORE_RTC_FLAG_VLF, &e));

    /* Every day of a span with leap years, at varied times. */
    for (int64_t t = 946684800LL; t < 4102444800LL; t += 86400LL * 37 + 3671)
        round_trip(t);
    round_trip(951782400LL);  /* 2000-02-29 */
    round_trip(1709164799LL); /* 2024-02-28 23:59:59 */
    round_trip(1709251199LL); /* 2024-02-29 23:59:59 */
    round_trip(4102444799LL); /* 2099-12-31 23:59:59 */
    CHECK(!meshcore_rtc_encode(946684799LL, regs));
    CHECK(!meshcore_rtc_encode(4102444800LL, regs));

    /* Impossible contents (a clock never set, noise): refused. */
    const uint8_t zeros[7] = {0};
    CHECK(!meshcore_rtc_decode(zeros, 0, &e)); /* day 0, month 0 */
    const uint8_t not_bcd[] = {0x5A, 0x20, 0x21, 0x01, 0x20, 0x12, 0x26};
    CHECK(!meshcore_rtc_decode(not_bcd, 0, &e));
    const uint8_t feb30[] = {0x00, 0x00, 0x00, 0x01, 0x30, 0x02, 0x24};
    CHECK(!meshcore_rtc_decode(feb30, 0, &e));
    const uint8_t feb29_25[] = {0x00, 0x00, 0x00, 0x01, 0x29, 0x02, 0x25};
    CHECK(!meshcore_rtc_decode(feb29_25, 0, &e));
    const uint8_t hour24[] = {0x00, 0x00, 0x24, 0x01, 0x01, 0x01, 0x26};
    CHECK(!meshcore_rtc_decode(hour24, 0, &e));
    const uint8_t ff[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    CHECK(!meshcore_rtc_decode(ff, 0, &e));
    CHECK(!meshcore_rtc_decode(NULL, 0, &e));

    /* Where the time came from, in the user RAM. */
    uint8_t ram[MESHCORE_RTC_RAM_SIZE];
    meshcore_rtc_mark(MESHCORE_RTC_SOURCE_REAL, ram);
    CHECK(meshcore_rtc_source(ram) == MESHCORE_RTC_SOURCE_REAL);
    meshcore_rtc_mark(MESHCORE_RTC_SOURCE_HAND, ram);
    CHECK(meshcore_rtc_source(ram) == MESHCORE_RTC_SOURCE_HAND);
    ram[3] ^= 1;
    CHECK(meshcore_rtc_source(ram) == MESHCORE_RTC_SOURCE_UNKNOWN);
    const uint8_t blank[4] = {0, 0, 0, 0};
    CHECK(meshcore_rtc_source(blank) == MESHCORE_RTC_SOURCE_UNKNOWN);
    CHECK(strcmp(meshcore_rtc_source_name(MESHCORE_RTC_SOURCE_HAND), "set by hand") == 0);

    /* Plausible: not before the firmware was built. */
    CHECK(meshcore_rtc_plausible(1797801605LL, 1797000000LL));
    CHECK(!meshcore_rtc_plausible(1716000000LL, 1797000000LL)); /* 2024: the repeaters' mistake */

    /* Written only when off by 2 s, lost, or its source changes. */
    CHECK(!meshcore_rtc_needs_write(true, 1000, MESHCORE_RTC_SOURCE_REAL, 1001, MESHCORE_RTC_SOURCE_REAL));
    CHECK(!meshcore_rtc_needs_write(true, 1001, MESHCORE_RTC_SOURCE_REAL, 1000, MESHCORE_RTC_SOURCE_REAL));
    CHECK(meshcore_rtc_needs_write(true, 1000, MESHCORE_RTC_SOURCE_REAL, 1002, MESHCORE_RTC_SOURCE_REAL));
    CHECK(meshcore_rtc_needs_write(true, 1002, MESHCORE_RTC_SOURCE_REAL, 1000, MESHCORE_RTC_SOURCE_REAL));
    CHECK(meshcore_rtc_needs_write(false, 1000, MESHCORE_RTC_SOURCE_REAL, 1000, MESHCORE_RTC_SOURCE_REAL));
    CHECK(meshcore_rtc_needs_write(true, 1000, MESHCORE_RTC_SOURCE_HAND, 1000, MESHCORE_RTC_SOURCE_REAL));
    puts("rtc: ok");
    return 0;
}
