#ifndef MESHCORE_MESSAGE_INFO_H
#define MESHCORE_MESSAGE_INFO_H
/* 0.9.44: a message's Info (long press on a message, then Info), whatever
 * the conversation (DM, room or channel) and whichever way it went.
 * Received: who sent it, when (its clock) and when it arrived, the route
 * (heard directly, through N repeaters, or along a direct route), the
 * signal (SNR, RSSI), how many copies the radio heard and the repeaters
 * each came through, from the sender to here. Sent: its state and the
 * relays heard back. Then PATH ON THE MAP, and TRACE-ROUTE to the sender
 * when it is a known node (the answer shown in the sheet).
 *
 * The details come from the radio while the message arrives (meshcore_
 * companion, receive log): a message read back from the history has only
 * its sender and times. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include "app/meshcore_path.h"
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_MESSAGE_INFO_TEXT 160U
#define MESHCORE_MESSAGE_INFO_WAY 420U

typedef struct {
    bool received; /* else sent from here */
    char from[MESHCORE_MESSAGE_INFO_TEXT];
    char sent[MESHCORE_MESSAGE_INFO_TEXT];     /* "" when unknown */
    char arrived[MESHCORE_MESSAGE_INFO_TEXT];  /* received only */
    char status[MESHCORE_MESSAGE_INFO_TEXT];   /* sent only: its state line */
    char route[MESHCORE_MESSAGE_INFO_TEXT];
    char signal[MESHCORE_MESSAGE_INFO_TEXT];   /* "" when unknown */
    char heard[MESHCORE_MESSAGE_INFO_TEXT];    /* copies (received) or relays (sent), "" when none */
    size_t ways;                               /* distinct paths kept */
    char way[MESHCORE_MODEL_RELAY_PATHS][MESHCORE_MESSAGE_INFO_WAY];
    char note[MESHCORE_MESSAGE_INFO_TEXT * 2]; /* why something is missing, "" when nothing is */
    bool can_map;                              /* a path to put on the map */
    bool can_trace;                            /* the sender is a known node */
    uint8_t trace_key[MESHCORE_MODEL_KEY_PREFIX];
} meshcore_message_info_t;

/* Fills out for message id; false when it is not there any more. */
bool meshcore_message_info_describe(const meshcore_model_t *model, uint32_t id, meshcore_message_info_t *out);
/* Path number way of message id, as meshcore_map_show_path takes it:
 * received, from here back towards the sender (who ends it when placed);
 * sent, from here to the repeater heard. False when there is none. */
bool meshcore_message_info_path(const meshcore_model_t *model, uint32_t id, size_t way, meshcore_path_t *out);

/* The sheet, over parent (a conversation's area), closed by its scrim, ✕,
 * CLOSE or Escape. Kept up to date while open (copies still arriving, the
 * trace-route's answer). */
lv_obj_t *meshcore_message_info_open(lv_obj_t *parent, meshcore_model_t *model, uint32_t id);

typedef struct {
    bool shown;
    uint32_t id;
    lv_obj_t *map, *trace, *close; /* buttons (map and trace may be hidden) */
    const char *trace_text;        /* the trace-route line: sent, answer or failure; "" before */
    const meshcore_message_info_t *info;
} meshcore_message_info_snapshot_t;
bool meshcore_message_info_snapshot(lv_obj_t *sheet, meshcore_message_info_snapshot_t *out);
lv_obj_t *meshcore_message_info_current(void); /* the open sheet, or NULL */
#endif
