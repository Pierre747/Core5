#ifndef MESHCORE_BLE_LINK_H
#define MESHCORE_BLE_LINK_H
/* 0.9.36: MeshCore companions over Bluetooth (BLE).
 *
 * Every MeshCore companion firmware for Bluetooth, whatever the board (nRF52,
 * ESP32…), offers the same GATT service, the Nordic UART Service:
 *   service 6E400001-B5A3-F393-E0A9-E50E24DCCA9E,
 *   RX 6E400002-… (CORE5 writes), TX 6E400003-… (the radio notifies),
 * and the same companion protocol as over USB, one frame per write or
 * notification, without the serial header ('<' / '>' and two length bytes).
 * Pairing asks a PIN: fixed (123456 by default) on boards without a screen,
 * shown on the screen of the others. One app at a time: a companion talking
 * to a phone does not answer the Tab5.
 *
 * What is common to the firmware (Bluetooth stack: the ESP32-C6 of the
 * Tab5 through ESP-Hosted, firmware/main/tab5_ble_radio.c) and the Options:
 * - the frames, from the serial form the companion code writes to the BLE
 *   form and back, so the companion code stays the same on every port;
 * - what an advertisement says (name, the service), which devices are
 *   companions;
 * - the state the firmware publishes and the requests the Options make.
 * Pure C, no I/O, LVGL thread for publish / request. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_BLE_NAME_SIZE 32
#define MESHCORE_BLE_ADDRESS_SIZE 18 /* "AA:BB:CC:DD:EE:FF" */
#define MESHCORE_BLE_FOUND_MAX 8
#define MESHCORE_BLE_OTHERS_MAX 6 /* 0.9.37: named devices that do not say they are companions */
#define MESHCORE_BLE_FRAME_MAX 176U /* MAX_FRAME_SIZE of the companion firmware */
#define MESHCORE_BLE_DEFAULT_PIN 123456U
#define MESHCORE_BLE_SCAN_MS 8000U

typedef enum {
    MESHCORE_BLE_UNAVAILABLE, /* no Bluetooth (simulator, ESP32-C6 not answering, stack not started) */
    MESHCORE_BLE_IDLE,        /* ready, nothing going on */
    MESHCORE_BLE_SCANNING,
    MESHCORE_BLE_CONNECTING,  /* to the chosen companion */
    MESHCORE_BLE_PAIRING,     /* the PIN is being checked */
    MESHCORE_BLE_READY,       /* connected, the companion protocol runs on it */
    MESHCORE_BLE_STATES
} meshcore_ble_state_t;

typedef enum {
    MESHCORE_BLE_FAIL_NONE,
    MESHCORE_BLE_FAIL_PIN,        /* pairing refused: wrong PIN */
    MESHCORE_BLE_FAIL_NO_ANSWER,  /* out of reach, off, or busy with a phone */
    MESHCORE_BLE_FAIL_NOT_MESHCORE, /* connected, but no MeshCore companion service */
    MESHCORE_BLE_FAIL_LOST,       /* the link dropped */
    MESHCORE_BLE_FAIL_NO_STACK,   /* the Bluetooth of the ESP32-C6 did not start */
} meshcore_ble_fail_t;

typedef struct {
    char name[MESHCORE_BLE_NAME_SIZE];
    char address[MESHCORE_BLE_ADDRESS_SIZE];
    uint8_t type; /* 0 public, 1 random (as NimBLE's ble_addr_t) */
    int8_t rssi;
} meshcore_ble_found_t;

typedef struct {
    bool available;
    meshcore_ble_state_t state;
    meshcore_ble_fail_t fail; /* the last one, until something else happens */
    meshcore_ble_found_t found[MESHCORE_BLE_FOUND_MAX];
    size_t found_count;
    /* 0.9.37: other devices with a name seen by the last search (a companion
     * whose advertisement says nothing can still be tried: the connection
     * checks its service), how many searches ended since the start, and
     * whether Bluetooth is still starting. */
    meshcore_ble_found_t others[MESHCORE_BLE_OTHERS_MAX];
    size_t others_count;
    uint16_t searches;
    bool starting;
    bool has_peer_rssi; /* 0.9.41: the signal of the companion connected, read every few seconds */
    int8_t peer_rssi;
    char peer_name[MESHCORE_BLE_NAME_SIZE];       /* the companion connected or being connected */
    char peer_address[MESHCORE_BLE_ADDRESS_SIZE];
} meshcore_ble_status_t;

