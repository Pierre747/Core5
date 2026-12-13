#ifndef MESHCORE_OVERLAY_H
#define MESHCORE_OVERLAY_H
/* Sheets, menus and editors shown over a page ("overlays"), whatever the
 * module. Each one tells this registry when it is shown and hidden; the
 * registry gives the same behaviour everywhere:
 * - a page change closes the overlays of the pages left
 *   (meshcore_overlay_close_outside, from the navigation);
 * - Escape in the simulator, and later a back gesture on the Tab5, closes
 *   the topmost one (meshcore_overlay_escape);
 * - a press outside it (on its scrim) closes it (meshcore_overlay_request_close);
 * - when closing would lose typed text (a key, a password, a name), a
 *   confirmation "Abandonner la saisie ?" is asked first;
 * - after closing, the keyboard focus goes back to the button that opened
 *   it, never left on a hidden field.
 * Roots are the full-size objects (scrim, editor) of each overlay, children
 * of a page workspace. A deleted root leaves the registry by itself.
 * LVGL thread only; at most MESHCORE_OVERLAY_MAX open at once. */
#include "lvgl/lvgl.h"

#define MESHCORE_OVERLAY_MAX 16

typedef struct {
    /* Hides the overlay (the module's own close path, which ends with
     * meshcore_overlay_hidden). Required. */
    void (*close)(void *user);
    /* True when closing now would lose what was typed. Optional. */
    bool (*unsaved)(void *user);
} meshcore_overlay_ops_t;

/* Records root as the topmost overlay (again if already open). ops must
 * outlive it (static). The pressed object, if any, is kept as the opener. */
bool meshcore_overlay_shown(lv_obj_t *root, const meshcore_overlay_ops_t *ops, void *user);
/* Forgets root (call when it is hidden); its confirmation goes too, and
 * the focus returns to its opener if the focus was inside it. */
void meshcore_overlay_hidden(lv_obj_t *root);
/* Close asked by the user (scrim pressed, Escape): closes root, or first
 * asks when typed text would be lost. True when it is closed now. */
bool meshcore_overlay_request_close(lv_obj_t *root);
/* Escape: closes the confirmation if one is shown, else asks the topmost
 * overlay to close. False when nothing was open. */
bool meshcore_overlay_escape(void);
/* Closes, without asking, every overlay not inside keep (NULL: all). */
void meshcore_overlay_close_outside(lv_obj_t *keep);
/* First overlay not inside keep (NULL: any) whose typed text would be lost. */
lv_obj_t *meshcore_overlay_unsaved_outside(lv_obj_t *keep);
/* Asks over root "Abandonner la saisie ?": CONTINUER keeps everything,
 * ABANDONNER calls discard(user) (NULL: closes root). False if root is not
 * an open overlay or the card cannot be built. */
bool meshcore_overlay_confirm(lv_obj_t *root, void (*discard)(void *user), void *user);

/* For tests and checks. */
size_t meshcore_overlay_count(void);
lv_obj_t *meshcore_overlay_top(void);
bool meshcore_overlay_is_open(lv_obj_t *root);
/* The confirmation shown, if any, and its two buttons. */
lv_obj_t *meshcore_overlay_confirmation(lv_obj_t **keep, lv_obj_t **discard);

#endif
