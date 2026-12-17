#ifndef MESHCORE_PINPAD_H
#define MESHCORE_PINPAD_H
/* Keypad of the PIN code (0.9.8): a title, one dot per digit typed, a
 * message line and twelve keys (1 to 9, effacer, 0, OK). The lock screen
 * and Options use it. The digits are never shown, never kept after OK or
 * clear, and never logged. LVGL thread. */
#include "lvgl/lvgl.h"
#include <stdbool.h>

#define MESHCORE_PIN_MIN 4U
#define MESHCORE_PIN_MAX 6U

/* OK with 4 to 6 digits: pin is '\0'-terminated, valid during the call
 * only. The pad is cleared after the call (the callback may set a new
 * title or message, or delete the pad). */
typedef void (*meshcore_pinpad_cb_t)(lv_obj_t *pad, const char *pin, void *user_data);

lv_obj_t *meshcore_pinpad_create(lv_obj_t *parent, bool compact, meshcore_pinpad_cb_t cb, void *user_data);
void meshcore_pinpad_set_title(lv_obj_t *pad, const char *title);
/* A line under the dots ("Code incorrect"), "" for none; error: in red. */
void meshcore_pinpad_set_message(lv_obj_t *pad, const char *message, bool error);
/* 0.9.38: the digits OK asks for, one ring each (4 by default; 6 for a
 * Bluetooth PIN, always six digits). */
void meshcore_pinpad_set_digits(lv_obj_t *pad, unsigned int need);
/* Forgets the digits typed. */
void meshcore_pinpad_clear(lv_obj_t *pad);
/* Keys answer or not (a wait after wrong codes). */
void meshcore_pinpad_set_enabled(lv_obj_t *pad, bool enabled);
/* Tests: the key object for '0'..'9', '<' (effacer) or '>' (OK). */
lv_obj_t *meshcore_pinpad_key(lv_obj_t *pad, char key);
/* Tests: digits typed so far, title and message. */
unsigned int meshcore_pinpad_length(lv_obj_t *pad);
/* Tests: the dots shown (typed or still needed). */
unsigned int meshcore_pinpad_rings(lv_obj_t *pad);
const char *meshcore_pinpad_title(lv_obj_t *pad);
const char *meshcore_pinpad_message(lv_obj_t *pad);

#endif
