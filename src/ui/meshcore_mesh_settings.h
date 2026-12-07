#ifndef MESHCORE_MESH_SETTINGS_H
#define MESHCORE_MESH_SETTINGS_H
/* Options > Système, the MeshCore radio:
 * - Radio LoRa: frequency, bandwidth, spreading factor, coding rate and
 *   transmit power. MODIFIER opens an editor (frequency field, CORE5
 *   keyboard, chips and steppers, an EU/UK preset); APPLIQUER asks
 *   CONFIRMER, then sends CMD_SET_RADIO_PARAMS and CMD_SET_RADIO_TX_POWER
 *   through the model and waits for the radio.
 * - Contacts: automatic addition of the nodes heard (TOUS, CHOISIS by type,
 *   AUCUN; hop limit; replace the oldest when full), sent to the radio
 *   (CMD_SET_OTHER_PARAMS, CMD_SET_AUTOADD_CONFIG); removal of the contacts
 *   not heard for 7, 30 or 90 days (CMD_REMOVE_CONTACT), those of a
 *   conversation kept.
 * The model is borrowed: bind NULL before it goes away. UI thread only. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

/* Holder in column, editor over workspace; NULL on failure. */
lv_obj_t *meshcore_mesh_settings_create(lv_obj_t *column, lv_obj_t *workspace, bool compact);
void meshcore_mesh_settings_bind_model(lv_obj_t *mesh, meshcore_model_t *model);
void meshcore_mesh_settings_update(lv_obj_t *mesh);
void meshcore_mesh_settings_dismiss(lv_obj_t *mesh);

typedef struct {
    char radio[128], radio_status[160], purge_count[160], purge_status[160];
    lv_obj_t *edit, *mode[3], *types[4], *hops_less, *hops_more, *overwrite, *age[3], *purge;
    char hops[24];
    bool editor_open, waiting;
    lv_obj_t *editor, *field, *preset, *bandwidth[5], *sf_less, *sf_more, *cr_less, *cr_more, *power_less, *power_more,
        *apply, *cancel, *keyboard;
    char edited[96], editor_status[200];
} meshcore_mesh_settings_snapshot_t;
bool meshcore_mesh_settings_snapshot(lv_obj_t *mesh, meshcore_mesh_settings_snapshot_t *out);
#endif
