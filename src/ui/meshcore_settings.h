#ifndef MESHCORE_SETTINGS_H
#define MESHCORE_SETTINGS_H
/* Options screen (0.7.0), the whole Options workspace (no header, no cards):
 * - the landing: a row of quick settings (Wi-Fi, GPS, Vision nocturne, Ne
 *   pas déranger, Hors ligne), each a switch showing its state, over twelve
 *   category tiles (icon, name, a line of state) coloured by family: the
 *   mesh (violet), place and links (cyan), the device (grey);
 * - a tile opens its category's page: ‹ OPTIONS, the title and what it
 *   holds, then its sections in a scrolling column.
 * The categories and their sections:
 * - Profil et annonces: the node's name (MODIFIER opens a sheet: field,
 *   CORE5 keyboard, 31 bytes; ENREGISTRER sends CMD_SET_ADVERT_NAME through
 *   the model, waits for the radio, shows a failure in place; ANNONCER
 *   afterwards), its public key prefix;
 * - Radio LoRa, Contacts (meshcore_mesh_settings.h);
 * - Notifications: Ne pas déranger (no new-message banner);
 * - Position et carte: GPS and fixed position, the map (meshcore_map_settings.h);
 * - Wi-Fi (meshcore_wifi_settings.h); Bluetooth is built but hidden until
 *   the Tab5 has a Bluetooth driver;
 * - Date et heure, Écran et verrouillage, Clavier et langue
 *   (meshcore_device_settings.h: its sections spread over these pages; Son
 *   hidden until the Tab5 has an audio driver);
 * - Stockage et sauvegardes: backups, microSD data, a danger zone with the
 *   reset; Diagnostic: memory and uptime, logs;
 * - Mise à jour et à propos: the version (the update check is hidden until
 *   updates over the Internet exist).
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away.
 * meshcore_settings_update() only reads the model. */
#include "lvgl/lvgl.h"
#include "meshcore_mesh_options.h"
#include "app/meshcore_model.h"

typedef enum {
    MESHCORE_OPTIONS_PROFILE = 0,
    MESHCORE_OPTIONS_RADIO,
    MESHCORE_OPTIONS_CONTACTS,
    MESHCORE_OPTIONS_NOTIFICATIONS,
    MESHCORE_OPTIONS_POSITION,
    MESHCORE_OPTIONS_NETWORK,
    MESHCORE_OPTIONS_CLOCK,
    MESHCORE_OPTIONS_STORAGE,
    MESHCORE_OPTIONS_SCREEN,
    MESHCORE_OPTIONS_KEYBOARD,
    MESHCORE_OPTIONS_DIAGNOSTIC,
    MESHCORE_OPTIONS_ABOUT,
    MESHCORE_OPTIONS_CATEGORIES
} meshcore_options_category_t;

typedef enum {
    MESHCORE_QUICK_WIFI = 0,
    MESHCORE_QUICK_GPS,
    MESHCORE_QUICK_NIGHT,
    MESHCORE_QUICK_DND,
    MESHCORE_QUICK_OFFLINE,
    MESHCORE_QUICK_COUNT
} meshcore_quick_t;

/* Returns the handle (child of the workspace body) or NULL; everything is
 * deleted with the workspace. */
lv_obj_t *meshcore_settings_create(lv_obj_t *workspace);
void meshcore_settings_bind_model(lv_obj_t *settings, meshcore_model_t *model);
void meshcore_settings_update(lv_obj_t *settings);
/* Closes the sheets and the keyboard (the page stays). */
void meshcore_settings_dismiss(lv_obj_t *settings);
/* Leaving the tab (0.8.2): the sheets close and Options is back on its
 * tiles, so coming back starts from the overview, not the last page. */
void meshcore_settings_leave(lv_obj_t *settings);
/* Opens a category's page, or the tiles for -1 (‹ OPTIONS). False for
 * anything else. */
bool meshcore_settings_open(lv_obj_t *settings, int category);
/* The category shown, -1 for the tiles. */
int meshcore_settings_opened(lv_obj_t *settings);
typedef enum {
    MESHCORE_SETTINGS_DISPLAY = 0,
    MESHCORE_SETTINGS_MESH,
    MESHCORE_SETTINGS_BLUETOOTH,
    MESHCORE_SETTINGS_GPS,
    MESHCORE_SETTINGS_TOOLS,
    MESHCORE_SETTINGS_UPDATE,
} meshcore_settings_part_t;
/* Holders of the parts, for their snapshots (tests). Their sections may sit
 * in other categories' pages. */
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
    int open;                            /* category shown, -1 tiles */
    lv_obj_t *landing, *page, *back, *dnd;
    /* 0.9.8 */
    lv_obj_t *dnd_schedule, *dnd_from_less, *dnd_from_more, *dnd_to_less, *dnd_to_more, *dnd_from, *dnd_to, *dnd_note;
    lv_obj_t *battery; /* meshcore_battery_view */
    lv_obj_t *memory;  /* meshcore_memory_view (0.9.15) */
    lv_obj_t *storage; /* meshcore_storage_view, first in Storage (0.9.19) */
    lv_obj_t *quick_replies; /* 0.9.44: meshcore_quick_replies_view, in Keyboard and language */
    lv_obj_t *tiles[MESHCORE_OPTIONS_CATEGORIES], *columns[MESHCORE_OPTIONS_CATEGORIES];
    lv_obj_t *quick[MESHCORE_QUICK_COUNT];
    bool quick_on[MESHCORE_QUICK_COUNT];
    char tile_name[MESHCORE_OPTIONS_CATEGORIES][40], tile_state[MESHCORE_OPTIONS_CATEGORIES][80];
    char quick_state[MESHCORE_QUICK_COUNT][48], page_title[48];
} meshcore_settings_snapshot_t;
/* The MeshCore options sections (0.8.0), for tests. */
const meshcore_mesh_options_t *meshcore_settings_mesh_options(lv_obj_t *settings);
bool meshcore_settings_snapshot(lv_obj_t *settings, meshcore_settings_snapshot_t *output);
#endif
