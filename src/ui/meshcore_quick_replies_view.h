#ifndef MESHCORE_QUICK_REPLIES_VIEW_H
#define MESHCORE_QUICK_REPLIES_VIEW_H
/* Options › Keyboard and language › Quick replies (0.9.44): the sentences
 * offered by the button beside the message field. A touch on one changes it; ↑ moves it
 * up, the bin removes it; ADD (10 at most); EXAMPLES puts the examples back
 * (CONFIRM). Kept with or without a microSD. */
#include "lvgl/lvgl.h"
#include "app/meshcore_quick_replies.h"
#include <stdbool.h>

/* The section in column; prompts open over workspace. NULL on failure. */
lv_obj_t *meshcore_quick_replies_view_create(lv_obj_t *column, lv_obj_t *workspace, bool compact);
/* Rebuilds when the list changed elsewhere (a backup restored). */
void meshcore_quick_replies_view_update(lv_obj_t *view);

typedef struct {
    unsigned int rows;
    lv_obj_t *text[MESHCORE_QUICK_REPLIES_MAX], *up[MESHCORE_QUICK_REPLIES_MAX], *remove[MESHCORE_QUICK_REPLIES_MAX];
    lv_obj_t *add, *examples;
} meshcore_quick_replies_view_snapshot_t;
bool meshcore_quick_replies_view_snapshot(lv_obj_t *view, meshcore_quick_replies_view_snapshot_t *out);
#endif
