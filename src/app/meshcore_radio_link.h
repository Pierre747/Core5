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
#include <stdint.h>

typedef enum {
    MESHCORE_RADIO_LINK_AUTO,
    MESHCORE_RADIO_LINK_GROVE,
    MESHCORE_RADIO_LINK_USB,
    MESHCORE_RADIO_LINK_BLUETOOTH, /* 0.9.36 */
    MESHCORE_RADIO_LINK_MODES
} meshcore_radio_link_mode_t;

typedef enum {
    MESHCORE_RADIO_PORT_NONE, /* nothing to talk to (USB only, nothing plugged in) */
    MESHCORE_RADIO_PORT_GROVE,
    MESHCORE_RADIO_PORT_USB,
    MESHCORE_RADIO_PORT_BLE /* 0.9.36: a companion paired over Bluetooth (meshcore_ble_link.h) */
} meshcore_radio_port_t;

#define MESHCORE_RADIO_LINK_DEVICE_SIZE 48

/* 0.9.31: what is wrong with the device on the USB-A port, if anything,
 * so the user who plugs in any board is told (a banner and the Options),
 * without reading the README. */
typedef enum {
    MESHCORE_USB_FINE,          /* nothing plugged in, a radio answers, or too soon to say */
    MESHCORE_USB_NOT_SERIAL,    /* a device that is no serial port (keyboard, memory stick, hub…) */
    MESHCORE_USB_BRIDGE,        /* a board behind a USB-to-serial chip CORE5 has no driver for (PL2303; 0.9.35) */
    MESHCORE_USB_NO_COMPANION,  /* a serial port that does not answer as a MeshCore companion */
} meshcore_usb_problem_t;

#define MESHCORE_USB_NOT_SERIAL_MS 3000U /* plugged in, still not opened: no serial port */
#define MESHCORE_USB_ANSWER_MS 15000U    /* opened, five tries of the companion without an answer */
#define MESHCORE_USB_BRIDGE_MS 7000U     /* the same for a USB-to-serial chip: two tries */

typedef struct {
    bool unopened;        /* a device is plugged in and could not be opened as a serial port */
    uint32_t unopened_ms; /* for how long */
    bool open;            /* a serial port is open */
    uint16_t vid;         /* its USB vendor ID */
    bool answered;        /* the companion protocol answered on it since it was opened */
    uint32_t open_ms;     /* for how long it is open */
    bool not_used;        /* 0.9.37: the Bluetooth or Grove mode: the USB-A port only powers a board */
} meshcore_usb_seen_t;

meshcore_usb_problem_t meshcore_radio_link_usb_problem(const meshcore_usb_seen_t *seen);
/* What to tell the user about a problem, translated ("" for none); ids is
 * the device's "VID:PID". */
void meshcore_radio_link_problem_text(meshcore_usb_problem_t problem, const char *ids, char *out, size_t size);
/* 0.9.35: a USB-to-serial chip without a driver in CORE5 (Prolific). */
bool meshcore_radio_link_bridge_vid(uint16_t vid);

typedef struct {
    bool available;   /* this build has the two ports (the Tab5; not the simulator) */
    meshcore_radio_port_t port; /* the port the companion protocol runs on */
    bool usb_present; /* a USB serial device is plugged into the USB-A port */
    bool ready;       /* the radio answered on that port */
    bool grove_also;  /* 0.9.28: USB in use and a radio still answers on the Grove port */
    meshcore_usb_problem_t usb_problem; /* 0.9.31 */
    meshcore_radio_link_mode_t mode;    /* 0.9.35: the user's choice (auto, Grove, USB) */
    char usb_ids[16]; /* "10c4:ea60" of the device the problem is about */
    char device[MESHCORE_RADIO_LINK_DEVICE_SIZE]; /* what answered, e.g. "Heltec T096" */
    uint16_t battery_mv; /* 0.9.40: the radio's battery as it tells, 0 unknown */
} meshcore_radio_link_status_t;

/* "auto", "grove", "usb", "bluetooth" (prefs.txt). */
const char *meshcore_radio_link_mode_name(meshcore_radio_link_mode_t mode);
bool meshcore_radio_link_mode_parse(const char *text, meshcore_radio_link_mode_t *out);
/* The port to use for a mode, with or without a USB device plugged in and
 * a Bluetooth companion connected (0.9.36). Automatic: USB, then
 * Bluetooth, then the Grove port. */
