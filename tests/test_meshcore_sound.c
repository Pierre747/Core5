/* Notification chimes (0.9.0): lengths, bounds, no click, volume curve. */
#include "app/meshcore_sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x);                                 \
            exit(EXIT_FAILURE);                                                                                   \
        }                                                                                                         \
    } while (0)

static int16_t buf[24000];

int main(void)
{
    const uint32_t rate = 24000;
    CHECK(meshcore_sound_frames(MESHCORE_SOUND_MESSAGE, rate) == 450U * 24U); /* 110 + 340 ms */
    CHECK(meshcore_sound_frames(MESHCORE_SOUND_CONTACT, rate) == 480U * 24U);
    CHECK(meshcore_sound_frames(MESHCORE_SOUND_UPDATE, rate) == 380U * 24U);
    for (int s = MESHCORE_SOUND_POINT_0; s <= MESHCORE_SOUND_POINT_4; ++s) /* 1.2.1: pointing beeps */
        CHECK(meshcore_sound_frames((meshcore_sound_t)s, rate) == 90U * 24U);
    CHECK(meshcore_sound_frames(MESHCORE_SOUND_COUNT, rate) == 0 && meshcore_sound_frames(MESHCORE_SOUND_MESSAGE, 0) == 0);
    for (int s = 0; s < MESHCORE_SOUND_COUNT; ++s) {
        size_t total = meshcore_sound_frames((meshcore_sound_t)s, rate);
        CHECK(total > 0 && total < sizeof(buf) / sizeof(buf[0]));
        /* In chunks of 240 frames, as the Tab5 plays it: same as in one go. */
        static int16_t whole[24000];
        CHECK(meshcore_sound_render((meshcore_sound_t)s, rate, 0, whole, total + 100) == total);
        size_t off = 0, n;
        while ((n = meshcore_sound_render((meshcore_sound_t)s, rate, off, buf + off, 240)) > 0)
            off += n;
        CHECK(off == total && memcmp(buf, whole, total * sizeof(int16_t)) == 0);
        CHECK(meshcore_sound_render((meshcore_sound_t)s, rate, total, buf, 10) == 0);
        int peak = 0;
        long jump = 0;
        for (size_t i = 0; i < total; ++i) {
            int a = whole[i] < 0 ? -whole[i] : whole[i];
            peak = a > peak ? a : peak;
            if (i > 0) {
                long d = (long)whole[i] - whole[i - 1];
                jump = labs(d) > jump ? labs(d) : jump;
            }
        }
        /* Loud enough, under half of full scale, no click: it starts and
         * ends at 0 and never jumps between two samples. */
        CHECK(peak > 6000 && peak <= 16384);
        CHECK(abs(whole[0]) < 200 && abs(whole[total - 1]) < 200);
        if (s != MESHCORE_SOUND_CLICK)
            CHECK(jump < 8000); /* a 3.1 kHz harmonic moves ~5600 a sample; a click is a full-scale step */
        else
            CHECK(jump < 16000); /* the touch click is meant to be sharp, not a full-scale step */
    }
    /* 0.9.6: the touch click is short and dry, quieter than the chimes,
     * nearly all of it in the first 6 ms. */
    {
        size_t total = meshcore_sound_frames(MESHCORE_SOUND_CLICK, rate);
        CHECK(total == 18U * 24U);
        static int16_t c[18 * 24];
        CHECK(meshcore_sound_render(MESHCORE_SOUND_CLICK, rate, 0, c, total) == total);
        double head = 0, all = 0;
        int peak = 0;
        for (size_t i = 0; i < total; ++i) {
            double e = (double)c[i] * c[i];
            all += e;
            if (i < 6U * 24U)
                head += e;
            int a = c[i] < 0 ? -c[i] : c[i];
            peak = a > peak ? a : peak;
        }
        CHECK(head > 0.95 * all);
        int chime = 0;
        size_t m = meshcore_sound_frames(MESHCORE_SOUND_MESSAGE, rate);
        CHECK(meshcore_sound_render(MESHCORE_SOUND_MESSAGE, rate, 0, buf, m) == m);
        for (size_t i = 0; i < m; ++i)
            chime = abs(buf[i]) > chime ? abs(buf[i]) : chime;
        CHECK(peak < chime);
        CHECK(meshcore_sound_frames(MESHCORE_SOUND_CLICK, 0) == 0);
    }
    CHECK(meshcore_sound_render(MESHCORE_SOUND_MESSAGE, rate, 0, NULL, 10) == 0);
    /* Volume: 100 % = 0 dB, 50 % = -12 dB, 10 % = -40 dB, 0 = -96 dB; never louder as it goes down. */
    CHECK(meshcore_sound_dac_volume(100) == 0x00 && meshcore_sound_dac_volume(150) == 0x00);
    CHECK(meshcore_sound_dac_volume(50) == 24 && meshcore_sound_dac_volume(10) == 80);
    CHECK(meshcore_sound_dac_volume(0) == 0xC0 && meshcore_sound_dac_volume(1) == 160);
    for (unsigned int v = 1; v <= 100; ++v)
        CHECK(meshcore_sound_dac_volume(v) <= meshcore_sound_dac_volume(v - 1));
    puts("sound: chimes, touch click, chunks, bounds, no click, volume curve passed");
    return EXIT_SUCCESS;
}
