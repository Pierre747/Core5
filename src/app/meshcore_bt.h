#ifndef MESHCORE_BT_H
#define MESHCORE_BT_H
/* Bluetooth of CORE5 (Options > Système > Bluetooth): a keyboard and a
 * mouse (BLE HID), found by a search, paired, then reconnected. No LVGL.
 *
 * The state machine is the same everywhere; what finds and pairs devices
 * differs:
 * - simulator and tests: a built-in simulation (meshcore_bt_init(...,
 *   true)): a few pretend devices answer a search, pairing takes a moment,
 *   a speaker is refused (not a keyboard or a mouse);
 * - Tab5: the BLE host of the ESP32-C6 through esp_hosted (to write and
 *   validate on the hardware), calling meshcore_bt_found(),
 *   meshcore_bt_pair_result() and meshcore_bt_lost().
 * Single thread (UI). Addresses are not secrets; pairing keys stay in the
 * Bluetooth stack, never here. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_BT_NAME_SIZE 32
#define MESHCORE_BT_ADDRESS_SIZE 18 /* "AA:BB:CC:DD:EE:FF" */
#define MESHCORE_BT_MAX_FOUND 8
#define MESHCORE_BT_MAX_PAIRED 4
#define MESHCORE_BT_SCAN_MS 4000U
#define MESHCORE_BT_PAIR_MS 1200U

typedef enum { MESHCORE_BT_KEYBOARD = 0, MESHCORE_BT_MOUSE, MESHCORE_BT_OTHER } meshcore_bt_kind_t;
typedef enum {
    MESHCORE_BT_SEEN = 0,     /* found by the search, not paired */
    MESHCORE_BT_PAIRING,
    MESHCORE_BT_CONNECTED,
    MESHCORE_BT_AWAY,         /* paired, not connected now */
    MESHCORE_BT_REFUSED,      /* pairing failed or not a keyboard or a mouse */
} meshcore_bt_state_t;

typedef struct {
    char name[MESHCORE_BT_NAME_SIZE];
    char address[MESHCORE_BT_ADDRESS_SIZE];
    meshcore_bt_kind_t kind;
    int rssi;
    meshcore_bt_state_t state;
} meshcore_bt_device_t;

typedef struct {
    bool enabled, scanning, simulated;
    uint32_t scan_until, pair_due, sim_next, sim_reconnect;
    unsigned int sim_shown;
    char pairing[MESHCORE_BT_ADDRESS_SIZE]; /* "" none */
    meshcore_bt_device_t found[MESHCORE_BT_MAX_FOUND];
    size_t found_count;
    meshcore_bt_device_t paired[MESHCORE_BT_MAX_PAIRED];
    size_t paired_count;
    char message[96]; /* last result in plain words, "" none */
} meshcore_bt_t;

void meshcore_bt_init(meshcore_bt_t *bt, bool simulated);
/* Off: search stopped, devices disconnected (paired ones kept). */
void meshcore_bt_set_enabled(meshcore_bt_t *bt, bool enabled, uint32_t now_ms);
/* A search of MESHCORE_BT_SCAN_MS; the found list starts empty. False when
 * off. */
bool meshcore_bt_scan(meshcore_bt_t *bt, uint32_t now_ms);
/* Pairs found[index]: keyboards and mice only, one at a time, at most
 * MESHCORE_BT_MAX_PAIRED. */
bool meshcore_bt_pair(meshcore_bt_t *bt, size_t found_index, uint32_t now_ms);
/* Forgets paired[index]. */
bool meshcore_bt_forget(meshcore_bt_t *bt, size_t paired_index);
/* Time passes: search end, pairing result, simulated devices. True when
 * something changed. */
bool meshcore_bt_advance(meshcore_bt_t *bt, uint32_t now_ms);

/* Backend side (Tab5): a device answered the search / a pairing ended /
 * a paired device went away or came back. */
bool meshcore_bt_found(meshcore_bt_t *bt, const char *name, const char *address, meshcore_bt_kind_t kind, int rssi);
bool meshcore_bt_pair_result(meshcore_bt_t *bt, const char *address, bool paired);
bool meshcore_bt_set_connected(meshcore_bt_t *bt, const char *address, bool connected);

/* Connected keyboards / mice. */
unsigned int meshcore_bt_connected(const meshcore_bt_t *bt, meshcore_bt_kind_t kind);
/* "Clavier", "Souris", "Autre appareil"; "connecté", "appairage…", ... */
const char *meshcore_bt_kind_name(meshcore_bt_kind_t kind);
const char *meshcore_bt_state_name(meshcore_bt_state_t state);
#endif