meshcore_radio_port_t meshcore_radio_link_choose(meshcore_radio_link_mode_t mode, bool usb_present, bool ble_present);

/* 0.9.28: a radio left on the Grove port while the USB one is used. It
 * stays on (powered by the Tab5), keeps its own MeshCore identity and is
 * no longer followed. Every MESHCORE_GROVE_WATCH_EVERY_MS the firmware
 * sends it CMD_GET_DEVICE_TIME (nothing goes on the air) and feeds what
 * comes back. 0.9.29: only the exact answer counts ('>' 5 0, RESP_CODE_CURR_TIME
 * 9, four bytes of time) within MESHCORE_GROVE_WATCH_ANSWER_MS of the
 * question: with nothing plugged in, the open Grove line picks up noise, and
 * '>' + any sensible length came by chance now and then (Pierre, 14/12).
 * Pure C, no I/O. */
#define MESHCORE_GROVE_WATCH_EVERY_MS 10000U
#define MESHCORE_GROVE_WATCH_GONE_MS 25000U /* two questions unanswered, and a margin */
#define MESHCORE_GROVE_WATCH_ANSWER_MS 2000U

typedef struct {
    bool on, heard, asked;
    uint32_t asked_at, heard_at;
    uint8_t state;       /* bytes of the expected answer matched so far (0..7) */
    uint8_t length_low;  /* unused since 0.9.29 */
} meshcore_grove_watch_t;

/* Starts watching; heard_now when the radio of the Grove port was just in
 * use (it is there until it stops answering). */
void meshcore_grove_watch_start(meshcore_grove_watch_t *w, uint32_t now, bool heard_now);
void meshcore_grove_watch_stop(meshcore_grove_watch_t *w);
/* The question to write on the Grove port now ('<' 1 0 5), or 0 when it is
 * not time. out holds at least 4 bytes. */
size_t meshcore_grove_watch_poll(meshcore_grove_watch_t *w, uint32_t now, uint8_t *out, size_t size);
void meshcore_grove_watch_feed(meshcore_grove_watch_t *w, const uint8_t *data, size_t length, uint32_t now);
bool meshcore_grove_watch_present(const meshcore_grove_watch_t *w, uint32_t now);

/* Set by the firmware, read by the Options. */
void meshcore_radio_link_publish(const meshcore_radio_link_status_t *status);

/* 0.9.40: a Li-ion battery level from its voltage (rest curve, rough):
 * 0..100, or -1 when the voltage is no battery's (USB power, none). */
int meshcore_radio_link_battery_percent(uint16_t mv);
/* "3.92 V (about 75 %)", or "4.71 V" without a level; "" when unknown. */
void meshcore_radio_link_battery_text(uint16_t mv, char *out, size_t size);

/* 0.9.40: the Bluetooth icon of the top bar: none when Bluetooth is not
 * used (another mode, or automatic with no companion paired), READY when
 * the companion answers over Bluetooth, WAIT while it connects, reconnects
 * or is lost. */
typedef enum { MESHCORE_BLE_ICON_NONE, MESHCORE_BLE_ICON_READY, MESHCORE_BLE_ICON_WAIT } meshcore_ble_icon_t;
meshcore_ble_icon_t meshcore_radio_link_ble_icon(const meshcore_radio_link_status_t *link, bool paired);

/* 0.9.40: the banners "companion lost" (once the radio was ready over
 * Bluetooth and stays down MESHCORE_BLE_LOST_MS) and "back" (ready again
 * after "lost" was told). Leaving the Bluetooth mode resets it, silently. */
#define MESHCORE_BLE_LOST_MS 4000U
typedef struct {
    bool ready_once, down, told;
    uint32_t down_at;
} meshcore_ble_watch_t;
typedef enum { MESHCORE_BLE_WATCH_NONE, MESHCORE_BLE_WATCH_LOST, MESHCORE_BLE_WATCH_BACK } meshcore_ble_watch_event_t;
meshcore_ble_watch_event_t meshcore_ble_watch(meshcore_ble_watch_t *w, uint32_t now, bool ready_on_ble, bool wanted);
const meshcore_radio_link_status_t *meshcore_radio_link_status(void);
#endif
