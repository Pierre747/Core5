#include "meshcore_keyboard.h"
#include "meshcore_field.h"
#include "meshcore_typography.h"
#include <string.h>

/* Keys with an action. LVGL symbols come from the fallback font. */
#define KEY_SHIFT LV_SYMBOL_UP
#define KEY_BACK LV_SYMBOL_BACKSPACE
#define KEY_HIDE LV_SYMBOL_DOWN
#define KEY_ENTER LV_SYMBOL_NEW_LINE
#define KEY_SPACE "espace"
#define KEY_DIGITS "?123"
#define KEY_LETTERS "abc"

typedef struct {
    lv_obj_t *target;
    meshcore_keyboard_cb_t callback;
    void *user_data;
    meshcore_keyboard_layout_t layout;
    bool upper;
} keyboard_t;

/* AZERTY maps: lower case, one capital, digits and accents; hexadecimal. */
static const char *const map_lower[] = {
    "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "\n",
    KEY_SHIFT, "w", "x", "c", "v", "b", "n", "é", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_ENTER, ""};
static const char *const map_upper[] = {
    "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "\n",
    KEY_SHIFT, "W", "X", "C", "V", "B", "N", "É", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_ENTER, ""};
/* QWERTY and QWERTZ: same rows and widths as AZERTY (é moves to the
 * middle row, m to the bottom one). */
static const char *const qwerty_lower[] = {
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", "é", "\n",
    KEY_SHIFT, "z", "x", "c", "v", "b", "n", "m", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_ENTER, ""};
static const char *const qwerty_upper[] = {
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "É", "\n",
    KEY_SHIFT, "Z", "X", "C", "V", "B", "N", "M", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_ENTER, ""};
static const char *const qwertz_lower[] = {
    "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", "é", "\n",
    KEY_SHIFT, "y", "x", "c", "v", "b", "n", "m", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_ENTER, ""};
static const char *const qwertz_upper[] = {
    "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "É", "\n",
    KEY_SHIFT, "Y", "X", "C", "V", "B", "N", "M", "’", KEY_BACK, "\n",
    KEY_HIDE, KEY_DIGITS, ",", KEY_SPACE, ".", "?", KEY_ENTER, ""};
static meshcore_layout_t letters = MESHCORE_LAYOUT_AZERTY;

static const char *const *lower_map(void)
{
    return letters == MESHCORE_LAYOUT_QWERTY ? qwerty_lower : letters == MESHCORE_LAYOUT_QWERTZ ? qwertz_lower : map_lower;
}
static const char *const *upper_map(void)
{
    return letters == MESHCORE_LAYOUT_QWERTY ? qwerty_upper : letters == MESHCORE_LAYOUT_QWERTZ ? qwertz_upper : map_upper;
}

static const char *const map_digits[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "à", "â", "ç", "è", "ê", "ë", "î", "ï", "ô", "ù", "\n",
    "!", "@", "#", "€", "&", "-", "+", "(", ")", KEY_BACK, "\n",
    KEY_HIDE, KEY_LETTERS, ":", KEY_SPACE, "/", "«", "»", KEY_ENTER, ""};
static const char *const map_hex[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "a", "b", "c", "d", "e", "f", KEY_BACK, "\n",
    KEY_HIDE, KEY_ENTER, ""};
#define N LV_BUTTONMATRIX_CTRL_NO_REPEAT
#define A (LV_BUTTONMATRIX_CTRL_NO_REPEAT | LV_BUTTONMATRIX_CTRL_CHECKED) /* action key style */
#define W(width, flags) ((lv_buttonmatrix_ctrl_t)((width) | (flags)))
static const lv_buttonmatrix_ctrl_t ctrl_letters[] = {
    N, N, N, N, N, N, N, N, N, N,
    N, N, N, N, N, N, N, N, N, N,
    W(3, A), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N),
    W(3, LV_BUTTONMATRIX_CTRL_CHECKED), /* backspace repeats */
    W(2, A), W(2, A), W(1, N), W(7, N), W(1, N), W(1, N), W(3, A)};
static const lv_buttonmatrix_ctrl_t ctrl_digits[] = {
    N, N, N, N, N, N, N, N, N, N,
    N, N, N, N, N, N, N, N, N, N,
    W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N),
    W(3, LV_BUTTONMATRIX_CTRL_CHECKED),
    W(2, A), W(2, A), W(1, N), W(6, N), W(1, N), W(1, N), W(1, N), W(3, A)};
static const lv_buttonmatrix_ctrl_t ctrl_hex[] = {
    N, N, N, N, N, N, N, N, N, N,
    W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(2, N), W(3, LV_BUTTONMATRIX_CTRL_CHECKED),
    W(1, A), W(1, A)};
#undef N
#undef A
#undef W

static keyboard_t *state(lv_obj_t *keyboard) { return keyboard ? lv_obj_get_user_data(keyboard) : NULL; }

static void show_letters(lv_obj_t *kb, keyboard_t *k, bool upper)
{
    k->upper = upper;
    lv_keyboard_set_mode(kb, upper ? LV_KEYBOARD_MODE_USER_2 : LV_KEYBOARD_MODE_USER_1);
}

