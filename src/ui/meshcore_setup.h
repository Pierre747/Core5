#ifndef MESHCORE_SETUP_H
#define MESHCORE_SETUP_H
/* Set-up assistant (0.9.21, redone in 0.9.41): at the first start, over
 * every screen, then never again (prefs setup_done). Each screen has SKIP
 * (on to the next, nothing sent) and SKIP ALL (closes it), BACK from the
 * second one:
 *   1. Language and clock (24 h or 12 h). The language applies by a
 *      restart at the end, only when it changed.
 *   2. The MeshCore radio (0.9.35): automatic, a companion on the USB-A
 *      port, a companion over Bluetooth (searched and paired here), a
 *      Unit C6L on the Grove port, with what answers, live.
 *   3. Wi-Fi (optional): the networks found, a password when needed.
 *   4. Time zone: only without Wi-Fi (with it, the zone follows the
 *      approximate position); automatic or one of the list.
 *   5. The node: its name and the radio settings of the region, sent to
 *      the radio (they wait for it: without it, they say where to do it).
 *   6. PIN code, optional.
 *   7. Ready: what was chosen, one line per screen; touching a line goes
 *      back to its screen. START closes (or restarts for a new language).
 *
 * UI thread only. One assistant at a time. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include <stdbool.h>

typedef enum {
    MESHCORE_SETUP_LANGUAGE,
    MESHCORE_SETUP_LINK,
    MESHCORE_SETUP_WIFI,
    MESHCORE_SETUP_ZONE,
    MESHCORE_SETUP_NAME, /* name and radio settings */
    MESHCORE_SETUP_PIN,
    MESHCORE_SETUP_READY,
    MESHCORE_SETUP_STEPS
} meshcore_setup_step_t;

/* Whether the assistant is still to go through (settings in force). */
bool meshcore_setup_needed(void);
/* Opens it on the top layer (model may be NULL); NULL when one is open or
 * on failure. It deletes itself at the end. */
lv_obj_t *meshcore_setup_open(meshcore_model_t *model, bool compact);
lv_obj_t *meshcore_setup_current(void);

#define MESHCORE_SETUP_SUMMARY 6 /* the lines of Ready: language to PIN (zone or Wi-Fi share none) */
#define MESHCORE_SETUP_ZONES 12

typedef struct {
    meshcore_setup_step_t step;
    lv_obj_t *back, *next, *skip, *skip_all;
    lv_obj_t *languages[9]; /* English first, then the built-in packs and those on the storage; NULL past the end */
    lv_obj_t *clock[2];     /* 0.9.41: 24 H, 12 H */
    lv_obj_t *links[4];     /* 0.9.35: by meshcore_radio_link_mode_t (auto, grove, usb, bluetooth);
                             * shown AUTOMATIC, USB, BLUETOOTH, C6L */
    lv_obj_t *ble;          /* 0.9.36: the Bluetooth panel, shown with BLUETOOTH COMPANION */
    /* 0.9.41: Wi-Fi */
    bool wifi_available, wifi_online;
    lv_obj_t *wifi_scan, *wifi_rows[16]; /* rows shown, strongest first; NULL past the end */
    char wifi_row_text[16][96];
    lv_obj_t *wifi_password, *wifi_connect; /* shown for a secured network not remembered */
    /* 0.9.41: time zone */
    lv_obj_t *zone_auto, *zones[MESHCORE_SETUP_ZONES];
    lv_obj_t *name_field, *keyboard;
    lv_obj_t *presets;      /* the list (scrolls) */
    lv_obj_t *pin_set, *pin_pad;
    /* 0.9.41: Ready */
    lv_obj_t *summary[MESHCORE_SETUP_SUMMARY];
    char summary_text[MESHCORE_SETUP_SUMMARY][160];
    meshcore_setup_step_t summary_step[MESHCORE_SETUP_SUMMARY];
    unsigned int counter_at, counter_of; /* "Step 2 of 6"; 0 on Ready */
    bool radio_ready;       /* the radio answered: name and radio can be set */
    bool restarting;        /* finished with another language: CORE5 restarts */
    char note[400];         /* the current step's note */
} meshcore_setup_snapshot_t;
bool meshcore_setup_snapshot(meshcore_setup_snapshot_t *out);
/* The preset button of index i (meshcore_radio_preset), NULL past the end. */
lv_obj_t *meshcore_setup_preset(size_t index);

#endif
