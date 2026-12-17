#ifndef MESHCORE_SETUP_H
#define MESHCORE_SETUP_H
/* Set-up assistant (0.9.21): at the first start, five steps over every
 * screen, each one skippable, then never again (prefs setup_done).
 *   1. Language: English or a pack already on the storage; applied by a
 *      restart at the end.
 *   2. The MeshCore radio (0.9.35): how it is reached (automatic, a
 *      companion on the USB-A port, a companion over Bluetooth (0.9.36,
 *      searched and paired here), a Unit C6L on the Grove port), with what
 *      answers, live. Most users have a companion and no Unit C6L.
 *   3. Node name: sent to the radio (meshcore_model_request_name).
 *   4. Radio: a MeshCore preset for the region (meshcore_model_request_radio).
 *   5. PIN code, optional.
 * Steps 3 and 4 wait for the radio: without it, they say where to do it
 * later (Options) and NEXT goes on.
 *
 * UI thread only. One assistant at a time. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include <stdbool.h>

typedef enum { MESHCORE_SETUP_LANGUAGE, MESHCORE_SETUP_LINK, MESHCORE_SETUP_NAME, MESHCORE_SETUP_RADIO, MESHCORE_SETUP_PIN, MESHCORE_SETUP_STEPS } meshcore_setup_step_t;

/* Whether the assistant is still to go through (settings in force). */
bool meshcore_setup_needed(void);
/* Opens it on the top layer (model may be NULL); NULL when one is open or
 * on failure. It deletes itself at the end. */
lv_obj_t *meshcore_setup_open(meshcore_model_t *model, bool compact);
lv_obj_t *meshcore_setup_current(void);

typedef struct {
    meshcore_setup_step_t step;
    lv_obj_t *back, *next, *skip;
    lv_obj_t *languages[9]; /* English first, then the built-in packs and those on the storage; NULL past the end */
    lv_obj_t *links[4];     /* 0.9.35: by meshcore_radio_link_mode_t (auto, grove, usb, bluetooth);
                             * shown AUTOMATIC, USB, BLUETOOTH, C6L */
    lv_obj_t *ble;          /* 0.9.36: the Bluetooth panel, shown with BLUETOOTH COMPANION */
    lv_obj_t *name_field, *keyboard;
    lv_obj_t *presets;      /* the list (scrolls) */
    lv_obj_t *pin_set, *pin_pad;
    bool radio_ready;       /* the radio answered: name and radio can be set */
    bool restarting;        /* finished with another language: CORE5 restarts */
    char note[400];         /* the current step's note */
} meshcore_setup_snapshot_t;
bool meshcore_setup_snapshot(meshcore_setup_snapshot_t *out);
/* The preset button of index i (meshcore_radio_preset), NULL past the end. */
lv_obj_t *meshcore_setup_preset(size_t index);

#endif
