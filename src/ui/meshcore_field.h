#ifndef MESHCORE_FIELD_H
#define MESHCORE_FIELD_H
/* Text fields of CORE5: one component for every lv_textarea of the app.
 *
 * Every field:
 * - text selection (drag with the mouse or the finger), shown in violet;
 * - copy, cut, paste, select all, cursor and Shift + arrows selection
 *   (meshcore_field_command: Ctrl+C/X/V/A and the arrow keys in the
 *   simulator, src/simulator_input.c);
 * - typing or pasting over a selection replaces it, Backspace or Delete
 *   removes it (on-screen CORE5 keyboard and computer keyboard alike);
 * - a paste icon inside the field, on the right, while the clipboard holds
 *   text (meshcore_clipboard.h).
 * Sensitive fields (API keys, Wi-Fi password, channel keys, room password):
 * - masked by default; an eye icon inside the field on the right shows
 *   the state (open eye: shown in clear, crossed eye: masked) and switches
 *   it on a tap or a click, keeping text, cursor and selection;
 * - paste and selection allowed, copy and cut refused: a key never goes to
 *   the clipboard by accident;
 * - meshcore_field_mask() hides them again (the panels call it on closing).
 * Icons are drawn as thin violet strokes (no font glyph), 36 px targets
 * (26 px on the compact layout), for the mouse and the finger.
 * LVGL thread only; at most MESHCORE_FIELD_MAX fields alive at once (more
 * still work, without icons). Deleting a field forgets it. */
#include "lvgl/lvgl.h"

#define MESHCORE_FIELD_MAX 32

typedef enum {
    MESHCORE_FIELD_COPY,
    MESHCORE_FIELD_CUT,
    MESHCORE_FIELD_PASTE,
    MESHCORE_FIELD_SELECT_ALL,
    MESHCORE_FIELD_LEFT,
    MESHCORE_FIELD_RIGHT,
    MESHCORE_FIELD_HOME,
    MESHCORE_FIELD_END,
} meshcore_field_command_t;

/* Call once the field is styled (its right padding is kept, the icons go
 * beyond it). Calling it again only changes the sensitivity. */
bool meshcore_field_setup(lv_obj_t *textarea, bool sensitive);
/* Switches a field between ordinary and sensitive (masked when turned on). */
void meshcore_field_set_sensitive(lv_obj_t *textarea, bool sensitive);
bool meshcore_field_is_sensitive(lv_obj_t *textarea);
/* Shown in clear (sensitive fields only) or masked; cursor and selection
 * stay where they were. */
void meshcore_field_set_revealed(lv_obj_t *textarea, bool revealed);
bool meshcore_field_revealed(lv_obj_t *textarea);
/* Masked again and selection cleared (closing a panel). */
void meshcore_field_mask(lv_obj_t *textarea);
/* One editing command; extend: Shift held (cursor commands). True when the
 * field changed or the clipboard was written; false when refused (copy or
 * cut of a sensitive field, nothing selected, empty clipboard). */
bool meshcore_field_command(lv_obj_t *textarea, meshcore_field_command_t command, bool extend);
/* Selection in characters, start < end; false when nothing is selected. */
bool meshcore_field_selection(lv_obj_t *textarea, uint32_t *start, uint32_t *end);
void meshcore_field_select(lv_obj_t *textarea, uint32_t start, uint32_t end);
/* Removes the selected text (an erase key with a selection); false if none. */
bool meshcore_field_erase_selection(lv_obj_t *textarea);
/* The textarea holding the keyboard focus (default group), or NULL. */
lv_obj_t *meshcore_field_focused(void);
/* The clipboard may have changed: paste icons shown or hidden. */
void meshcore_field_clipboard_changed(void);
/* Icons, for tests: NULL when the field has none (eye: ordinary field). */
lv_obj_t *meshcore_field_eye(lv_obj_t *textarea);
lv_obj_t *meshcore_field_paste_button(lv_obj_t *textarea);

#endif
