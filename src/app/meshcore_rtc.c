#include "meshcore_rtc.h"
#include <stddef.h>

/* Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm). */
static int64_t days_from_civil(int64_t y, unsigned m, unsigned d)
{
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

static void civil_from_days(int64_t z, int *y, unsigned *m, unsigned *d)
{
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = (int)((int64_t)yoe + era * 400 + (*m <= 2));
}

static uint8_t bcd(unsigned v) { return (uint8_t)(((v / 10u) << 4) | (v % 10u)); }

/* -1 for a byte that is not two BCD digits. */
static int unbcd(uint8_t b)
{
    if ((b & 0x0Fu) > 9u || (b >> 4) > 9u)
        return -1;
    return (b >> 4) * 10 + (b & 0x0F);
}

static const int64_t EPOCH_2000 = 946684800LL;
static const int64_t EPOCH_2100 = 4102444800LL;

bool meshcore_rtc_encode(int64_t epoch, uint8_t regs[MESHCORE_RTC_TIME_SIZE])
{
    if (regs == NULL || epoch < EPOCH_2000 || epoch >= EPOCH_2100)
        return false;
    int64_t days = epoch / 86400, secs = epoch % 86400;
    int y;
    unsigned m, d;
    civil_from_days(days, &y, &m, &d);
    regs[0] = bcd((unsigned)(secs % 60));
    regs[1] = bcd((unsigned)(secs / 60 % 60));
    regs[2] = bcd((unsigned)(secs / 3600));
    regs[3] = (uint8_t)(1u << ((days + 4) % 7)); /* 1970-01-01 was a Thursday; bit 0 = Sunday */
    regs[4] = bcd(d);
    regs[5] = bcd(m);
    regs[6] = bcd((unsigned)(y - 2000));
    return true;
}

bool meshcore_rtc_decode(const uint8_t regs[MESHCORE_RTC_TIME_SIZE], uint8_t flags, int64_t *epoch)
{
    if (regs == NULL || epoch == NULL || (flags & MESHCORE_RTC_FLAG_VLF) != 0)
        return false;
    int s = unbcd(regs[0] & 0x7Fu), mi = unbcd(regs[1] & 0x7Fu), h = unbcd(regs[2] & 0x3Fu);
    int d = unbcd(regs[4] & 0x3Fu), mo = unbcd(regs[5] & 0x1Fu), y = unbcd(regs[6]);
    if (s < 0 || s > 59 || mi < 0 || mi > 59 || h < 0 || h > 23 || mo < 1 || mo > 12 || y < 0 || d < 1)
        return false;
    static const uint8_t month_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int last = month_days[mo - 1] + (mo == 2 && y % 4 == 0); /* 2000..2099: every fourth year */
    if (d > last)
        return false;
    *epoch = days_from_civil(2000 + y, (unsigned)mo, (unsigned)d) * 86400 + h * 3600 + mi * 60 + s;
    return true;
}

void meshcore_rtc_mark(meshcore_rtc_source_t source, uint8_t ram[MESHCORE_RTC_RAM_SIZE])
{
    if (ram == NULL)
        return;
    ram[0] = 'C';
    ram[1] = '5';
    ram[2] = (uint8_t)source;
    ram[3] = (uint8_t)(ram[0] ^ ram[1] ^ ram[2] ^ 0xA5u);
}

meshcore_rtc_source_t meshcore_rtc_source(const uint8_t ram[MESHCORE_RTC_RAM_SIZE])
{
    if (ram == NULL || ram[0] != 'C' || ram[1] != '5' || ram[3] != (uint8_t)(ram[0] ^ ram[1] ^ ram[2] ^ 0xA5u))
        return MESHCORE_RTC_SOURCE_UNKNOWN;
    if (ram[2] == MESHCORE_RTC_SOURCE_REAL || ram[2] == MESHCORE_RTC_SOURCE_HAND)
        return (meshcore_rtc_source_t)ram[2];
    return MESHCORE_RTC_SOURCE_UNKNOWN;
}

bool meshcore_rtc_plausible(int64_t epoch, int64_t min_epoch)
{
    return epoch >= min_epoch && epoch < EPOCH_2100;
}

bool meshcore_rtc_needs_write(bool rtc_valid, int64_t rtc_epoch, meshcore_rtc_source_t rtc_source, int64_t epoch,
                              meshcore_rtc_source_t source)
{
    if (!rtc_valid || rtc_source != source)
        return true;
    int64_t off = epoch - rtc_epoch;
    return off >= 2 || off <= -2;
}

const char *meshcore_rtc_source_name(meshcore_rtc_source_t source)
{
    switch (source) {
    case MESHCORE_RTC_SOURCE_REAL:
        return "GPS or network";
    case MESHCORE_RTC_SOURCE_HAND:
        return "set by hand";
    default:
        return "unknown origin";
    }
}
