#ifndef MESHCORE_FORM_H
#define MESHCORE_FORM_H
/* Building blocks of the Options sections, one look everywhere: a section
 * panel with its title, rows, texts, buttons, switches, choice chips and
 * steppers. Callbacks get user_data as their event user data. UI thread. */
#include "lvgl/lvgl.h"
#include <stdbool.h>

/* A bordered panel in column with a title ("Thème", "Bluetooth"...). */
lv_obj_t *meshcore_form_section(lv_obj_t *column, const char *title, bool compact);
/* A row of children, wrapping. */
lv_obj_t *meshcore_form_row(lv_obj_t *parent, bool compact);
/* A label; wrap: full width and wrapped. small: the note font. */
lv_obj_t *meshcore_form_text(lv_obj_t *parent, const char *text, bool small, uint32_t colour, bool wrap, bool compact);
lv_obj_t *meshcore_form_button(lv_obj_t *parent, const char *label, bool primary, bool compact, lv_event_cb_t cb,
                               void *user_data);
/* A switch with its label on one row; returns the switch. */
lv_obj_t *meshcore_form_switch(lv_obj_t *parent, const char *label, bool compact, lv_event_cb_t cb, void *user_data);
/* Chips: buttons shown checked when chosen (meshcore_form_choose). */
void meshcore_form_choose(lv_obj_t *const *chips, unsigned int count, unsigned int chosen);
/* Changes a label (or a button's label) only when different. */
void meshcore_form_set(lv_obj_t *label, const char *text);
void meshcore_form_set_button(lv_obj_t *button, const char *text);
/* A row "label  [−] value [+]" (label NULL: none). Compact: the label on its
 * own line, the value between its buttons taking the rest, wrapped and
 * centred. False on failure. */
bool meshcore_form_stepper(lv_obj_t *parent, const char *label, bool compact, lv_event_cb_t cb, void *user_data,
                           lv_obj_t **less, lv_obj_t **value, lv_obj_t **more);
/* Two-touch confirmations (CONFIRMER): the moment of the first touch, never
 * 0 (0 means "not asked"), and whether it is still within window_ms. */
uint32_t meshcore_form_arm(void);
bool meshcore_form_armed(uint32_t armed_at, uint32_t window_ms);
/* A slider 0..100 with its value label after it. */
lv_obj_t *meshcore_form_slider(lv_obj_t *parent, int32_t min, int32_t max, bool compact, lv_event_cb_t cb,
                               void *user_data);
#endif
