/* NMEA 0183 from the GPS module (M5Stack GPS v2.1 on the Tab5 M5-Bus):
 * checksums, RMC, GGA, pieces, garbage, limits; and the receiver mailbox. */
#include "app/meshcore_gps.h"
#include "app/meshcore_nmea.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);                                                  \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    } while (0)

/* "$" body "*hh" with the right checksum (or a wrong one). */
static const char *sentence(const char *body, bool right)
{
    static char out[200];
    unsigned int sum = 0;
    for (const char *c = body; *c; ++c)
        sum ^= (unsigned char)*c;
    snprintf(out, sizeof(out), "$%s*%02X", body, right ? sum : (sum ^ 0x5A));
    return out;
}

static bool near(double a, double b) { return fabs(a - b) < 1e-6; }

static void test_checksums(void)
{
    meshcore_nmea_t n;
    meshcore_nmea_init(&n);
    /* A real frame, its own checksum. */
    CHECK(meshcore_nmea_sentence(&n, "$GPGGA,092750.000,5321.6802,N,00630.3372,W,1,8,1.03,61.7,M,55.2,M,,*76"));
    CHECK(n.fix.valid && n.fix.satellites == 8 && fabsf(n.fix.hdop - 1.03f) < 1e-4f);
    CHECK(near(n.fix.point.latitude, 53.0 + 21.6802 / 60.0) && near(n.fix.point.longitude, -(6.0 + 30.3372 / 60.0)));
    CHECK(n.fix.has_altitude && fabsf(n.fix.altitude_m - 61.7f) < 1e-4f);
    /* Wrong, missing, lowercase-hex, truncated checksums. */
    CHECK(!meshcore_nmea_sentence(&n, "$GPGGA,092750.000,5321.6802,N,00630.3372,W,1,8,1.03,61.7,M,55.2,M,,*77"));
    CHECK(!meshcore_nmea_sentence(&n, "$GPGGA,092750.000,5321.6802,N,00630.3372,W,1,8,1.03,61.7,M,55.2,M,,"));
    CHECK(meshcore_nmea_sentence(&n, "$GPGGA,092750.000,5321.6802,N,00630.3372,W,1,8,1.03,61.7,M,55.2,M,,*76"));
    CHECK(!meshcore_nmea_sentence(&n, "$GPGGA,092750.000,5321.6802,N,00630.3372,W,1,8,1.03,61.7,M,55.2,M,,*7"));
    CHECK(!meshcore_nmea_sentence(&n, "GPGGA,1*00"));
    CHECK(n.sentences == 2 && n.rejected == 4);
}

