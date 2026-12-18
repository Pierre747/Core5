#ifndef MESHCORE_BOOT_SCREEN_H
#define MESHCORE_BOOT_SCREEN_H
/* Start-up screen (0.9.19): the CORE5 mark, the version, then one line per
 * step of the start (screen, storage, speaker, keys, Wi-Fi, screens, history,
 * GPS, LoRa radio), each with its state and a short detail. Before 0.9.19 the
 * light came on only once the screens were built, about 6 s after power-on:
 * a black screen that looked dead.
 *
 * Meant for lv_layer_top() so the screens can be built underneath; it takes
 * the touches until it goes. The firmware calls lv_refr_now() after each
 * change (the start runs in the LVGL task, nothing else draws meanwhile).
 * No timed animation (docs/CONTRAINTES_TAB5.md); since 0.9.42 a ring around
 * the mark fills as the steps finish. LVGL thread. */
#include "lvgl/lvgl.h"
#include <stdbool.h>

#define MESHCORE_BOOT_MAX_STEPS 10U
#define MESHCORE_BOOT_TEXT_SIZE 96U

typedef enum {
    MESHCORE_BOOT_WAITING, /* not reached yet: grey */
    MESHCORE_BOOT_RUNNING, /* under way: violet */
    MESHCORE_BOOT_DONE,    /* ok: green */
    MESHCORE_BOOT_WARNING, /* went on without it (no card, no speaker...): amber */
    MESHCORE_BOOT_STATE_COUNT
} meshcore_boot_state_t;

/* Full-size screen in parent; version shown under the mark ("0.9.19").
 * NULL on failure. */
lv_obj_t *meshcore_boot_screen_create(lv_obj_t *parent, bool compact, const char *version);
/* A new step (WAITING, no detail); its index, or -1 when full or on error.
 * name is copied. */
int meshcore_boot_screen_add(lv_obj_t *boot, const char *name);
/* State and detail (NULL: none) of a step; false for an unknown one. */
bool meshcore_boot_screen_set(lv_obj_t *boot, int step, meshcore_boot_state_t state, const char *detail);

typedef struct {
    unsigned int steps;
    meshcore_boot_state_t state[MESHCORE_BOOT_MAX_STEPS];
    char name[MESHCORE_BOOT_MAX_STEPS][MESHCORE_BOOT_TEXT_SIZE];
    char detail[MESHCORE_BOOT_MAX_STEPS][MESHCORE_BOOT_TEXT_SIZE];
    char version[MESHCORE_BOOT_TEXT_SIZE];
    lv_obj_t *mark, *list;           /* the drawn mark, the column of steps */
    lv_obj_t *row[MESHCORE_BOOT_MAX_STEPS];
} meshcore_boot_screen_snapshot_t;
bool meshcore_boot_screen_snapshot(lv_obj_t *boot, meshcore_boot_screen_snapshot_t *out);

/* 0.9.42: the ring around the mark fills as the steps finish (done or gone
 * on without): 0..1000. */
unsigned int meshcore_boot_screen_progress(lv_obj_t *boot);
/* 0.9.42: the closing screen (restart: update, language, RESTART): the mark
 * with its ring full, CORE5 and the line given; no steps. Drawn once, then
 * the backlight fades out (firmware). NULL on failure. */
lv_obj_t *meshcore_boot_screen_farewell(lv_obj_t *parent, bool compact, const char *line);

#endif
