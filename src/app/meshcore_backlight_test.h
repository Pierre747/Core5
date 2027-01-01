#ifndef MESHCORE_BACKLIGHT_TEST_H
#define MESHCORE_BACKLIGHT_TEST_H
/* 1.1.7 (Pierre's ST7121: 1 % looks almost as bright as 100 %): the
 * backlight test of Options › Diagnostic. A light screen at 100 % first
 * (the reference), then 1 % with the PWM at four frequencies, so the eye
 * tells which one the screen's LED driver really follows. 5 kHz is the one
 * used until now (the same as M5Stack's BSP). */
#include <stdint.h>

#define MESHCORE_BACKLIGHT_NORMAL_HZ 5000U
#define MESHCORE_BACKLIGHT_TEST_STEPS 5U

typedef struct {
    unsigned int hz, percent;
    uint32_t ms;
} meshcore_backlight_step_t;

/* Step i (0..STEPS-1), or NULL past the last. */
const meshcore_backlight_step_t *meshcore_backlight_test_step(unsigned int i);
/* The step shown elapsed_ms after the start, -1 once the test is over. */
int meshcore_backlight_test_at(uint32_t elapsed_ms);
/* The whole test, in ms. */
uint32_t meshcore_backlight_test_length(void);
#endif