static void test_rmc_gga(void)
{
    meshcore_nmea_t n;
    meshcore_nmea_init(&n);
    /* Marmande, NMEA 4.1 RMC (mode and navigation status). */
    CHECK(meshcore_nmea_sentence(&n, sentence("GNRMC,214512.00,A,4429.9100,N,00009.9600,E,0.40,123.4,081226,,,A,V", true)));
    CHECK(n.fix.valid && near(n.fix.point.latitude, 44.0 + 29.91 / 60.0) && near(n.fix.point.longitude, 9.96 / 60.0));
    CHECK(n.fix.has_time && n.fix.year == 2026 && n.fix.month == 12 && n.fix.day == 8 && n.fix.hour == 21 &&
          n.fix.minute == 45 && n.fix.second == 12);
    CHECK(meshcore_nmea_epoch(&n.fix) == 1796766312LL); /* 2026-12-08 21:45:12 UTC */
    CHECK(n.fix.has_motion && fabsf(n.fix.speed_kmh - 0.40f * 1.852f) < 1e-3f && fabsf(n.fix.course_deg - 123.4f) < 1e-3f);
    /* GGA: satellites and HDOP on top. */
    CHECK(meshcore_nmea_sentence(&n, sentence("GNGGA,214513.00,4429.9110,N,00009.9610,E,1,07,1.8,42.0,M,49.6,M,,", true)));
    CHECK(n.fix.valid && n.fix.satellites == 7 && fabsf(n.fix.hdop - 1.8f) < 1e-4f);
    /* South and west. */
    CHECK(meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,3352.1280,S,15112.7340,E,0,0,010127,,,D", true)));
    CHECK(n.fix.point.latitude < -33.8 && n.fix.point.longitude > 151.2);
    CHECK(meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,4045.0000,N,07400.0000,W,0,0,010127,,,A", true)));
    CHECK(near(n.fix.point.latitude, 40.75) && near(n.fix.point.longitude, -74.0));
    /* Void RMC, no-fix mode, GGA quality 0 and 6: no position, the last one kept. */
    meshcore_geo_point_t kept = n.fix.point;
    CHECK(meshcore_nmea_sentence(&n, sentence("GNRMC,214514.00,V,,,,,,,081226,,,N,V", true)));
    CHECK(!n.fix.valid && near(n.fix.point.latitude, kept.latitude) && n.fix.has_time);
    CHECK(meshcore_nmea_sentence(&n, sentence("GNRMC,214514.00,A,4429.9100,N,00009.9600,E,,,081226,,,N,V", true)));
    CHECK(!n.fix.valid);
    CHECK(meshcore_nmea_sentence(&n, sentence("GNGGA,214515.00,,,,,0,00,99.99,,,,,,", true)));
    CHECK(!n.fix.valid && n.fix.satellites == 0);
    CHECK(meshcore_nmea_sentence(&n, sentence("GNGGA,214515.00,4429.9110,N,00009.9610,E,6,04,2.0,40.0,M,,M,,", true)));
    CHECK(!n.fix.valid);
    /* Out of range or malformed: refused, the fix unchanged. */
    meshcore_nmea_fix_t before = n.fix;
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,9130.0000,N,00000.0000,E,0,0,010127,,,A", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,4460.0000,N,00000.0000,E,0,0,010127,,,A", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,4430.0000,X,00000.0000,E,0,0,010127,,,A", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,44a0.0000,N,00000.0000,E,0,0,010127,,,A", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,4430.0000,N,18100.0000,E,0,0,010127,,,A", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPRMC,000000,A,443.0000,N,00000.0000,E,0,0,010127,,,A", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPGGA,1,2", true)));
    CHECK(!meshcore_nmea_sentence(&n, sentence("XXRMC,000000,A,4430.0000,N,00000.0000,E,0,0,010127,,,A", true)));
    CHECK(memcmp(&before, &n.fix, sizeof(before)) == 0);
    /* A bad date: no time, the position still good. */
    CHECK(meshcore_nmea_sentence(&n, sentence("GPRMC,250000,A,4430.0000,N,00000.0000,E,0,0,320126,,,A", true)));
    CHECK(n.fix.valid && !n.fix.has_time && meshcore_nmea_epoch(&n.fix) == -1);
    /* GSV: satellites in view, per system, summed (0.8.0); other sentences
     * checked, accepted, nothing taken. */
    unsigned int s = n.sentences;
    CHECK(meshcore_nmea_in_view(&n.fix) == 0);
    CHECK(meshcore_nmea_sentence(&n, sentence("GPGSV,3,1,11,10,63,137,17,07,61,098,15,05,59,290,20,08,54,157,30", true)));
    CHECK(meshcore_nmea_sentence(&n, sentence("GPGSV,3,2,11,13,40,050,,15,10,300,,18,05,020,,20,03,180,", true)));
    CHECK(meshcore_nmea_sentence(&n, sentence("GLGSV,2,1,07,65,40,050,22,66,60,100,25,72,10,300,,81,05,020,", true)));
    CHECK(meshcore_nmea_sentence(&n, sentence("GBGSV,1,1,04,01,40,050,22,02,60,100,25,03,10,300,,04,05,020,", true)));
    CHECK(meshcore_nmea_sentence(&n, sentence("BDGSV,1,1,03,01,40,050,22,02,60,100,25,03,10,300,", true)));
    CHECK(meshcore_nmea_in_view(&n.fix) == 11 + 7 + 4);
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPGSV,0,1,11", true))); /* no messages: refused */
    CHECK(!meshcore_nmea_sentence(&n, sentence("GPGSV,2,3,11", true))); /* message past the count */
    CHECK(meshcore_nmea_sentence(&n, sentence("GPTXT,01,01,02,ANTSTATUS=OK", true)));
    CHECK(n.sentences == s + 6);
}

static void test_stream(void)
{
    meshcore_nmea_t n;
    meshcore_nmea_init(&n);
    char stream[600];
    snprintf(stream, sizeof(stream), "garbage\x01\xff%s\r\n", sentence("GNGGA,000001.00,4429.9100,N,00009.9600,E,1,05,2.1,40.0,M,,M,,", true));
    size_t used = strlen(stream);
    snprintf(stream + used, sizeof(stream) - used, "%s\r\n", sentence("GNRMC,000001.00,A,4429.9100,N,00009.9600,E,0.0,,081226,,,A,V", true));
    used = strlen(stream);
    /* Byte by byte: two sentences. */
    unsigned int total = 0;
    for (size_t i = 0; i < used; ++i)
        total += meshcore_nmea_feed(&n, (const uint8_t *)stream + i, 1);
    CHECK(total == 2 && n.fix.valid && n.fix.satellites == 5 && n.fix.has_time);
    /* A sentence cut by a new "$", one too long, one with a control byte. */
    meshcore_nmea_init(&n);
    const char *cut = "$GNGGA,0000$GPTXT,01,01,02,X*";
    CHECK(meshcore_nmea_feed(&n, (const uint8_t *)cut, strlen(cut)) == 0);
    char lng[300] = "$GPTXT,";
    memset(lng + 7, 'A', 200);
    strcpy(lng + 207, "*00\r\n");
    CHECK(meshcore_nmea_feed(&n, (const uint8_t *)lng, strlen(lng)) == 0);
    const char *ctl = "$GPTXT,01,01,02,\x07*00\r\n";
    CHECK(meshcore_nmea_feed(&n, (const uint8_t *)ctl, strlen(ctl)) == 0);
    CHECK(n.rejected == 4 && n.sentences == 0); /* the two cut short, the long one, the control byte */
    /* And then a good one still goes through. */
    snprintf(stream, sizeof(stream), "%s\n", sentence("GPTXT,01,01,02,OK", true));
    CHECK(meshcore_nmea_feed(&n, (const uint8_t *)stream, strlen(stream)) == 1);
    /* Nothing breaks on empty or NULL input. */
    CHECK(meshcore_nmea_feed(&n, NULL, 5) == 0 && meshcore_nmea_feed(NULL, (const uint8_t *)"$", 1) == 0);
    CHECK(!meshcore_nmea_sentence(&n, NULL) && !meshcore_nmea_sentence(NULL, "$GPTXT*00") && meshcore_nmea_epoch(NULL) == -1);
}

static void test_mailbox(void)
{
    meshcore_gps_reset();
    meshcore_gps_snapshot_t g;
    meshcore_gps_snapshot(&g);
    CHECK(!g.present && g.sentences == 0);
    char line[200];
    snprintf(line, sizeof(line), "%s\r\n", sentence("GNGGA,000001.00,,,,,0,00,,,,,,,", true));
    meshcore_gps_feed((const uint8_t *)line, strlen(line), 1000);
    meshcore_gps_snapshot(&g);
    CHECK(g.present && !g.fix.valid && g.last_sentence_ms == 1000 && g.last_fix_ms == 0 && g.serial == 1);
    snprintf(line, sizeof(line), "%s\r\n", sentence("GNGGA,000002.00,4429.9100,N,00009.9600,E,1,06,1.2,40.0,M,,M,,", true));
    meshcore_gps_feed((const uint8_t *)line, strlen(line), 2000);
    meshcore_gps_snapshot(&g);
    CHECK(g.fix.valid && g.last_fix_ms == 2000 && g.serial == 2 && g.fix.satellites == 6);
    meshcore_gps_feed((const uint8_t *)"noise\r\n", 7, 3000); /* not a sentence: time does not move */
    meshcore_gps_snapshot(&g);
    CHECK(g.last_sentence_ms == 2000 && g.serial == 2);
    meshcore_gps_reset();
    meshcore_gps_snapshot(&g);
    CHECK(!g.present && !g.fix.valid);
}

int main(void)
{
    test_checksums();
    test_rmc_gga();
    test_stream();
    test_mailbox();
    puts("NMEA: checksums, RMC, GGA, south and west, void fixes, limits, stream pieces and the receiver passed");
    return EXIT_SUCCESS;
}
