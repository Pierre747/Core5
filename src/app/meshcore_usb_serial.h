#ifndef MESHCORE_USB_SERIAL_H
#define MESHCORE_USB_SERIAL_H
/* 0.9.35: MeshCore companions behind a USB-to-serial chip.
 *
 * Many companion boards (ESP32 ones above all: Heltec V2/V3, T-Beam,
 * Station G2…) reach USB through a separate chip, not the processor's own
 * USB: Silicon Labs CP210x, WCH CH340/CH341 or FTDI. Those chips are no
 * CDC-ACM serial port: their speed and line format are set by vendor
 * requests, and FTDI adds two status bytes at the head of every packet it
 * sends. This module knows the chips and builds those requests (as Linux's
 * cp210x, ch341 and ftdi_sio drivers do), for the firmware to send through
 * the CDC-ACM host driver, which opens them like any bulk serial port.
 *
 * The CH9102 and CH343 (WCH) are plain CDC-ACM: they go the CDC way, with
 * the lines of a chip that may reset the ESP32 behind it (see lines_off).
 * The Prolific PL2303 is not supported (rare on MeshCore boards).
 *
 * Pure C, no I/O: tested on the computer. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MESHCORE_USB_CHIP_NATIVE,      /* the processor's own USB (nRF52, ESP32-S3/C6, RP2040): CDC-ACM */
    MESHCORE_USB_CHIP_CDC_BRIDGE,  /* a USB-to-serial chip that is CDC-ACM (CH9102, CH343) */
    MESHCORE_USB_CHIP_CP210X,
    MESHCORE_USB_CHIP_CH34X,
    MESHCORE_USB_CHIP_FTDI,
    MESHCORE_USB_CHIP_UNSUPPORTED, /* Prolific PL2303 */
} meshcore_usb_chip_t;

meshcore_usb_chip_t meshcore_usb_chip(uint16_t vid, uint16_t pid);
/* "CP210x", "CH340", "FTDI"…, for the log and the Options; "" for native. */
const char *meshcore_usb_chip_name(meshcore_usb_chip_t chip);
/* The chip's DTR and RTS lines drive the reset and boot pins of an ESP32
 * behind it (the auto-reset circuit): both are left off, together, so the
 * board never resets or starts its loader when CORE5 opens it. The native
 * USB of an nRF52 instead talks only once DTR is on. */
bool meshcore_usb_chip_lines_off(meshcore_usb_chip_t chip);

/* One USB control request, for cdc_acm_host_send_custom_request(). */
typedef struct {
    uint8_t type;    /* bmRequestType */
    uint8_t request; /* bRequest */
    uint16_t value, index, length;
    uint8_t data[4]; /* OUT data, length bytes */
} meshcore_usb_request_t;

#define MESHCORE_USB_REQUESTS_MAX 6

/* The requests that set 8N1 at baud with DTR and RTS off, in order; 0 for a
 * chip without (native, CDC bridge, unsupported). interface: the USB
 * interface opened (CP210x, FTDI). ch34x_version: what the CH34x answered
 * to meshcore_usb_ch34x_version_request() (0 if not asked); pid tells the
 * FTDI chips with two or four ports (their port index). */
size_t meshcore_usb_serial_setup(meshcore_usb_chip_t chip, uint16_t pid, uint32_t baud, uint8_t interface,
                                 uint8_t ch34x_version, meshcore_usb_request_t *out, size_t max);
/* The CH34x version question (IN, 2 bytes): asked first. */
meshcore_usb_request_t meshcore_usb_ch34x_version_request(void);

/* Divisors, exposed for the tests. */
uint16_t meshcore_usb_ch34x_divisor(uint32_t baud);      /* prescaler and divisor register value, without bit 7 */
uint32_t meshcore_usb_ftdi_divisor(uint32_t baud);       /* 17-bit encoded divisor, 3 MHz base clock */
uint32_t meshcore_usb_ftdi_rate(uint32_t encoded);       /* the speed an encoded divisor gives */

/* FTDI: every packet of up to packet_size bytes starts with two status
 * bytes. Copies the data without them from in to out (out may be in);
 * returns the data length. A transfer holds whole packets, the last one
 * maybe shorter. */
size_t meshcore_usb_ftdi_strip(const uint8_t *in, size_t length, size_t packet_size, uint8_t *out);

#endif
