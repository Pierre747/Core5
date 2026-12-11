#ifndef MESHCORE_SETTINGS_H
#define MESHCORE_SETTINGS_H
/* Options screen, inside the Options workspace (no cards): one scrolling
 * list of three families, each in its own frame with a title strip, one
 * after the other; the band over the list names the family being read:
 * - AFFICHAGE ET VERROUILLAGE: theme, sound, keyboard, language, clock,
 *   backlight, sleep and lock (meshcore_device_settings.h);
 * - SYSTÈME: Profil Mesh (below), radio LoRa and contacts
 *   (meshcore_mesh_settings.h), Wi-Fi, Bluetooth, GPS and fixed position,
 *   map, tools, backups and logs;
 * - MISE À JOUR: version and checks.
 * - PROFIL MESH: the name of this node, as the others see it in its
 *   adverts. MODIFIER opens a small sheet (name field, CORE5 keyboard, 31
 *   bytes at most) whose ENREGISTRER sends CMD_SET_ADVERT_NAME through the
 *   model (meshcore_model_request_name). The sheet waits for the radio,
 *   shows a failure in place, closes on success; the row then offers
 *   ANNONCER, the new name being heard at the next advert only.
 *   Its public key prefix is shown under it.
 * - Wi-Fi: link, Internet, networks (meshcore_wifi_settings.h).
 * - Carte: basemap, connection, cache, prefetch and zones
 *   (meshcore_map_settings.h).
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
/* Scrolls to family 0 (Affichage et verrouillage), 1 (Système) or 2 (Mise à
 * jour): its title at the top of the list, as far as the list goes. */
bool meshcore_settings_show_family(lv_obj_t *settings, unsigned int index);
typedef enum {
    MESHCORE_SETTINGS_DISPLAY = 0,
    MESHCORE_SETTINGS_MESH,
    MESHCORE_SETTINGS_BLUETOOTH,
    MESHCORE_SETTINGS_GPS,
    MESHCORE_SETTINGS_TOOLS,
    MESHCORE_SETTINGS_UPDATE,
} meshcore_settings_part_t;
/* Holders of the parts, for their snapshots (tests). */
lv_obj_t *meshcore_settings_part(lv_obj_t *settings, meshcore_settings_part_t part);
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
    unsigned int family;                                 /* being read (named by the band) */
    lv_obj_t *families[3];
    lv_obj_t *band;                                      /* over the list: where you are */
    char band_title[48], band_summary[96];
} meshcore_settings_snapshot_t;
bool meshcore_settings_snapshot(lv_obj_t *settings, meshcore_settings_snapshot_t *output);
#endif
