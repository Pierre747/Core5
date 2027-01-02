#ifndef MESHCORE_NODE_SHEET_H
#define MESHCORE_NODE_SHEET_H
/* Node sheet, over the Contacts workspace, for the nodes one does not talk
 * to: repeaters and sensors (clients and rooms open their conversation).
 * It shows what is known (type, key, signal, last heard, advertised position
 * and battery) and asks the node itself:
 *   repeater → DEMANDER LE STATUT (CMD_SEND_STATUS_REQ): battery, uptime,
 *              airtime, packets received and sent, noise floor;
 *   sensor   → DEMANDER LES MESURES (CMD_SEND_TELEMETRY_REQ): temperature,
 *              humidity, pressure, voltage, as reported.
 * The answer comes through the model (meshcore_model_request_status); the
 * sheet waits, shows a failure in place, and keeps the last answer.
 * A node the radio does not keep (auto-add off for its type) gets
 * AJOUTER AUX CONTACTS (0.8.2); a contact gets the favourite mark.
 * 0.9.14: the route the radio keeps to the node among the facts, and
 * TRACE-ROUTE (CMD_SEND_TRACE_PATH): each repeater on the way there and
 * back, by name when the model knows it, with the SNR it heard.
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

/* Hidden at start; the handle is the scrim (child of workspace). */
lv_obj_t *meshcore_node_sheet_create(lv_obj_t *workspace, bool compact);
void meshcore_node_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model);
/* False for a node the model does not know. */
bool meshcore_node_sheet_open(lv_obj_t *sheet, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
void meshcore_node_sheet_close(lv_obj_t *sheet);
void meshcore_node_sheet_update(lv_obj_t *sheet);

typedef struct {
    bool shown, waiting, answered;
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    char title[MESHCORE_MODEL_NAME_SIZE + 24];
    char facts[384];   /* what is known, one line per fact */
    char answer[256];  /* status or measures, "" before an answer */
    char error[96];    /* "" when none */
    lv_obj_t *request, *close, *favourite; /* for tests */
    bool add_contact; /* the favourite button is AJOUTER AUX CONTACTS (node not kept by the radio) */
    bool adding;      /* that request awaits the radio */
    char status[160]; /* the line under the facts, error or not */
    lv_obj_t *trace;  /* TRACE-ROUTE, for tests */
    lv_obj_t *on_map; /* 0.9.41: the route on the map, NULL when hidden */
    lv_obj_t *rename; /* 0.9.44: RENAME (a name kept by CORE5 only) */
    bool tracing;     /* trace-route sent, answer awaited */
    char route[512];  /* last trace of this node, "" before one */
    char details[1024]; /* 0.9.49: what its inquiry and adverts taught, "" when nothing */
    lv_obj_t *admin;       /* 1.2.0: ADMINISTRATION (repeaters), NULL when hidden */
    lv_obj_t *admin_sheet; /* its sheet (meshcore_admin_sheet.h) */
    lv_obj_t *point;       /* 1.2.1: POINT THE ANTENNA (repeaters), NULL when hidden */
    lv_obj_t *point_sheet; /* its sheet (meshcore_pointing_sheet.h), made at the first use */
} meshcore_node_sheet_snapshot_t;
bool meshcore_node_sheet_snapshot(lv_obj_t *sheet, meshcore_node_sheet_snapshot_t *output);

/* Text of a trace-route, lines separated by '\n' ("" for NULL). */
void meshcore_node_trace_text(const meshcore_model_t *model, const meshcore_trace_t *trace, char *output, size_t size);
/* Why a trace-route failed, in the interface language (0.9.44: shared with
 * the message info). */
const char *meshcore_node_trace_failure_text(meshcore_trace_failure_t failure);
/* Text of an answer, lines separated by '\n' (also used by tests). */
void meshcore_node_status_text(const meshcore_node_status_t *status, char *output, size_t size);
/* 0.9.49: what was learned of a repeater, room or sensor (owner, firmware,
 * clock, last advert, guest login, status, neighbours), lines separated by
 * '\n'; now_epoch the wall clock (0: unknown, ages left out). */
void meshcore_node_details_text(const meshcore_model_t *model, const meshcore_node_details_t *details,
                                uint32_t now_epoch, char *output, size_t size);
#endif
