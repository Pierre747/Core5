#ifndef MESHCORE_KEYBOARD_H
#define MESHCORE_KEYBOARD_H
/* CORE5 on-screen keyboard (an lv_keyboard with its own maps and keys).
 *   text layout: AZERTY lower case, one-shot capital (shift), then digits,
 *                accents and symbols ("?123" / "abc");
 *   hex layout:  0-9 and a-f, for a channel key.
 * Characters go to the target text area through lv_textarea_add_text(), so
 * its LV_EVENT_INSERT filters (byte limit...) apply. Hide and enter are
 * reported to the owner. The state is freed with the keyboard. */
#include "lvgl/lvgl.h"
#include "app/meshcore_prefs.h"

typedef enum { MESHCORE_KEYBOARD_TEXT, MESHCORE_KEYBOARD_HEX } meshcore_keyboard_layout_t;
typedef enum { MESHCORE_KEYBOARD_HIDE, MESHCORE_KEYBOARD_ENTER } meshcore_keyboard_action_t;
typedef void (*meshcore_keyboard_cb_t)(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data);

/* Full width, hidden at start; NULL on failure. */
lv_obj_t *meshcore_keyboard_create(lv_obj_t *parent, bool compact, meshcore_keyboard_cb_t callback, void *user_data);
/* Text area receiving the keys (NULL: none). */
/* Also gives the field the keyboard focus of its group (if it has one), so
 * a physical keyboard types into it too. */
void meshcore_keyboard_set_target(lv_obj_t *keyboard, lv_obj_t *textarea);
lv_obj_t *meshcore_keyboard_target(lv_obj_t *keyboard);
void meshcore_keyboard_set_layout(lv_obj_t *keyboard, meshcore_keyboard_layout_t layout);
/* Letters of every CORE5 keyboard (AZERTY by default, QWERTY, QWERTZ),
 * used from the next meshcore_keyboard_set_layout() of each keyboard. */
void meshcore_keyboard_set_letters(meshcore_layout_t layout);
meshcore_layout_t meshcore_keyboard_letters(void);
/* Keyboard focus of its group for textarea (NULL: nothing). */
void meshcore_keyboard_focus(lv_obj_t *textarea);
#endif
