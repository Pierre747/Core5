#ifndef MESHCORE_SCANNER_H
#define MESHCORE_SCANNER_H
/* QR code scanner, over the Contacts workspace: a viewfinder for the Tab5
 * camera that reads the links of the MeshCore app (docs/qr_codes.md):
 *   meshcore://contact/add?name=..&public_key=..&type=..  → AJOUTER, sent to
 *       the radio as CMD_ADD_UPDATE_CONTACT (meshcore_model_request_contact);
 *   meshcore://channel/add?name=..&secret=..              → REJOINDRE, a
 *       channel slot (meshcore_model_request_channel).
 * The scanner never decodes images itself: the camera driver (Tab5: SC202CS
 * over MIPI-CSI, esp_video, app/meshcore_qr_reader) shows its pictures with
 * meshcore_scanner_show_frame() and hands it the decoded text through
 * meshcore_scanner_feed(). Without a camera the viewfinder says so; the
 * simulator presents demo codes with F3.
 *
 * A code that is not a MeshCore link ("Invalid QR code", 1.0.5: also a code
 * the camera read but refused, fed as ""), our own code or a full list is
 * said in place and the scanner keeps aiming. Nothing is added or joined
 * before the user confirms. After a confirmation the scanner waits
 * for the radio, shows a failure in place, and on success closes by itself.
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away.
 * meshcore_scanner_update() only reads the model. */
#include "lvgl/lvgl.h"
#include "app/meshcore_channel.h"
#include "app/meshcore_model.h"

typedef enum {
    MESHCORE_SCANNER_HIDDEN,
    MESHCORE_SCANNER_AIMING,  /* viewfinder, scan line moving */
    MESHCORE_SCANNER_FOUND,   /* a MeshCore link, waiting for the user */
    MESHCORE_SCANNER_SENDING, /* request sent, radio not done yet */
    MESHCORE_SCANNER_DONE     /* added; closes by itself */
} meshcore_scanner_phase_t;

/* Hidden at start; the handle is the scrim (child of workspace). */
lv_obj_t *meshcore_scanner_create(lv_obj_t *workspace, bool compact);
void meshcore_scanner_bind_model(lv_obj_t *scanner, meshcore_model_t *model);
void meshcore_scanner_open(lv_obj_t *scanner);
void meshcore_scanner_close(lv_obj_t *scanner);
void meshcore_scanner_update(lv_obj_t *scanner);
/* Text decoded by the camera. False when the scanner is not aiming (hidden,
 * or a code already found) or the text is not a usable MeshCore link. */
bool meshcore_scanner_feed(lv_obj_t *scanner, const char *text);
/* The scanner shown on screen, NULL if none (for the camera driver). */
lv_obj_t *meshcore_scanner_active(void);
/* Camera hooks (the Tab5 driver): start is called when a scanner is on
 * screen and aiming, stop when it no longer is (code found, closed). NULL
 * hooks: nothing to call. UI thread. */
void meshcore_scanner_set_camera(void (*start)(void), void (*stop)(void));
/* A picture for the viewfinder of the scanner on screen (centred, clipped
 * to it); the same descriptor may come again with new pixels: RGB565, rows
 * packed, data aligned on LV_DRAW_BUF_ALIGN (else LVGL would draw a cached
 * copy). NULL hides it. False when no scanner is aiming. UI thread. */
bool meshcore_scanner_show_frame(const lv_image_dsc_t *frame);
/* Line shown under the viewfinder while aiming, for every scanner; NULL
 * restores "camera missing". The camera driver or the simulator sets it. */
void meshcore_scanner_set_source_note(const char *note);

/* Small camera pictogram (body, lens, viewfinder bump) centred on cx, cy;
 * scale 1 is 16 × 12 px. Shared with the SCANNER button of Contacts. */
void meshcore_scanner_draw_camera(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t scale, uint32_t color,
                                  lv_opa_t opa);

typedef struct {
    meshcore_scanner_phase_t phase;
    meshcore_share_link_t link; /* the code found, kind NONE while aiming */
    bool known;                 /* contact already in the list (update) */
    char error[128];            /* message in place, "" if none */
    lv_obj_t *confirm, *cancel; /* AJOUTER / REJOINDRE and ANNULER, for tests */
} meshcore_scanner_snapshot_t;
bool meshcore_scanner_snapshot(lv_obj_t *scanner, meshcore_scanner_snapshot_t *output);
#endif
