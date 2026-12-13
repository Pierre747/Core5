#ifndef MESHCORE_WIFI_SETTINGS_H
#define MESHCORE_WIFI_SETTINGS_H
/* Options > Wi-Fi: a section of the Options screen (state of the link and of
 * Internet, on/off switch, RÉSEAUX) and its sheet:
 * - switch, RECHERCHER, networks of the last scan strongest first (signal
 *   bars, "sécurisé" or "ouvert", "connu", "connecté");
 * - touching a secured network not remembered opens the password editor
 *   (masked field, AFFICHER, CORE5 keyboard); remembered and open networks
 *   are joined at once; DÉCONNECTER; OUBLIER for remembered networks;
 * - where passwords are kept (RAM in the simulator, forgotten when it
 *   closes; encrypted NVS on the Tab5).
 * Works on meshcore_connectivity_wifi(); without it the section says the
 * Wi-Fi is unavailable. UI thread. */
#include "lvgl/lvgl.h"

lv_obj_t *meshcore_wifi_settings_create(lv_obj_t *column, lv_obj_t *workspace);
void meshcore_wifi_settings_update(lv_obj_t *section);
bool meshcore_wifi_settings_open(lv_obj_t *section);
void meshcore_wifi_settings_dismiss(lv_obj_t *section);

#define MESHCORE_WIFI_SETTINGS_ROWS 16
typedef struct {
    bool open, editor_open;
    char summary[160], status[160], editor_title[64], editor_status[128], store_note[200];
    unsigned int rows, known_rows;
    lv_obj_t *networks_button, *section_switch, *sheet_switch, *close, *scan, *disconnect;
    lv_obj_t *row[MESHCORE_WIFI_SETTINGS_ROWS], *forget[MESHCORE_WIFI_SETTINGS_ROWS];
    char row_ssid[MESHCORE_WIFI_SETTINGS_ROWS][33], row_text[MESHCORE_WIFI_SETTINGS_ROWS][96];
    lv_obj_t *field, *editor_reveal, *editor_connect, *editor_cancel, *keyboard, *editor, *sheet;
} meshcore_wifi_settings_snapshot_t;
bool meshcore_wifi_settings_snapshot(lv_obj_t *section, meshcore_wifi_settings_snapshot_t *output);
#endif
