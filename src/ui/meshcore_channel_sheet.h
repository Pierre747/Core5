#ifndef MESHCORE_CHANNEL_SHEET_H
#define MESHCORE_CHANNEL_SHEET_H
/* "Ajouter un canal", over a Messages workspace: four ways, then a short
 * form when one is needed (see app/meshcore_channel.h for the keys):
 *   Public          the open channel, one touch (offered while missing);
 *   #hashtag        a name, its key derived from it, readable by anyone
 *                   who knows the name (said in the form);
 *   Rejoindre privé a name and the 32 hex digits of the key;
 *   Créer privé     a name, the key drawn here at random;
 *   Scanner         (first, camera icon) the owner's QR scanner, when offered.
 * The request goes to the model (meshcore_model_request_channel); the sheet
 * waits for the radio, shows a failure in place, and on success closes and
 * reports the new conversation to its owner, outside any model listener.
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away.
 * meshcore_channel_sheet_update() only reads the model. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

typedef enum {
    MESHCORE_CHANNEL_SHEET_CHOOSE,
    MESHCORE_CHANNEL_SHEET_HASHTAG,
    MESHCORE_CHANNEL_SHEET_JOIN_PRIVATE,
    MESHCORE_CHANNEL_SHEET_CREATE_PRIVATE
} meshcore_channel_sheet_step_t;

/* created_private: the key was drawn here and should be shared. */
typedef void (*meshcore_channel_sheet_done_t)(size_t conversation, bool created_private, void *user_data);

/* "Scanner un QR code", first of the choices: the sheet closes and calls
 * scan, which opens the owner's camera viewfinder (meshcore_scanner.h). */
typedef void (*meshcore_channel_sheet_scan_t)(void *user_data);

/* Hidden at start; the handle is the scrim (child of workspace). */
lv_obj_t *meshcore_channel_sheet_create(lv_obj_t *workspace, bool compact, meshcore_channel_sheet_done_t done,
                                        void *user_data);
/* Offers the scan choice (NULL: hidden, the default). */
void meshcore_channel_sheet_set_scan(lv_obj_t *sheet, meshcore_channel_sheet_scan_t scan, void *user_data);
void meshcore_channel_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model);
void meshcore_channel_sheet_open(lv_obj_t *sheet);
void meshcore_channel_sheet_close(lv_obj_t *sheet);
void meshcore_channel_sheet_update(lv_obj_t *sheet);

typedef struct {
    bool shown;
    meshcore_channel_sheet_step_t step;
    bool waiting;        /* request sent, radio not done yet */
    bool keyboard;
    bool public_offered; /* the Public choice is enabled */
    char error[96];      /* "" when none */
    lv_obj_t *scan_choice; /* "Scanner un QR code", NULL when not offered */
} meshcore_channel_sheet_snapshot_t;
bool meshcore_channel_sheet_snapshot(lv_obj_t *sheet, meshcore_channel_sheet_snapshot_t *output);
#endif
