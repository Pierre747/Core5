/* MeshCore companions behind a USB-to-serial chip (0.9.35): the chips
 * recognised, the requests that set 115 200 bauds 8N1 with DTR and RTS off,
 * the divisors (checked against the values Linux's drivers send) and the
 * FTDI status bytes taken out of what arrives. */
#include "app/meshcore_usb_serial.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static void chips(void)
{
    CHECK(meshcore_usb_chip(0x10C4, 0xEA60) == MESHCORE_USB_CHIP_CP210X); /* CP2102: Heltec V2/V3, T-Beam */
    CHECK(meshcore_usb_chip(0x10C4, 0xEA70) == MESHCORE_USB_CHIP_CP210X); /* CP2105 */
    CHECK(meshcore_usb_chip(0x1A86, 0x7523) == MESHCORE_USB_CHIP_CH34X);  /* CH340 */
    CHECK(meshcore_usb_chip(0x1A86, 0x5523) == MESHCORE_USB_CHIP_CH34X);  /* CH341 */
    CHECK(meshcore_usb_chip(0x1A86, 0x55D4) == MESHCORE_USB_CHIP_CDC_BRIDGE); /* CH9102: T-Beam Supreme… */
    CHECK(meshcore_usb_chip(0x1A86, 0x55D3) == MESHCORE_USB_CHIP_CDC_BRIDGE); /* CH343 */
    CHECK(meshcore_usb_chip(0x0403, 0x6001) == MESHCORE_USB_CHIP_FTDI);   /* FT232R */
    CHECK(meshcore_usb_chip(0x0403, 0x6015) == MESHCORE_USB_CHIP_FTDI);   /* FT231X */
    CHECK(meshcore_usb_chip(0x067B, 0x2303) == MESHCORE_USB_CHIP_UNSUPPORTED);
    CHECK(meshcore_usb_chip(0x239A, 0x8029) == MESHCORE_USB_CHIP_NATIVE); /* RAK4631 (nRF52) */
    CHECK(meshcore_usb_chip(0x303A, 0x1001) == MESHCORE_USB_CHIP_NATIVE); /* ESP32-S3/C6 own USB: T096, Unit C6L */
    CHECK(!meshcore_usb_chip_lines_off(MESHCORE_USB_CHIP_NATIVE));
    CHECK(meshcore_usb_chip_lines_off(MESHCORE_USB_CHIP_CDC_BRIDGE) && meshcore_usb_chip_lines_off(MESHCORE_USB_CHIP_CP210X));
    CHECK(strcmp(meshcore_usb_chip_name(MESHCORE_USB_CHIP_CP210X), "CP210x") == 0);
    CHECK(meshcore_usb_chip_name(MESHCORE_USB_CHIP_NATIVE)[0] == '\0');
}

static void divisors(void)
{
    /* CH341: the register values of Linux's ch341_get_divisor(). */
    CHECK(meshcore_usb_ch34x_divisor(115200) == 0xCC03);
    CHECK(meshcore_usb_ch34x_divisor(9600) == 0xB202);
    CHECK(meshcore_usb_ch34x_divisor(57600) == 0x9803);
    /* Every common speed within 2 % (the CH341 rate from its register). */
    static const uint32_t speeds[] = {9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600};
    for (size_t i = 0; i < sizeof(speeds) / sizeof(speeds[0]); ++i) {
        uint16_t v = meshcore_usb_ch34x_divisor(speeds[i]);
        unsigned ps = v & 3U, fact = (v >> 2) & 1U, div = 0x100U - (v >> 8);
        double rate = 48000000.0 / ((double)(1UL << (12 - 3 * ps - fact)) * div);
        double off = (rate - speeds[i]) / speeds[i];
        CHECK(off < 0.02 && off > -0.02);
    }
    /* FTDI: 115200 = 26 (115 384 bauds, +0.16 %), 9600 = 0x4138 (312.5). */
    CHECK(meshcore_usb_ftdi_divisor(115200) == 26);
    CHECK(meshcore_usb_ftdi_rate(26) == 115385);
    CHECK(meshcore_usb_ftdi_divisor(9600) == 0x4138);
    CHECK(meshcore_usb_ftdi_rate(0x4138) == 9600);
    CHECK(meshcore_usb_ftdi_divisor(3000000) == 0 && meshcore_usb_ftdi_divisor(2000000) == 1);
    for (size_t i = 0; i < sizeof(speeds) / sizeof(speeds[0]); ++i) {
        double off = ((double)meshcore_usb_ftdi_rate(meshcore_usb_ftdi_divisor(speeds[i])) - speeds[i]) / speeds[i];
        CHECK(off < 0.03 && off > -0.03);
    }
}

