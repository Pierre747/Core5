#ifndef TAB5_USB_RADIO_H
#define TAB5_USB_RADIO_H
/* 0.9.26: a MeshCore companion on the Tab5's USB-A port.
 *
 * The port is a USB host (ESP32-P4 USB OTG): a companion running the
 * MeshCore firmware for USB (tested: Heltec Mesh Node T096, nRF52840) shows
 * up as a CDC-ACM serial port. This module powers the port, opens the first
 * CDC-ACM device it sees, keeps what it sends in a buffer the LVGL thread
 * reads without waiting, and writes the companion frames to it.
 *
 * USB-to-serial chips without CDC-ACM (CH340, CP2102: most ESP32 boards
 * with a separate USB chip) are not opened: they need vendor drivers. */
#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Powers the USB-A port and starts the USB host, once. */
esp_err_t tab5_usb_radio_start(void);
bool tab5_usb_radio_started(void);
/* A CDC-ACM device is open. */
bool tab5_usb_radio_present(void);
/* Bytes received since the last call, without waiting. */
size_t tab5_usb_radio_read(uint8_t *out, size_t max);
/* 0.9.52: after a failed USB transfer, when the companion stopped answering:
 * closes and opens the board again. False when there was no failure. */
bool tab5_usb_radio_recover(void);
/* Sends bytes (waits at most 200 ms); the number sent. */
size_t tab5_usb_radio_write(const uint8_t *data, size_t length);
/* Drops what was received (on a change of port). */
void tab5_usb_radio_flush(void);
/* "VID:PID" of the open device, "" when none. */
const char *tab5_usb_radio_ids(void);
/* 0.9.31: something is plugged into the USB-A port that could not be opened
 * as a serial port; ids_out (16 bytes) gets its "VID:PID". */
bool tab5_usb_radio_unopened(char ids_out[16]);
/* Vendor ID of the open device, 0 when none. */
uint16_t tab5_usb_radio_vid(void);
#endif