/* Set by the firmware, read by the Options (NULL: unavailable). */
void meshcore_ble_publish(const meshcore_ble_status_t *status);
const meshcore_ble_status_t *meshcore_ble_status(void);

/* Requests from the Options, taken by the firmware. */
typedef enum {
    MESHCORE_BLE_ASK_NONE,
    MESHCORE_BLE_ASK_SCAN,
    MESHCORE_BLE_ASK_CONNECT,
    MESHCORE_BLE_ASK_FORGET,
    MESHCORE_BLE_ASK_CANCEL, /* 0.9.38: stop a search, connection or pairing under way */
} meshcore_ble_ask_t;
typedef struct {
    meshcore_ble_ask_t ask;
    meshcore_ble_found_t device; /* CONNECT */
    uint32_t pin;                /* CONNECT: 0..999999 */
} meshcore_ble_request_t;
void meshcore_ble_request_scan(void);
void meshcore_ble_request_connect(const meshcore_ble_found_t *device, uint32_t pin);
void meshcore_ble_request_forget(void);
/* 0.9.40: forget that companion (its keys), not the one used now. */
void meshcore_ble_request_forget_address(const char *address, unsigned int type);
void meshcore_ble_request_cancel(void);
/* The latest request, once (a newer one replaces an older not yet taken). */
bool meshcore_ble_take_request(meshcore_ble_request_t *out);

/* An advertisement (AD structures): its name (complete or short, printable,
 * "" if none) and whether it lists the companion service. False when the
 * data is malformed (what was read before stays). */
bool meshcore_ble_adv_parse(const uint8_t *data, size_t length, char *name, size_t name_size, bool *nus);
/* A MeshCore companion: the service is advertised, or the name says so
 * (MeshCore names its companions "MeshCore-…"; the service may only be in
 * the scan answer). */
bool meshcore_ble_is_companion(bool nus, const char *name);

/* 0.9.37: one advertisement seen during a search, kept in the status: a
 * companion in found[], another named device in others[] (moved to found[]
 * once its scan answer shows the service). What it was: */
typedef enum {
    MESHCORE_BLE_SEEN_IGNORED,   /* no name, not a companion, or no room left */
    MESHCORE_BLE_SEEN_KNOWN,     /* seen before in this search (name or signal updated) */
    MESHCORE_BLE_SEEN_COMPANION, /* a new companion */
    MESHCORE_BLE_SEEN_OTHER,     /* a new other device */
} meshcore_ble_seen_t;
meshcore_ble_seen_t meshcore_ble_seen(meshcore_ble_status_t *st, const char *address, uint8_t type, const char *name,
                                      bool nus, int8_t rssi);

/* Addresses: NimBLE keeps the six bytes least significant first; the text
 * is the usual "AA:BB:CC:DD:EE:FF", most significant first. */
void meshcore_ble_address_text(const uint8_t value[6], char out[MESHCORE_BLE_ADDRESS_SIZE]);
bool meshcore_ble_address_parse(const char *text, uint8_t value[6]);

/* Host to radio: the serial frames the companion code writes ('<', length
 * low, length high, payload) cut into payloads, one per BLE write. Bytes
 * may come in pieces; garbage between frames is skipped. */
typedef struct {
    uint8_t state;
    uint16_t want, got;
    uint8_t frame[MESHCORE_BLE_FRAME_MAX];
} meshcore_ble_unframer_t;
typedef void (*meshcore_ble_payload_cb)(const uint8_t *payload, size_t length, void *user);
void meshcore_ble_unframer_reset(meshcore_ble_unframer_t *u);
/* Feeds bytes; calls cb for each whole payload; returns how many came. */
size_t meshcore_ble_unframe(meshcore_ble_unframer_t *u, const uint8_t *data, size_t length, meshcore_ble_payload_cb cb,
                            void *user);
/* Radio to host: a notification put back in the serial form ('>', length,
 * payload) the companion code reads; the bytes written, 0 if it does not
 * fit or is empty or too long. */
size_t meshcore_ble_frame(const uint8_t *payload, size_t length, uint8_t *out, size_t size);

/* What to tell the user, translated ("" for nothing to say). */
const char *meshcore_ble_fail_text(meshcore_ble_fail_t fail);
#endif
