#ifndef MESHCORE_MESH_OPTIONS_H
#define MESHCORE_MESH_OPTIONS_H
/* MeshCore options of Options (0.8.0), each one an official companion
 * command or a Tab5 setting that drives one:
 * - Profil et annonces: automatic advert (every 1 to 24 h, flood), position
 *   in adverts (none / about 1 km / exact; meshcore_mesh_auto.h);
 * - Radio LoRa: size of the path identifiers (CMD_SET_PATH_HASH_MODE), radio
 *   survey (CMD_GET_STATS: noise floor, last RSSI and SNR, time on air),
 *   read every MESHCORE_MESH_OPTIONS_SURVEY_MS while the page is shown;
 * - Notifications: alert for a node heard for the first time.
 * The sections go into the columns given; the state is the caller's (no
 * allocation), it must outlive them. UI thread. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_MESH_OPTIONS_SURVEY_MS 5000U

typedef struct {
    meshcore_model_t *model; /* borrowed */
    bool compact;
    lv_obj_t *advert_less, *advert_value, *advert_more, *position[3], *position_note, *position_state;
    lv_obj_t *path[MESHCORE_PATH_HASH_MODES], *path_note, *path_state;
    lv_obj_t *survey, *noise, *signal, *air, *survey_state;
    lv_obj_t *alert;
    uint32_t survey_asked_ms;
    bool survey_asked;
} meshcore_mesh_options_t;

/* Sections in profile, radio and notifications. False on failure. */
bool meshcore_mesh_options_build(meshcore_mesh_options_t *options, lv_obj_t *profile, lv_obj_t *radio,
                                  lv_obj_t *notifications, bool compact);
void meshcore_mesh_options_bind_model(meshcore_mesh_options_t *options, meshcore_model_t *model);
/* Texts and states from the model and the settings. */
void meshcore_mesh_options_update(meshcore_mesh_options_t *options);
/* Called about once a second: the radio survey while it is shown. */
void meshcore_mesh_options_tick(meshcore_mesh_options_t *options, uint32_t now_ms);
/* "toutes les 6 h", "désactivée". */
void meshcore_mesh_options_advert_text(unsigned int minutes, char *out, size_t size);
#endif
