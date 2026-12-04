#ifndef MESHCORE_WORKSPACE_H
#define MESHCORE_WORKSPACE_H
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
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
    uint16_t cards[4]; /* 0..1000, actual clipping progress */
    unsigned int card_count;
    uint8_t typed_characters;
    bool running;
    bool settled; /* Entrance complete; only cursor and status signal animate. */
    meshcore_link_state_t link; /* radio module state shown by the signal */
    uint16_t announce;          /* 0..1000 connection burst, 1000 when over */
    bool cursor_visible;
} meshcore_workspace_snapshot_t;
/* Radio module indicator: "AUCUN MODULE" (static), "CONNEXION EN COURS…"
 * (spinner), "MODULE CONNECTÉ" (burst, then permanent waves) or
 * "ERREUR MODULE" (static). Starts with no module. */
void meshcore_workspace_set_link(lv_obj_t *workspace, meshcore_link_state_t link);
/* Top-right line: "<node name> • MESHCORE", or "MESHCORE" when the name is
 * unknown (NULL, empty or invalid). */
void meshcore_workspace_set_identity(lv_obj_t *workspace, const char *name);
/* Home cards: frequency (MHz), spreading factor, coding rate and bandwidth
 * (kHz) of the radio configuration; NULL shows "—". Other pages ignore it. */
void meshcore_workspace_set_radio(lv_obj_t *workspace, const meshcore_radio_config_t *radio);
/* Messages cards: channels, unread direct messages and known room servers;
 * a negative value shows "—". Other pages ignore it. */
void meshcore_workspace_set_messages(lv_obj_t *workspace, int channels, int unread, int rooms);
/* Card texts, also used by tests: output holds at least 12 bytes. */
void meshcore_workspace_format_frequency(uint32_t hz, char output[12]);
void meshcore_workspace_format_bandwidth(uint32_t hz, char output[12]);
bool meshcore_workspace_snapshot(lv_obj_t *workspace, meshcore_workspace_snapshot_t *output);
#endif
