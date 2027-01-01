/* 1.1.7: the backlight test's steps (Options › Diagnostic). */
#include "app/meshcore_backlight_test.h"
#include <stdio.h>

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

int main(void)
{
    const meshcore_backlight_step_t *s = meshcore_backlight_test_step(0);
    CHECK(s != NULL && s->percent == 100U && s->hz == MESHCORE_BACKLIGHT_NORMAL_HZ);
    unsigned int low = 0, normal_low = 0;
    for (unsigned int i = 1; i < MESHCORE_BACKLIGHT_TEST_STEPS; ++i) {
        s = meshcore_backlight_test_step(i);
        CHECK(s != NULL && s->percent == 1U && s->hz >= 100U && s->hz <= 40000U);
        low += s != NULL && s->percent == 1U;
        normal_low += s != NULL && s->hz == MESHCORE_BACKLIGHT_NORMAL_HZ;
    }
    CHECK(low == 4U && normal_low == 1U); /* the frequency of today is among them */
    CHECK(meshcore_backlight_test_step(MESHCORE_BACKLIGHT_TEST_STEPS) == NULL);
    CHECK(meshcore_backlight_test_at(0) == 0);
    CHECK(meshcore_backlight_test_at(2999) == 0);
    CHECK(meshcore_backlight_test_at(3000) == 1);
    CHECK(meshcore_backlight_test_at(8999) == 1);
    CHECK(meshcore_backlight_test_at(9000) == 2);
    CHECK(meshcore_backlight_test_length() == 27000U);
    CHECK(meshcore_backlight_test_at(26999) == 4);
    CHECK(meshcore_backlight_test_at(27000) == -1);
    CHECK(meshcore_backlight_test_at(UINT32_MAX) == -1);
    if (failures == 0)
        puts("meshcore_backlight_test: ok");
    return failures == 0 ? 0 : 1;
}
