#include "app/meshcore_backlight_test.h"

#include <stddef.h>

static const meshcore_backlight_step_t steps[MESHCORE_BACKLIGHT_TEST_STEPS] = {
    {MESHCORE_BACKLIGHT_NORMAL_HZ, 100U, 3000U}, /* the reference */
    {200U, 1U, 6000U},
    {1000U, 1U, 6000U},
    {MESHCORE_BACKLIGHT_NORMAL_HZ, 1U, 6000U}, /* as until now */
    {20000U, 1U, 6000U},
};

const meshcore_backlight_step_t *meshcore_backlight_test_step(unsigned int i)
{
    return i < MESHCORE_BACKLIGHT_TEST_STEPS ? &steps[i] : NULL;
}

int meshcore_backlight_test_at(uint32_t elapsed_ms)
{
    for (unsigned int i = 0; i < MESHCORE_BACKLIGHT_TEST_STEPS; ++i) {
        if (elapsed_ms < steps[i].ms)
            return (int)i;
        elapsed_ms -= steps[i].ms;
    }
    return -1;
}

uint32_t meshcore_backlight_test_length(void)
{
    uint32_t all = 0;
    for (unsigned int i = 0; i < MESHCORE_BACKLIGHT_TEST_STEPS; ++i)
        all += steps[i].ms;
    return all;
}
