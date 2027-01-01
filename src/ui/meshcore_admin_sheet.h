#ifndef MESHCORE_ADMIN_SHEET_H
#define MESHCORE_ADMIN_SHEET_H
/* 1.2.0: remote administration of a repeater, opened from its node sheet
 * (ADMINISTRATION). Over the Contacts workspace:
 *  - login: the admin password (masked, eye), REMEMBER (encrypted per
 *    repeater, meshcore_admin_file.h) and CONNECT; a remembered password
 *    is filled in, FORGET drops it; one refused by the repeater is forgotten;
 *  - once logged in, one-touch commands: VERSION (ver), NEIGHBOURS
 *    (neighbors, shown with names, age and SNR), CLOCK (clock), SET CLOCK
 *    (clock sync), ADVERT (advert), RENAME (set name), TX POWER (set tx),
 *    ADVERT INTERVAL (set flood.advert.interval), REBOOT (reboot, two
 *    touches) and LOG OUT;
 *  - the CONSOLE: any command of the MeshCore repeater CLI, typed, with
 *    the last 16 commands and answers and RECALL of the earlier ones.
 * Commands go one at a time through the model (meshcore_model_admin_*).
 * UI thread only. The model is borrowed: bind NULL before it goes away. */
#include "lvgl/lvgl.h"
#include "app/meshcore_admin_file.h"
#include "app/meshcore_model.h"

/* Where passwords are remembered (the firmware: core5/admin.bin). Until
 * set, RAM only. Copied. */
void meshcore_admin_sheet_set_store(const meshcore_admin_store_t *store);

/* Hidden at start; the handle is the scrim (child of workspace). */
lv_obj_t *meshcore_admin_sheet_create(lv_obj_t *workspace, bool compact);
void meshcore_admin_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model);
/* False for a node the model does not know, or one without console. */
bool meshcore_admin_sheet_open(lv_obj_t *sheet, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
void meshcore_admin_sheet_close(lv_obj_t *sheet);
void meshcore_admin_sheet_update(lv_obj_t *sheet);

#define MESHCORE_ADMIN_QUICK 10 /* one-touch commands, REBOOT and LOG OUT last */
typedef struct {
    bool shown, logged_in, waiting, keyboard, remember, remembered;
    char title[96];
    char status[200];
    char error[200]; /* "" when none */
    char console[2600]; /* the lines shown: "> command\nanswer\n..." */
    lv_obj_t *password, *remember_button, *forget, *connect, *close;
    lv_obj_t *input, *send, *recall;
    lv_obj_t *quick[MESHCORE_ADMIN_QUICK]; /* VERSION, NEIGHBOURS, CLOCK, SET CLOCK, ADVERT, RENAME, TX, INTERVAL, REBOOT, LOG OUT */
} meshcore_admin_sheet_snapshot_t;
bool meshcore_admin_sheet_snapshot(lv_obj_t *sheet, meshcore_admin_sheet_snapshot_t *output);

/* An answer made readable (neighbours with names, age and SNR); else as
 * received. */
void meshcore_admin_reply_text(const meshcore_model_t *model, const char *command, const char *reply, char *output,
                               size_t size);
#endif
