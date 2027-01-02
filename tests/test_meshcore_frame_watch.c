/* 1.1.2: frame gaps and DSI errors for the cyan-flash diagnostic. */
#include "app/meshcore_frame_watch.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static void test_gaps(void)
{
    meshcore_frame_watch_t w;
    meshcore_frame_watch_init(&w, 50000);
    meshcore_frame_gap_t g;
    int64_t t = 1000000;
    for (int i = 0; i < 600; ++i, t += 17300) /* 57.8 Hz, the ST7121 */
        meshcore_frame_watch_frame(&w, t);
    CHECK(!meshcore_frame_watch_take(&w, &g));
    CHECK(w.frames == 600);
    CHECK(meshcore_frame_watch_longest(&w) == 17300);
    CHECK(meshcore_frame_watch_longest(&w) == 0); /* started again */
    t += 500000; /* half a second without a frame */
    meshcore_frame_watch_frame(&w, t);
    CHECK(meshcore_frame_watch_take(&w, &g) && g.gap_us == 517300 && g.at_us == t);
    CHECK(!meshcore_frame_watch_take(&w, &g));
    CHECK(meshcore_frame_watch_longest(&w) == 517300);
    /* More gaps than the ring holds: the first ones kept, the rest counted. */
    for (unsigned i = 0; i < MESHCORE_FRAME_GAPS + 3U; ++i) {
        t += 60000;
        meshcore_frame_watch_frame(&w, t);
    }
    CHECK(w.dropped == 3);
    unsigned taken = 0;
    while (meshcore_frame_watch_take(&w, &g)) {
        CHECK(g.gap_us == 60000);
        ++taken;
    }
    CHECK(taken == MESHCORE_FRAME_GAPS);
    t += 60000; /* room again */
    meshcore_frame_watch_frame(&w, t);
    CHECK(meshcore_frame_watch_take(&w, &g) && g.at_us == t);
    /* Clock going backwards or the same instant: no gap. */
    meshcore_frame_watch_frame(&w, t - 5);
    meshcore_frame_watch_frame(&w, t - 5);
    CHECK(!meshcore_frame_watch_take(&w, &g));
    meshcore_frame_watch_frame(NULL, t);
    CHECK(!meshcore_frame_watch_take(NULL, &g) && !meshcore_frame_watch_take(&w, NULL));
    CHECK(meshcore_frame_watch_longest(NULL) == 0);
    /* Head and tail wrapping around UINT32_MAX. */
    meshcore_frame_watch_init(&w, 50000);
    w.head = w.tail = UINT32_MAX - 1U;
    t = 1;
    for (int i = 0; i < 4; ++i) {
        t += 100000;
        meshcore_frame_watch_frame(&w, t);
    }
    taken = 0;
    while (meshcore_frame_watch_take(&w, &g))
        ++taken;
    CHECK(taken == 3); /* the first frame only starts the clock */
}

static void test_dsi_text(void)
{
    char s[160];
    meshcore_dsi_errors_text(0, 0, s, sizeof(s));
    CHECK(strcmp(s, "none") == 0);
    meshcore_dsi_errors_text(0, (1U << 3) | (1U << 4) | (1U << 19), s, sizeof(s));
    CHECK(strcmp(s, "ECC multi, CRC, DPI payload under") == 0);
    meshcore_dsi_errors_text(0x0001000FU, 1U << 13, s, sizeof(s));
    CHECK(strcmp(s, "panel ack error 0x000f, D-PHY error 0, bit 13 of st1") == 0);
    meshcore_dsi_errors_text(1U << 31, 0, s, sizeof(s));
    CHECK(strcmp(s, "bit 31 of st0") == 0);
    char tiny[8];
    meshcore_dsi_errors_text(0xFFFFFFFFU, 0xFFFFFFFFU, tiny, sizeof(tiny)); /* cut, still a string */
    CHECK(strlen(tiny) < sizeof(tiny));
    meshcore_dsi_errors_text(0xFFFFFFFFU, 0xFFFFFFFFU, s, sizeof(s));
    CHECK(strlen(s) < sizeof(s));
    meshcore_dsi_errors_text(1, 1, NULL, 10);
    meshcore_dsi_errors_text(1, 1, s, 0);
}

int main(void)
{
    test_gaps();
    test_dsi_text();
    if (failures == 0)
        puts("meshcore_frame_watch: ok");
    return failures == 0 ? 0 : 1;
}
