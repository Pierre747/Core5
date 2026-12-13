#include "meshcore_nmea.h"
#include <string.h>

#define FIELDS_MAX 24

void meshcore_nmea_init(meshcore_nmea_t *nmea)
{
    if (nmea != NULL)
        memset(nmea, 0, sizeof(*nmea));
}

static int hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

/* A decimal number "123.456" (an optional leading minus); empty: false. */
static bool number(const char *s, double *out)
{
    bool negative = false, digits = false, dot = false;
    double value = 0.0, scale = 1.0;
    if (*s == '-') {
        negative = true;
        ++s;
    }
    for (; *s != '\0'; ++s) {
        if (*s >= '0' && *s <= '9') {
            digits = true;
            if (dot) {
                scale /= 10.0;
                value += (*s - '0') * scale;
            } else {
                value = value * 10.0 + (*s - '0');
            }
        } else if (*s == '.' && !dot) {
            dot = true;
        } else {
            return false;
        }
    }
    if (!digits)
        return false;
    *out = negative ? -value : value;
    return true;
}

/* "ddmm.mmmm" (latitude, 2 digits of degrees) or "dddmm.mmmm" (longitude). */
static bool angle(const char *s, const char *hemisphere, int degree_digits, double limit, double *out)
{
    double raw;
    const char *dot = strchr(s, '.');
    size_t whole = dot != NULL ? (size_t)(dot - s) : strlen(s);
    if (whole != (size_t)degree_digits + 2 || !number(s, &raw) || raw < 0.0)
        return false;
    double degrees = (double)(int)(raw / 100.0), minutes = raw - degrees * 100.0;
    if (minutes >= 60.0)
        return false;
    double v = degrees + minutes / 60.0;
    if (v > limit)
        return false;
    char h = hemisphere[0];
    if (hemisphere[1] != '\0')
        return false;
    if ((degree_digits == 2 && h == 'S') || (degree_digits == 3 && h == 'W'))
        v = -v;
    else if (!((degree_digits == 2 && h == 'N') || (degree_digits == 3 && h == 'E')))
        return false;
    *out = v;
    return true;
}

static bool position(const char *lat, const char *ns, const char *lon, const char *ew, meshcore_geo_point_t *out)
{
    double la, lo;
    if (!angle(lat, ns, 2, 90.0, &la) || !angle(lon, ew, 3, 180.0, &lo))
        return false;
    out->latitude = la;
    out->longitude = lo;
    return meshcore_geo_valid(*out);
}

/* "hhmmss" or "hhmmss.ss". */
static bool clock_time(const char *s, uint8_t *h, uint8_t *m, uint8_t *sec)
{
    for (int i = 0; i < 6; ++i)
        if (s[i] < '0' || s[i] > '9')
            return false;
    if (s[6] != '\0' && s[6] != '.')
        return false;
    int hh = (s[0] - '0') * 10 + (s[1] - '0'), mm = (s[2] - '0') * 10 + (s[3] - '0'),
        ss = (s[4] - '0') * 10 + (s[5] - '0');
    if (hh > 23 || mm > 59 || ss > 60) /* 60: a leap second */
        return false;
    *h = (uint8_t)hh;
    *m = (uint8_t)mm;
    *sec = (uint8_t)(ss > 59 ? 59 : ss);
    return true;
}

static const char *const talkers[] = {"GP", "GN", "GL", "GA", "GB", "BD", "GQ", "GI"};

static int talker_index(const char *t)
{
    for (size_t i = 0; i < sizeof(talkers) / sizeof(talkers[0]); ++i)
        if (t[0] == talkers[i][0] && t[1] == talkers[i][1])
            return (int)i;
    return -1;
}

static bool is_talker(const char *t)
{
    for (size_t i = 0; i < sizeof(talkers) / sizeof(talkers[0]); ++i)
        if (t[0] == talkers[i][0] && t[1] == talkers[i][1])
            return true;
    return false;
}

