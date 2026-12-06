#ifndef MESHCORE_SETTINGS_H
#define MESHCORE_SETTINGS_H
/* Options screen, inside the Options workspace:
 * - IDENTITÉ DU NŒUD: the name of this node, as the others see it in its
 *   adverts. MODIFIER opens a small sheet (name field, CORE5 keyboard, 31
 *   bytes at most) whose ENREGISTRER sends CMD_SET_ADVERT_NAME through the
 *   model (meshcore_model_request_name). The sheet waits for the radio,
 *   shows a failure in place, closes on success; the row then offers
 *   ANNONCER, the new name being heard at the next advert only.
 * - Wi-Fi: link, Internet, networks (meshcore_wifi_settings.h).
 * - Carte: basemap, connection, cache, prefetch and zones
 *   (meshcore_map_settings.h).
 * - Réseau: radio settings still to come (placeholder).
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away.
 * meshcore_settings_update() only reads the model. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

/* Returns the handle (child of the workspace body) or NULL; everything is
 * deleted with the workspace. */
lv_obj_t *meshcore_settings_create(lv_obj_t *workspace);
void meshcore_settings_bind_model(lv_obj_t *settings, meshcore_model_t *model);
void meshcore_settings_update(lv_obj_t *settings);
/* Leaving the tab: closes the sheets and the keyboard. */
void meshcore_settings_dismiss(lv_obj_t *settings);
/* The Carte section (meshcore_map_settings.h). */
lv_obj_t *meshcore_settings_map(lv_obj_t *settings);
/* The Wi-Fi section (meshcore_wifi_settings.h). */
lv_obj_t *meshcore_settings_wifi(lv_obj_t *settings);

typedef struct {
    char name[MESHCORE_MODEL_NAME_SIZE]; /* shown in the row, "" if unknown */
    bool editing;                        /* name sheet shown */
    bool keyboard;
    bool waiting;                        /* request sent, radio not done yet */
    bool renamed;                        /* stored: ANNONCER offered */
    char error[128];                     /* failure in the sheet, "" if none */
    lv_obj_t *edit, *field, *save, *cancel, *advertise; /* for tests */
} meshcore_settings_snapshot_t;
bool meshcore_settings_snapshot(lv_obj_t *settings, meshcore_settings_snapshot_t *output);
#endif
