#ifndef MESHCORE_NOTIFY_H
#define MESHCORE_NOTIFY_H
/* "New message" banner, shown over every screen (on the display's top
 * layer) when a conversation receives a message: conversation name, sender
 * and the start of the text, for MESHCORE_NOTIFY_SHOW_MS. Tapping it opens
 * the conversation. Nothing is shown for messages already there when the
 * model is bound (history, start-up), nor for a conversation the user is
 * reading. No animation (Tab5). UI thread.
 * Since 0.8.0 also "new contact": a node heard for the first time
 * (Options > Notifications > Alerte nouveau contact); tapping it opens the
 * node. Neither banner shows with Ne pas déranger. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_NOTIFY_SHOW_MS 5000U

typedef struct {
    /* Opens a conversation (tap on the banner). */
    void (*open)(void *user, size_t conversation);
    /* True while this conversation is on screen: no banner for it. May be NULL. */
    bool (*reading)(void *user, size_t conversation);
    void *user;
    /* Opens a node (tap on a new-contact banner). May be NULL. */
    void (*open_node)(void *user, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
    /* Opens Options > À propos (tap on a new-version banner, 0.9.0). May be NULL. */
    void (*open_update)(void *user);
    /* Opens Options > Radio LoRa (tap on a two-radios banner, 0.9.28). May be NULL. */
    void (*open_radio)(void *user);
} meshcore_notify_ops_t;

/* The banner lives on layer (normally lv_display_get_layer_top()); hidden at
 * first. ops is copied. NULL on allocation failure. Delete it with
 * lv_obj_delete(). */
lv_obj_t *meshcore_notify_create(lv_obj_t *layer, const meshcore_notify_ops_t *ops);
/* Borrowed; messages already in it are taken as seen. NULL unbinds and hides. */
void meshcore_notify_bind_model(lv_obj_t *notify, const meshcore_model_t *model);
/* After a model change: shows the banner when messages came in. */
void meshcore_notify_update(lv_obj_t *notify);
void meshcore_notify_hide(lv_obj_t *notify);
/* "Nouvelle version disponible" (automatic check, 0.9.0): over anything but
 * a message banner, with its sound; nothing in Ne pas déranger. */
/* False when not shown (Ne pas déranger, a message or the radio warning on
 * screen): the navigation tries again (0.9.29). */
bool meshcore_notify_show_update(lv_obj_t *notify, const char *version, bool beta);
/* 0.9.28, a safety warning: two radios plugged in (USB in use, a radio
 * still answers on the Grove port). Over any other banner and in Ne pas
 * déranger too (silent there); stays MESHCORE_NOTIFY_WARN_MS. usb names
 * the radio in use (may be ""). */
#define MESHCORE_NOTIFY_WARN_MS 15000U
void meshcore_notify_show_radio(lv_obj_t *notify, const char *usb, bool bluetooth);
/* 0.9.31: "Hardware not compatible with CORE5", for a device on the USB-A
 * port that cannot work (meshcore_usb_problem_t); shown and tapped as the
 * two-radios warning (Options > Radio LoRa). */
void meshcore_notify_show_hardware(lv_obj_t *notify, int problem, const char *ids);
/* 0.9.40: the Bluetooth companion lost (back false) or back; a touch opens
 * Options > LoRa radio. */
void meshcore_notify_show_ble(lv_obj_t *notify, bool back, const char *name);
/* 0.9.31: a note from the system (the safe start): shown as the warnings,
 * a tap only closes it. */
void meshcore_notify_show_system(lv_obj_t *notify, const char *title, const char *text);
/* 1.1.1 (issue #9): the same, without its sound. After a brown-out the
 * supply is weak: the speaker's current peak could make it drop again. */
void meshcore_notify_show_system_silent(lv_obj_t *notify, const char *title, const char *text);

typedef struct {
    bool visible;
    bool contact;          /* a new-contact banner (else messages) */
    bool update;           /* a new-version banner */
    bool radio;            /* a two-radios warning (0.9.28) */
    size_t conversation;   /* of the newest message shown */
    unsigned int count;    /* messages announced by this banner */
    char title[96], text[192];
} meshcore_notify_snapshot_t;
bool meshcore_notify_snapshot(lv_obj_t *notify, meshcore_notify_snapshot_t *out);
#endif
