#ifndef MESHCORE_RADIO_LINK_H
#define MESHCORE_RADIO_LINK_H
/* 0.9.26: how CORE5 reaches its MeshCore radio module.
 *
 * Two ports carry the same companion protocol (frames '<' / '>'):
 *  - the Grove port: the M5Stack Unit C6L, 115 200 bauds (since 0.4);
 *  - the USB-A port: a MeshCore companion with its USB firmware, seen as a
 *    USB CDC-ACM serial port (tested with the Heltec Mesh Node T096).
 *
 * The user picks automatic (USB when a companion is plugged in there, else
 * Grove), Grove only or USB only (prefs: radio_link). The firmware tells
 * which port is in use and what answered; the Options show it. Pure C,
 * used from the LVGL thread only. */
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    MESHCORE_RADIO_LINK_AUTO,
    MESHCORE_RADIO_LINK_GROVE,
    MESHCORE_RADIO_LINK_USB,
    MESHCORE_RADIO_LINK_MODES
} meshcore_radio_link_mode_t;

typedef enum {
    MESHCORE_RADIO_PORT_NONE, /* nothing to talk to (USB only, nothing plugged in) */
    MESHCORE_RADIO_PORT_GROVE,
    MESHCORE_RADIO_PORT_USB
} meshcore_radio_port_t;

#define MESHCORE_RADIO_LINK_DEVICE_SIZE 48

typedef struct {
    bool available;   /* this build has the two ports (the Tab5; not the simulator) */
    meshcore_radio_port_t port; /* the port the companion protocol runs on */
    bool usb_present; /* a USB serial device is plugged into the USB-A port */
    bool ready;       /* the radio answered on that port */
    char device[MESHCORE_RADIO_LINK_DEVICE_SIZE]; /* what answered, e.g. "Heltec T096" */
} meshcore_radio_link_status_t;

/* "auto", "grove", "usb" (prefs.txt). */
const char *meshcore_radio_link_mode_name(meshcore_radio_link_mode_t mode);
bool meshcore_radio_link_mode_parse(const char *text, meshcore_radio_link_mode_t *out);
/* The port to use for a mode, with or without a USB device plugged in. */
meshcore_radio_port_t meshcore_radio_link_choose(meshcore_radio_link_mode_t mode, bool usb_present);

/* Set by the firmware, read by the Options. */
void meshcore_radio_link_publish(const meshcore_radio_link_status_t *status);
const meshcore_radio_link_status_t *meshcore_radio_link_status(void);
#endif
