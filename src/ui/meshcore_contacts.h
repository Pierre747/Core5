#ifndef MESHCORE_CONTACTS_H
#define MESHCORE_CONTACTS_H
/* Contacts screen, inside the Contacts workspace:
 * - in the header, between the title and the module state, two animated
 *   buttons (icon only on the compact layout):
 *     DISCOVER  zero-hop discovery request (MeshCore CONTROL packet): nodes in
 *               direct radio range reply; sonar rings while listening;
 *     ADVERTISE advert of this node: a tap sends it zero-hop (direct range,
 *               the protocol default), a long press offers flood (relayed by
 *               repeaters, more airtime); waves while on air;
 *   both flash once on success;
 * - the cards count CLIENTS, RÉPÉTEURS and ROOMS and filter the list (touch
 *   the selected card again to see every node, sensors included);
 * - DISCOVER is always usable: a tap during a discovery starts it over;
 * - in the body, a status strip for both actions, with two pills at its
 *   right end: SCANNER (camera icon: reads the QR code of a contact or a
 *   channel and adds it, see meshcore_scanner.h) and MON QR (QR code of this
 *   node, meshcore://contact/add, read by the MeshCore app); then the nodes
 *   heard, those that replied to the last discovery
 *   first. A node found by Discover is shown by type and key until its
 *   advert names it; a node auto-add left out reads NON AJOUTÉ.
 *
 * - 0.9.14: a search field over the list (name or key, any case); the list
 *   shows MESHCORE_CONTACTS_MAX_ROWS rows at most, the search finds the rest.
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away.
 * meshcore_contacts_update() only reads the model (a model listener may call
 * it); requests are written on user actions. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

#define MESHCORE_CONTACTS_MAX_ROWS 40U /* about 1.5 KB of LVGL memory a row */
#define MESHCORE_CONTACTS_QUERY_SIZE 33U

/* Returns the handle (child of the workspace body) or NULL on failure.
 * Everything is deleted with the workspace. */
lv_obj_t *meshcore_contacts_create(lv_obj_t *workspace);
/* Touching a client or a room in the list asks its owner to open that
 * conversation (added to the model when missing); repeaters and sensors open
 * their sheet (meshcore_node_sheet.h) here. */
typedef void (*meshcore_contacts_open_t)(size_t conversation, void *user_data);
void meshcore_contacts_set_open(lv_obj_t *contacts, meshcore_contacts_open_t open, void *user_data);
void meshcore_contacts_bind_model(lv_obj_t *contacts, meshcore_model_t *model);
void meshcore_contacts_update(lv_obj_t *contacts);
/* Closes the advert menu and the QR card (e.g. when leaving the tab). */
void meshcore_contacts_dismiss(lv_obj_t *contacts);
/* Opens a node as a tap on its row would (conversation or node sheet). */
bool meshcore_contacts_show_node(lv_obj_t *contacts, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);

typedef struct {
    size_t rows;            /* nodes listed */
    size_t matching;        /* nodes of the card and the search (rows: the first MAX_ROWS) */
    bool keyboard;          /* search keyboard shown */
    lv_obj_t *search;       /* search field, for tests */
    size_t in_range;        /* ... of which replied to the last discovery */
    bool advert_menu;       /* zero-hop / flood menu shown */
    bool animating;         /* a button animation is running */
    meshcore_node_type_t filter; /* MESHCORE_NODE_UNKNOWN: every node */
    bool share;                  /* QR code card of this node shown */
    char share_url[256];
    lv_obj_t *qr_button;         /* MON QR, for tests */
    lv_obj_t *scan_button;       /* SCANNER (camera icon), for tests */
    lv_obj_t *scanner;           /* its card, see meshcore_scanner.h */
    lv_obj_t *node_sheet;        /* sheet of a repeater or sensor */
    /* Sweep inside DISCOVER [0] and ADVERTISE [1], permille (0: none):
     * 90 % at the expected duration (3 s, 1 s), 100 % at 7 s at most,
     * completed as soon as the action ends; pink fade on failure. */
    uint16_t progress[2];
    bool progress_failed[2];
} meshcore_contacts_snapshot_t;
bool meshcore_contacts_snapshot(lv_obj_t *contacts, meshcore_contacts_snapshot_t *output);

/* Status lines under the buttons. */
#define MESHCORE_CONTACTS_TEXT_SIZE 96U
void meshcore_contacts_discovery_text(const meshcore_model_t *model, char output[MESHCORE_CONTACTS_TEXT_SIZE]);
void meshcore_contacts_advert_text(const meshcore_model_t *model, char output[MESHCORE_CONTACTS_TEXT_SIZE]);
#endif
