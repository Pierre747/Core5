#ifndef TAB5_BLE_RADIO_H
#define TAB5_BLE_RADIO_H
/* 0.9.36: a MeshCore companion over Bluetooth (BLE).
 *
 * The Tab5 has no Bluetooth of its own: the radio is the ESP32-C6's, the
 * one that already gives the Wi-Fi, reached as HCI over ESP-Hosted (SDIO).
 * The Bluetooth host (NimBLE) runs on the ESP32-P4, central only, one link,
 * its memory in the PSRAM; the pairing keys go to the NVS.
 *
 * Started only when needed (a search, the Bluetooth mode, or a companion
 * paired), once the ESP32-C6 answers. The companion protocol is the same as
 * on the other ports: what the radio notifies is put back in the serial
 * form ('>' and the length) for the companion code, what it writes ('<' and
 * the length) is cut into one GATT write per frame (meshcore_ble_link.h).
 *
 * Driven from the LVGL thread (tab5_ble_radio_poll, read, write); the
 * NimBLE host task only fills buffers and the state under a lock. */
#include "app/meshcore_ble_link.h"
#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Once per tick of the radio link: takes the Options' requests, keeps the
 * paired companion (address "" none) connected while wanted, publishes the
 * state (meshcore_ble_publish). c6_ready: the ESP32-C6 answers. Returns true
 * once a new companion was paired (its address and name in *paired), for
 * the settings. */
bool tab5_ble_radio_poll(uint32_t now_ms, bool c6_ready, bool wanted, const char *address, unsigned int type,
                         const char *name, meshcore_ble_found_t *paired, bool *forget);
/* The companion is connected and its service subscribed. */
bool tab5_ble_radio_present(void);
/* Bytes received since the last call, serial form, without waiting. */
size_t tab5_ble_radio_read(uint8_t *out, size_t max);
/* Serial frames from the companion code: queued, sent one GATT write each. */
size_t tab5_ble_radio_write(const uint8_t *data, size_t length);
void tab5_ble_radio_flush(void);
#endif