static void requests(void)
{
    meshcore_usb_request_t r[MESHCORE_USB_REQUESTS_MAX];
    /* CP210x: enable, 8N1, 115200 in four bytes, DTR and RTS off together. */
    size_t n = meshcore_usb_serial_setup(MESHCORE_USB_CHIP_CP210X, 0xEA60, 115200, 0, 0, r, MESHCORE_USB_REQUESTS_MAX);
    CHECK(n == 4);
    CHECK(r[0].type == 0x41 && r[0].request == 0x00 && r[0].value == 1);
    CHECK(r[1].request == 0x03 && r[1].value == 0x0800);
    CHECK(r[2].request == 0x1E && r[2].length == 4 && r[2].data[0] == 0x00 && r[2].data[1] == 0xC2 &&
          r[2].data[2] == 0x01 && r[2].data[3] == 0x00);
    CHECK(r[3].request == 0x07 && r[3].value == 0x0300 && r[3].length == 0);
    /* CH340: init, divisor with bit 7, line control only from version 0x30, lines off. */
    n = meshcore_usb_serial_setup(MESHCORE_USB_CHIP_CH34X, 0x7523, 115200, 0, 0x27, r, MESHCORE_USB_REQUESTS_MAX);
    CHECK(n == 3);
    CHECK(r[0].type == 0x40 && r[0].request == 0xA1);
    CHECK(r[1].request == 0x9A && r[1].value == 0x1312 && r[1].index == 0xCC83);
    CHECK(r[2].request == 0xA4 && r[2].value == 0xFFFF);
    n = meshcore_usb_serial_setup(MESHCORE_USB_CHIP_CH34X, 0x7523, 115200, 0, 0x31, r, MESHCORE_USB_REQUESTS_MAX);
    CHECK(n == 4 && r[2].value == 0x2518 && r[2].index == 0x00C3);
    meshcore_usb_request_t v = meshcore_usb_ch34x_version_request();
    CHECK(v.type == 0xC0 && v.request == 0x5F && v.length == 2);
    /* FTDI single port: index 0; FT2232 port A: index 1, divisor high bits above. */
    n = meshcore_usb_serial_setup(MESHCORE_USB_CHIP_FTDI, 0x6001, 115200, 0, 0, r, MESHCORE_USB_REQUESTS_MAX);
    CHECK(n == 6);
    CHECK(r[0].request == 0x00 && r[0].index == 0);
    CHECK(r[1].request == 0x03 && r[1].value == 26 && r[1].index == 0);
    CHECK(r[2].request == 0x04 && r[2].value == 0x0008);
    CHECK(r[4].request == 0x01 && r[4].value == 0x0300);
    n = meshcore_usb_serial_setup(MESHCORE_USB_CHIP_FTDI, 0x6010, 115200, 0, 0, r, MESHCORE_USB_REQUESTS_MAX);
    CHECK(n == 6 && r[0].index == 1 && r[1].index == 1);
    /* Nothing to send for the others; a list too short is refused whole. */
    CHECK(meshcore_usb_serial_setup(MESHCORE_USB_CHIP_NATIVE, 0, 115200, 0, 0, r, MESHCORE_USB_REQUESTS_MAX) == 0);
    CHECK(meshcore_usb_serial_setup(MESHCORE_USB_CHIP_CDC_BRIDGE, 0x55D4, 115200, 0, 0, r, MESHCORE_USB_REQUESTS_MAX) == 0);
    CHECK(meshcore_usb_serial_setup(MESHCORE_USB_CHIP_CP210X, 0xEA60, 115200, 0, 0, r, 3) == 0);
    CHECK(meshcore_usb_serial_setup(MESHCORE_USB_CHIP_CP210X, 0xEA60, 115200, 0, 0, NULL, 6) == 0);
}

static void ftdi_status(void)
{
    /* Two 64-byte packets and a short one: 62 + 62 + 3 data bytes. */
    uint8_t in[64 + 64 + 5], out[sizeof(in)];
    for (size_t i = 0; i < sizeof(in); ++i)
        in[i] = (uint8_t)i;
    in[0] = in[64] = in[128] = 0x01; /* modem status */
    in[1] = in[65] = in[129] = 0x60; /* line status */
    size_t n = meshcore_usb_ftdi_strip(in, sizeof(in), 64, out);
    CHECK(n == 62 + 62 + 3);
    CHECK(out[0] == 2 && out[61] == 63 && out[62] == 66 && out[123] == 127 && out[124] == 130 && out[126] == 132);
    /* Status only (the FTDI sends one every 4 ms): nothing. */
    CHECK(meshcore_usb_ftdi_strip(in, 2, 64, out) == 0);
    /* In place, and 512-byte packets at high speed. */
    uint8_t big[512 + 10];
    memset(big, 'x', sizeof(big));
    big[0] = big[1] = 0;
    big[512] = big[513] = 0;
    CHECK(meshcore_usb_ftdi_strip(big, sizeof(big), 512, big) == 510 + 8);
    CHECK(big[0] == 'x' && big[517] == 'x');
    CHECK(meshcore_usb_ftdi_strip(NULL, 10, 64, out) == 0 && meshcore_usb_ftdi_strip(in, 10, 2, out) == 0);
}

int main(void)
{
    chips();
    divisors();
    requests();
    ftdi_status();
    puts("usb serial: ok");
    return 0;
}