/* $xxRMC,time,status,lat,N,lon,E,knots,course,ddmmyy,magvar,E,mode[,navstatus] */
static bool rmc(meshcore_nmea_fix_t *fix, char **f, int n)
{
    if (n < 10)
        return false;
    bool good = f[2][0] == 'A' && f[2][1] == '\0';
    if (n >= 13 && f[12][0] == 'N') /* mode: no fix */
        good = false;
    meshcore_geo_point_t p;
    if (good && !position(f[3], f[4], f[5], f[6], &p))
        return false;
    uint8_t h = 0, m = 0, s = 0;
    bool timed = clock_time(f[1], &h, &m, &s);
    const char *d = f[9];
    bool dated = strlen(d) == 6;
    for (int i = 0; dated && i < 6; ++i)
        dated = d[i] >= '0' && d[i] <= '9';
    int day = dated ? (d[0] - '0') * 10 + (d[1] - '0') : 0, month = dated ? (d[2] - '0') * 10 + (d[3] - '0') : 0,
        year = dated ? 2000 + (d[4] - '0') * 10 + (d[5] - '0') : 0;
    if (dated && (day < 1 || day > 31 || month < 1 || month > 12))
        dated = false;
    fix->valid = good;
    if (good)
        fix->point = p;
    fix->has_time = timed && dated;
    if (fix->has_time) {
        fix->year = (uint16_t)year;
        fix->month = (uint8_t)month;
        fix->day = (uint8_t)day;
        fix->hour = h;
        fix->minute = m;
        fix->second = s;
    }
    double knots, course;
    fix->has_motion = good && number(f[7], &knots) && knots >= 0.0 && knots < 2000.0;
    if (fix->has_motion) {
        fix->speed_kmh = (float)(knots * 1.852);
        fix->course_deg = number(f[8], &course) && course >= 0.0 && course < 360.0 ? (float)course : 0.0f;
    }
    return true;
}

/* $xxGGA,time,lat,N,lon,E,quality,satellites,hdop,altitude,M,separation,M,age,station */
static bool gga(meshcore_nmea_fix_t *fix, char **f, int n)
{
    if (n < 10)
        return false;
    double q, sats, hdop, alt;
    if (!number(f[6], &q) || q < 0.0 || q > 9.0)
        return false;
    bool good = q >= 1.0 && q != 6.0; /* 6: estimated (dead reckoning), not a fix */
    meshcore_geo_point_t p;
    if (good && !position(f[2], f[3], f[4], f[5], &p))
        return false;
    fix->valid = good;
    if (good)
        fix->point = p;
    fix->satellites = number(f[7], &sats) && sats >= 0.0 && sats < 100.0 ? (uint8_t)sats : 0;
    fix->hdop = good && number(f[8], &hdop) && hdop > 0.0 && hdop < 100.0 ? (float)hdop : 0.0f;
    fix->has_altitude = good && number(f[9], &alt) && alt > -1000.0 && alt < 20000.0;
    fix->altitude_m = fix->has_altitude ? (float)alt : 0.0f;
    return true;
}

/* $xxGSV,messages,number,in view,(prn,elevation,azimuth,snr)x0..4[,signal] */
static bool gsv(meshcore_nmea_fix_t *fix, const char *type, char **f, int n)
{
    double total, number_of, index;
    if (n < 4 || !number(f[1], &total) || !number(f[2], &index) || !number(f[3], &number_of) || total < 1.0 ||
        total > 9.0 || index < 1.0 || index > total || number_of < 0.0 || number_of > 99.0)
        return false;
    int t = talker_index(type);
    if (t >= 0 && index == 1.0) /* the count is in every message: taken once per cycle */
        fix->in_view[t] = (uint8_t)number_of;
    return true;
}

unsigned int meshcore_nmea_in_view(const meshcore_nmea_fix_t *fix)
{
    if (fix == NULL)
        return 0;
    unsigned int sum = 0;
    for (size_t i = 0; i < sizeof(fix->in_view); ++i)
        if (i != 4 && i != 5 && i != 1) /* GB/BD apart; GN is a mix of the others */
            sum += fix->in_view[i];
    sum += fix->in_view[4] > fix->in_view[5] ? fix->in_view[4] : fix->in_view[5];
    if (sum == 0)
        sum = fix->in_view[1]; /* a receiver that only says GN */
    return sum;
}

