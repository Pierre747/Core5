/* Battery curve (0.9.8): one reading every 5 min, 24 h kept, the time left
 * from the discharge, the text on the microSD and back. */
#include "app/meshcore_battery_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x);                                 \
            ++failures;                                                                                           \
        }                                                                                                         \
    } while (0)

#define T0 1797100000LL /* 12 December 2026 */

static meshcore_battery_log_t a, b;
static char text[MESHCORE_BATTERY_LOG_SAMPLES * MESHCORE_BATTERY_LOG_LINE];

int main(void)
{
    char t[48];
    meshcore_battery_log_init(&a);
    /* No date yet: nothing kept. */
    CHECK(!meshcore_battery_log_offer(&a, 0, 90, false, false) && !meshcore_battery_log_offer(&a, 1700000000, 90, false, false));
    CHECK(meshcore_battery_log_count(&a) == 0 && meshcore_battery_log_minutes_left(&a, T0) == -1);
    /* One every 5 min; a change of charge or cable at once. */
    CHECK(meshcore_battery_log_offer(&a, T0, 100, false, true));
    CHECK(!meshcore_battery_log_offer(&a, T0 + 60, 100, false, true));
    CHECK(meshcore_battery_log_offer(&a, T0 + 120, 100, false, false)); /* unplugged */
    CHECK(meshcore_battery_log_count(&a) == 2 && meshcore_battery_log_at(&a, 1)->epoch == T0 + 120);
    CHECK(meshcore_battery_log_at(&a, 2) == NULL);
    /* Too early to tell. */
    CHECK(meshcore_battery_log_minutes_left(&a, T0 + 120) == -1);
    /* 1 % every 6 min for an hour: 10 % in 60 min, 90 % left: 9 h. */
    int64_t now = T0 + 120;
    for (int i = 1; i <= 12; ++i) {
        now = T0 + 120 + i * 300;
        CHECK(meshcore_battery_log_offer(&a, now, (uint8_t)(100 - i * 300 / 360), false, false));
    }
    int left = meshcore_battery_log_minutes_left(&a, now);
    CHECK(left >= 520 && left <= 560);
    meshcore_battery_log_left_text(left, t, sizeof(t));
    CHECK(strcmp(t, "Encore environ 9 h") == 0);
    /* Stale: the last reading 20 min old. */
    CHECK(meshcore_battery_log_minutes_left(&a, now + 1200) == -1);
    /* On the cable: unknown. */
    CHECK(meshcore_battery_log_offer(&a, now + 60, 90, true, true));
    CHECK(meshcore_battery_log_minutes_left(&a, now + 60) == -1);
    /* Texts. */
    meshcore_battery_log_left_text(-1, t, sizeof(t));
    CHECK(t[0] == '\0');
    meshcore_battery_log_left_text(3, t, sizeof(t));
    CHECK(strcmp(t, "Encore environ 5 min") == 0);
    meshcore_battery_log_left_text(42, t, sizeof(t));
    CHECK(strcmp(t, "Encore environ 40 min") == 0);
    meshcore_battery_log_left_text(5 * 60 + 20, t, sizeof(t));
    CHECK(strcmp(t, "Encore environ 5 h 30") == 0);
    meshcore_battery_log_left_text(5 * 60 + 50, t, sizeof(t));
    CHECK(strcmp(t, "Encore environ 6 h") == 0);
    meshcore_battery_log_left_text(20 * 60 + 40, t, sizeof(t));
    CHECK(strcmp(t, "Encore environ 21 h") == 0);
    /* Text round trip, then hostile lines and old readings skipped. */
    size_t n = meshcore_battery_log_write(&a, text, sizeof(text));
    CHECK(n > 0 && strncmp(text, "1797100000 100 2\n", 17) == 0);
    meshcore_battery_log_init(&b);
    CHECK(meshcore_battery_log_read(&b, text, now + 60) == meshcore_battery_log_count(&a));
    /* Field by field: a struct's padding is not part of what is read
     * (0.9.44, memcmp failed on some builds). */
    CHECK(meshcore_battery_log_count(&b) == meshcore_battery_log_count(&a));
    for (size_t i = 0; i < meshcore_battery_log_count(&a); ++i) {
        const meshcore_battery_sample_t *x = meshcore_battery_log_at(&a, i), *y = meshcore_battery_log_at(&b, i);
        CHECK(x->epoch == y->epoch && x->level == y->level && x->charging == y->charging && x->external == y->external);
    }
    CHECK(meshcore_battery_log_write(&a, text, 10) == 0 && text[0] == '\0');
    meshcore_battery_log_init(&b);
    CHECK(meshcore_battery_log_read(&b,
                                    "1797100000 101 0\n1797100000 50 4\nabc\n-5 50 0\n1797100000 50 0 extra\n"
                                    "1700000000 50 0\n1797000000 50 0\n1797100000 80 1\r\n1797100000 70 0\n"
                                    "1797100300 70 0",
                                    T0 + 600) == 2);
    CHECK(meshcore_battery_log_count(&b) == 2 && meshcore_battery_log_at(&b, 0)->charging &&
          meshcore_battery_log_at(&b, 1)->level == 70);
    /* A day and more: 288 kept, the oldest dropped. */
    meshcore_battery_log_init(&b);
    for (int i = 0; i < 300; ++i)
        CHECK(meshcore_battery_log_offer(&b, T0 + i * 300, 80, false, false));
    CHECK(meshcore_battery_log_count(&b) == MESHCORE_BATTERY_LOG_SAMPLES &&
          meshcore_battery_log_at(&b, 0)->epoch == T0 + 12 * 300);
    /* The clock went back: the log starts again. */
    CHECK(meshcore_battery_log_offer(&b, T0, 80, false, false) && meshcore_battery_log_count(&b) == 1);
    CHECK(meshcore_battery_log_count(NULL) == 0 && meshcore_battery_log_at(NULL, 0) == NULL);
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    puts("battery log: readings, 24 h ring, time left, texts, microSD lines passed");
    return EXIT_SUCCESS;
}
