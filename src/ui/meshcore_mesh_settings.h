#ifndef MESHCORE_MESH_SETTINGS_H
#define MESHCORE_MESH_SETTINGS_H
/* Options > Système, the MeshCore radio:
 * - Radio LoRa: frequency, bandwidth, spreading factor, coding rate and
 *   transmit power. MODIFIER opens the list of MeshCore's presets
 *   (app/meshcore_radio_presets.h), the one in use marked, and the power
 *   stepper; APPLIQUER asks CONFIRMER, then sends CMD_SET_RADIO_PARAMS and
 *   CMD_SET_RADIO_TX_POWER through the model and waits for the radio.
 * - Contacts: automatic addition of the nodes heard (TOUS, CHOISIS by type,
 *   AUCUN; hop limit; replace the oldest when full), sent to the radio
 *   (CMD_SET_OTHER_PARAMS, CMD_SET_AUTOADD_CONFIG); removal of the contacts
 *   not heard for 7, 30 or 90 days (CMD_REMOVE_CONTACT), those of a
 *   conversation kept.
 * The model is borrowed: bind NULL before it goes away. UI thread only. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

#define MESHCORE_MESH_PRESETS_MAX 40 /* rows of the preset list */

/* Holder in column, editor over workspace; NULL on failure. */
lv_obj_t *meshcore_mesh_settings_create(lv_obj_t *column, lv_obj_t *workspace, bool compact);
void meshcore_mesh_settings_bind_model(lv_obj_t *mesh, meshcore_model_t *model);
void meshcore_mesh_settings_update(lv_obj_t *mesh);
/* 0.9.35: the line saying how the radio is reached, or what to plug in
 * (also shown by the set-up assistant). */
void meshcore_mesh_settings_link_text(char *line, size_t size);
void meshcore_mesh_settings_dismiss(lv_obj_t *mesh);

typedef struct {
    char radio[128], radio_status[160], purge_count[160], purge_status[160];
    lv_obj_t *link[4];     /* 0.9.26: AUTOMATIC, GROVE, USB; 0.9.36: BLUETOOTH */
    lv_obj_t *ble;         /* 0.9.36: the Bluetooth panel (meshcore_ble_panel.h), shown in BLUETOOTH */
    char link_status[400];
    lv_obj_t *edit, *mode[3], *types[4], *hops_less, *hops_more, *overwrite, *age[3], *purge;
    char hops[24];
    bool editor_open, waiting;
    lv_obj_t *editor, *list, *current, *presets[MESHCORE_MESH_PRESETS_MAX], *power_less, *power_more, *apply, *cancel;
    size_t preset_count;
    int choice;                          /* preset chosen, -1 none */
    char edited[96], editor_status[200]; /* edited: "869,618|62,5|SF8|4/8|22" */
} meshcore_mesh_settings_snapshot_t;
bool meshcore_mesh_settings_snapshot(lv_obj_t *mesh, meshcore_mesh_settings_snapshot_t *out);
#endif