bool meshcore_nmea_sentence(meshcore_nmea_t *nmea, const char *sentence)
{
    if (nmea == NULL)
        return false;
    if (sentence == NULL || sentence[0] != '$') {
        ++nmea->rejected;
        return false;
    }
    size_t length = strlen(sentence);
    char buffer[MESHCORE_NMEA_LINE_MAX + 1];
    const char *star = strrchr(sentence, '*');
    bool ok = length <= MESHCORE_NMEA_LINE_MAX && star != NULL && star[1] != '\0' && star[2] != '\0' && star[3] == '\0';
    int high = ok ? hex(star[1]) : -1, low = ok ? hex(star[2]) : -1;
    if (high < 0 || low < 0) {
        ++nmea->rejected;
        return false;
    }
    uint8_t sum = 0;
    for (const char *c = sentence + 1; c < star; ++c) {
        if (*c < 0x20 || *c > 0x7E) { /* printable ASCII only */
            ++nmea->rejected;
            return false;
        }
        sum ^= (uint8_t)*c;
    }
    if (sum != (uint8_t)(high * 16 + low)) {
        ++nmea->rejected;
        return false;
    }
    size_t body = (size_t)(star - sentence - 1);
    memcpy(buffer, sentence + 1, body);
    buffer[body] = '\0';
    char *fields[FIELDS_MAX];
    int n = 0;
    for (char *p = buffer;;) { /* split on commas, empty fields kept */
        if (n == FIELDS_MAX) {
            ++nmea->rejected;
            return false;
        }
        fields[n++] = p;
        char *comma = strchr(p, ',');
        if (comma == NULL)
            break;
        *comma = '\0';
        p = comma + 1;
    }
    const char *type = fields[0];
    bool done;
    if (strlen(type) != 5 || !is_talker(type)) {
        done = false;
    } else {
        meshcore_nmea_fix_t next = nmea->fix; /* only a sentence that holds changes the fix */
        if (strcmp(type + 2, "RMC") == 0)
            done = rmc(&next, fields, n);
        else if (strcmp(type + 2, "GGA") == 0)
            done = gga(&next, fields, n);
        else if (strcmp(type + 2, "GSV") == 0)
            done = gsv(&next, type, fields, n);
        else
            done = true; /* GSA, VTG, TXT...: checked, nothing to take */
        if (done)
            nmea->fix = next;
    }
    if (done)
        ++nmea->sentences;
    else
        ++nmea->rejected;
    return done;
}

unsigned int meshcore_nmea_feed(meshcore_nmea_t *nmea, const uint8_t *data, size_t length)
{
    unsigned int accepted = 0;
    if (nmea == NULL || data == NULL)
        return 0;
    for (size_t i = 0; i < length; ++i) {
        char c = (char)data[i];
        if (c == '$') { /* a new sentence, whatever was before */
            if (nmea->in_sentence)
                ++nmea->rejected; /* cut short */
            nmea->in_sentence = true;
            nmea->too_long = false;
            nmea->length = 0;
        }
        if (!nmea->in_sentence)
            continue;
        if (c == '\r' || c == '\n') {
            nmea->in_sentence = false;
            if (nmea->too_long) {
                ++nmea->rejected;
                continue;
            }
            nmea->line[nmea->length] = '\0';
            if (meshcore_nmea_sentence(nmea, nmea->line))
                ++accepted;
            continue;
        }
        if (nmea->length < MESHCORE_NMEA_LINE_MAX)
            nmea->line[nmea->length++] = c;
        else
            nmea->too_long = true;
    }
    return accepted;
}

int64_t meshcore_nmea_epoch(const meshcore_nmea_fix_t *fix)
{
    if (fix == NULL || !fix->has_time)
        return -1;
    /* Days from civil (Howard Hinnant), no time zone involved. */
    int y = fix->year, m = fix->month, d = fix->day;
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + doe - 719468;
    return days * 86400 + fix->hour * 3600 + fix->minute * 60 + fix->second;
}
