#ifndef MESHCORE_WORKSPACE_H
#define MESHCORE_WORKSPACE_H
#include "lvgl/lvgl.h"
/* Parent-owned workspace; fixed-size animation state and one paused timer.
 * UI thread only. Object user_data is reserved. Delete the workspace or parent,
 * not its structural children. Body is a borrowed container for caller content. */
lv_obj_t *meshcore_workspace_create(lv_obj_t *parent, unsigned int page);
lv_obj_t *meshcore_workspace_body(lv_obj_t *workspace);
void meshcore_workspace_set_active(lv_obj_t *workspace, bool active);
void meshcore_workspace_replay(lv_obj_t *workspace);
void meshcore_workspace_set_radar(lv_obj_t *workspace, lv_obj_t *radar);
lv_obj_t *meshcore_workspace_radar(lv_obj_t *workspace);
typedef struct {
    uint32_t elapsed_ms;
    uint16_t cards[3]; /* 0..1000, actual clipping progress */
    uint8_t typed_characters;
    bool running;
    bool settled; /* Entrance complete; only cursor and status signal animate. */
    bool cursor_visible;
} meshcore_workspace_snapshot_t;
bool meshcore_workspace_snapshot(lv_obj_t *workspace, meshcore_workspace_snapshot_t *output);
#endif