static void key_pressed(lv_event_t *e)
{
    lv_obj_t *kb = lv_event_get_current_target(e);
    keyboard_t *k = state(kb);
    uint32_t button = lv_buttonmatrix_get_selected_button(kb);
    const char *key = button == LV_BUTTONMATRIX_BUTTON_NONE ? NULL : lv_buttonmatrix_get_button_text(kb, button);
    if (k == NULL || key == NULL)
        return;
    if (strcmp(key, KEY_SHIFT) == 0) {
        show_letters(kb, k, !k->upper);
    } else if (strcmp(key, KEY_DIGITS) == 0) {
        k->upper = false;
        lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_USER_3);
    } else if (strcmp(key, KEY_LETTERS) == 0) {
        show_letters(kb, k, false);
    } else if (strcmp(key, KEY_BACK) == 0) {
        if (k->target != NULL && !meshcore_field_erase_selection(k->target))
            lv_textarea_delete_char(k->target);
    } else if (strcmp(key, KEY_HIDE) == 0 || strcmp(key, KEY_ENTER) == 0) {
        /* The owner may delete or retarget the keyboard: nothing after this. */
        if (k->callback != NULL)
            k->callback(kb, strcmp(key, KEY_HIDE) == 0 ? MESHCORE_KEYBOARD_HIDE : MESHCORE_KEYBOARD_ENTER,
                        k->user_data);
    } else {
        if (k->target != NULL)
            lv_textarea_add_text(k->target, strcmp(key, KEY_SPACE) == 0 ? " " : key);
        if (k->upper) /* one capital, then back to lower case */
            show_letters(kb, k, false);
    }
}

static void keyboard_deleted(lv_event_t *e)
{
    lv_obj_t *kb = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != kb)
        return;
    lv_free(lv_obj_get_user_data(kb));
    lv_obj_set_user_data(kb, NULL);
}

lv_obj_t *meshcore_keyboard_create(lv_obj_t *parent, bool compact, meshcore_keyboard_cb_t callback, void *user_data)
{
    keyboard_t *k = lv_zalloc(sizeof(*k));
    if (k == NULL)
        return NULL;
    lv_obj_t *kb = lv_keyboard_create(parent);
    if (kb == NULL) {
        lv_free(k);
        return NULL;
    }
    lv_obj_set_user_data(kb, k);
    if (lv_obj_add_event_cb(kb, keyboard_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_free(k);
        lv_obj_set_user_data(kb, NULL);
        lv_obj_delete(kb);
        return NULL;
    }
    k->callback = callback;
    k->user_data = user_data;
    /* Keys are handled here: one-shot capital, layouts, hide and enter. */
    lv_obj_remove_event_cb(kb, lv_keyboard_def_event_cb);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_1, lower_map(), ctrl_letters);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_2, upper_map(), ctrl_letters);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_3, map_digits, ctrl_digits);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_4, map_hex, ctrl_hex);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_USER_1);
    lv_obj_set_size(kb, lv_pct(100), compact ? 150 : 236);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x0A0812), 0);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(kb, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(kb, 1, 0);
    lv_obj_set_style_border_color(kb, lv_color_hex(0x2F2540), 0);
    lv_obj_set_style_radius(kb, 0, 0);
    lv_obj_set_style_pad_all(kb, compact ? 4 : 8, 0);
    lv_obj_set_style_pad_gap(kb, compact ? 4 : 7, 0);
    lv_obj_set_style_text_font(kb, meshcore_typography_controls(), LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, lv_color_hex(0xECE4FB), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x1A1326), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_border_color(kb, lv_color_hex(0x3A2D52), LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 1, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x2A1C40), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, lv_color_hex(0xD9C4FF), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x3B2368), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(kb, lv_color_hex(0x9A6BE8), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_hidden(kb, true);
    if (lv_obj_add_event_cb(kb, key_pressed, LV_EVENT_VALUE_CHANGED, NULL) == NULL) {
        lv_obj_delete(kb); /* frees k */
        return NULL;
    }
    return kb;
}

void meshcore_keyboard_set_target(lv_obj_t *keyboard, lv_obj_t *textarea)
{
    keyboard_t *k = state(keyboard);
    if (k != NULL)
        k->target = textarea;
    meshcore_keyboard_focus(textarea);
}

void meshcore_keyboard_focus(lv_obj_t *textarea)
{
    /* The computer's keyboard (simulator) types where the on-screen one does. */
    lv_group_t *group = textarea ? lv_obj_get_group(textarea) : NULL;
    if (group != NULL && lv_group_get_focused(group) != textarea)
        lv_group_focus_obj(textarea);
}

lv_obj_t *meshcore_keyboard_target(lv_obj_t *keyboard)
{
    keyboard_t *k = state(keyboard);
    return k ? k->target : NULL;
}

void meshcore_keyboard_set_layout(lv_obj_t *keyboard, meshcore_keyboard_layout_t layout)
{
    keyboard_t *k = state(keyboard);
    if (k == NULL)
        return;
    k->layout = layout;
    k->upper = false;
    /* The letters of Options > Affichage, taken each time a keyboard opens. */
    lv_keyboard_set_map(keyboard, LV_KEYBOARD_MODE_USER_1, lower_map(), ctrl_letters);
    lv_keyboard_set_map(keyboard, LV_KEYBOARD_MODE_USER_2, upper_map(), ctrl_letters);
    lv_keyboard_set_mode(keyboard, layout == MESHCORE_KEYBOARD_HEX ? LV_KEYBOARD_MODE_USER_4 : LV_KEYBOARD_MODE_USER_1);
}

void meshcore_keyboard_set_letters(meshcore_layout_t layout)
{
    letters = (unsigned int)layout < MESHCORE_LAYOUT_COUNT ? layout : MESHCORE_LAYOUT_AZERTY;
}

meshcore_layout_t meshcore_keyboard_letters(void) { return letters; }
