#include "meshcore_usb_serial.h"
#include <string.h>

#define VID_SILABS 0x10C4U
#define VID_WCH 0x1A86U
#define VID_FTDI 0x0403U
#define VID_PROLIFIC 0x067BU

/* bmRequestType: host to device, vendor, to the device or the interface. */
#define OUT_DEVICE 0x40U
#define OUT_INTERFACE 0x41U
#define IN_DEVICE 0xC0U

meshcore_usb_chip_t meshcore_usb_chip(uint16_t vid, uint16_t pid)
{
    switch (vid) {
    case VID_SILABS:
        /* CP2101-2104 (EA60), CP2105 (EA70), CP2108 (EA71), CP2102N and
         * board makers' own IDs keep the protocol: every Silicon Labs USB
         * serial is a CP210x. */
        return MESHCORE_USB_CHIP_CP210X;
    case VID_WCH:
        /* CH9102 (55D4), CH343 (55D3), CH9101 (55D2), CH9104 (55D5) and the
         * CH342 (55D2/55D5 too) are CDC-ACM; the CH340/CH341 (7523, 7522,
         * 5523) are not. */
        return (pid & 0xFFF0U) == 0x55D0U ? MESHCORE_USB_CHIP_CDC_BRIDGE : MESHCORE_USB_CHIP_CH34X;
    case VID_FTDI:
        return MESHCORE_USB_CHIP_FTDI;
    case VID_PROLIFIC:
        return MESHCORE_USB_CHIP_UNSUPPORTED;
    default:
        return MESHCORE_USB_CHIP_NATIVE;
    }
}

const char *meshcore_usb_chip_name(meshcore_usb_chip_t chip)
{
    switch (chip) {
    case MESHCORE_USB_CHIP_CDC_BRIDGE:
        return "CH9102";
    case MESHCORE_USB_CHIP_CP210X:
        return "CP210x";
    case MESHCORE_USB_CHIP_CH34X:
        return "CH340";
    case MESHCORE_USB_CHIP_FTDI:
        return "FTDI";
    case MESHCORE_USB_CHIP_UNSUPPORTED:
        return "PL2303";
    default:
        return "";
    }
}

bool meshcore_usb_chip_lines_off(meshcore_usb_chip_t chip)
{
    return chip != MESHCORE_USB_CHIP_NATIVE;
}

static void add(meshcore_usb_request_t *out, size_t max, size_t *n, uint8_t type, uint8_t request, uint16_t value,
                uint16_t index)
{
    if (*n < max) {
        memset(&out[*n], 0, sizeof(out[*n]));
        out[*n].type = type;
        out[*n].request = request;
        out[*n].value = value;
        out[*n].index = index;
    }
    ++*n;
}

/* CH341: 48 MHz clock, divided by a prescaler (1, 8, 64, 512 and an extra
 * halving) and by 256 - n; Linux's ch341_get_divisor(). */
#define CH341_CLKRATE 48000000UL
#define CH341_CLK_DIV(ps, fact) (1UL << (12 - 3 * (ps) - (fact)))
#define CH341_MIN_RATE(ps) (CH341_CLKRATE / (CH341_CLK_DIV((ps), 1) * 512))

uint16_t meshcore_usb_ch34x_divisor(uint32_t baud)
{
    const unsigned long min_bps = CH341_MIN_RATE(0), max_bps = CH341_CLKRATE / (CH341_CLK_DIV(3, 0) * 2);
    unsigned long speed = baud < min_bps ? min_bps : baud > max_bps ? max_bps : baud;
    int ps = 3;
    for (; ps >= 0; --ps) {
        if (speed > CH341_MIN_RATE(ps))
            break;
    }
    if (ps < 0)
        ps = 0;
    unsigned long fact = 1, clk_div = CH341_CLK_DIV(ps, fact);
    unsigned long div = CH341_CLKRATE / (clk_div * speed);
    if (div < 9 || div > 255) {
        div /= 2;
        clk_div *= 2;
        fact = 0;
    }
    if (div < 2)
        div = 2;
    /* The next divisor when its speed is closer. */
    if (16 * CH341_CLKRATE / (clk_div * div) - 16 * speed >= 16 * speed - 16 * CH341_CLKRATE / (clk_div * (div + 1)))
        ++div;
    /* Even: the lower base clock, more tolerant receiver. */
    if (fact == 1 && div % 2 == 0) {
        div /= 2;
        fact = 0;
    }
    return (uint16_t)((0x100 - div) << 8 | fact << 2 | (unsigned long)ps);
}

/* FTDI (BM, R, X, and H at the 3 MHz clock): 3 MHz / (n + eighths), the
 * eighths in a scrambled 3-bit code; Linux's ftdi_232bm_baud_base_to_divisor(). */
static const uint8_t frac_code[8] = {0, 3, 2, 4, 1, 5, 6, 7};
static const uint8_t frac_eighths[8] = {0, 4, 2, 1, 3, 5, 6, 7}; /* code -> eighths */

uint32_t meshcore_usb_ftdi_divisor(uint32_t baud)
{
    if (baud == 0)
        baud = 9600;
    uint32_t div8 = (uint32_t)((3000000ULL * 8U + baud / 2U) / baud); /* in eighths, rounded */
    uint32_t encoded = (div8 >> 3) | ((uint32_t)frac_code[div8 & 7U] << 14);
    if (encoded == 1)
        encoded = 0; /* 3 MHz */
    else if (encoded == 0x4001)
        encoded = 1; /* 2 MHz */
    return encoded;
}

uint32_t meshcore_usb_ftdi_rate(uint32_t encoded)
{
    if (encoded == 0)
        return 3000000;
    if (encoded == 1)
        return 2000000;
    uint32_t div8 = (encoded & 0x3FFFU) * 8U + frac_eighths[(encoded >> 14) & 7U];
    return div8 == 0 ? 0 : (uint32_t)((3000000ULL * 8U + div8 / 2U) / div8);
}

meshcore_usb_request_t meshcore_usb_ch34x_version_request(void)
{
    meshcore_usb_request_t r;
    memset(&r, 0, sizeof(r));
    r.type = IN_DEVICE;
    r.request = 0x5F; /* CH341_REQ_READ_VERSION */
    r.length = 2;
    return r;
}

size_t meshcore_usb_serial_setup(meshcore_usb_chip_t chip, uint16_t pid, uint32_t baud, uint8_t interface,
                                 uint8_t ch34x_version, meshcore_usb_request_t *out, size_t max)
{
    if (out == NULL)
        max = 0;
    size_t n = 0;
    switch (chip) {
    case MESHCORE_USB_CHIP_CP210X:
        add(out, max, &n, OUT_INTERFACE, 0x00, 0x0001, interface); /* IFC_ENABLE */
        add(out, max, &n, OUT_INTERFACE, 0x03, 0x0800, interface); /* SET_LINE_CTL: 8 bits, no parity, 1 stop */
        add(out, max, &n, OUT_INTERFACE, 0x1E, 0, interface);      /* SET_BAUDRATE, 4 bytes */
        if (n <= max) {
            out[n - 1].length = 4;
            out[n - 1].data[0] = (uint8_t)baud;
            out[n - 1].data[1] = (uint8_t)(baud >> 8);
            out[n - 1].data[2] = (uint8_t)(baud >> 16);
            out[n - 1].data[3] = (uint8_t)(baud >> 24);
        }
        add(out, max, &n, OUT_INTERFACE, 0x07, 0x0300, interface); /* SET_MHS: DTR and RTS off, both written */
        break;
    case MESHCORE_USB_CHIP_CH34X:
        add(out, max, &n, OUT_DEVICE, 0xA1, 0, 0); /* SERIAL_INIT */
        /* Prescaler and divisor; bit 7: send what came at once (the CH341A
         * otherwise waits for 32 bytes). */
        add(out, max, &n, OUT_DEVICE, 0x9A, 0x1312, (uint16_t)(meshcore_usb_ch34x_divisor(baud) | 0x80U));
        if (ch34x_version >= 0x30) /* line control: receive, send, 8 bits */
            add(out, max, &n, OUT_DEVICE, 0x9A, 0x2518, 0x00C3);
        add(out, max, &n, OUT_DEVICE, 0xA4, 0xFFFF, 0); /* MODEM_CTRL: DTR and RTS off (inverted) */
        break;
    case MESHCORE_USB_CHIP_FTDI: {
        /* Two- and four-port chips (FT2232, FT4232) number their ports
         * from 1 (A) and take the divisor's high bits in the high byte. */
        bool ports = pid == 0x6010U || pid == 0x6011U;
        uint16_t port = ports ? (uint16_t)(interface + 1U) : 0;
        uint32_t encoded = meshcore_usb_ftdi_divisor(baud);
        uint16_t high = (uint16_t)(encoded >> 16);
        add(out, max, &n, OUT_DEVICE, 0x00, 0, port); /* RESET */
        add(out, max, &n, OUT_DEVICE, 0x03, (uint16_t)encoded,
            ports ? (uint16_t)(high << 8 | port) : high); /* SET_BAUD_RATE */
        add(out, max, &n, OUT_DEVICE, 0x04, 0x0008, port); /* SET_DATA: 8 bits, no parity, 1 stop */
        add(out, max, &n, OUT_DEVICE, 0x02, 0, port);      /* SET_FLOW_CTRL: none */
        add(out, max, &n, OUT_DEVICE, 0x01, 0x0300, port); /* MODEM_CTRL: DTR and RTS off, both written */
        add(out, max, &n, OUT_DEVICE, 0x09, 4, port);      /* SET_LATENCY_TIMER: 4 ms (16 by default) */
        break;
    }
    default:
        break;
    }
    return n <= max ? n : 0;
}

size_t meshcore_usb_ftdi_strip(const uint8_t *in, size_t length, size_t packet_size, uint8_t *out)
{
    if (in == NULL || out == NULL || packet_size <= 2)
        return 0;
    size_t kept = 0;
    for (size_t at = 0; at < length; at += packet_size) {
        size_t part = length - at < packet_size ? length - at : packet_size;
        if (part <= 2)
            continue; /* status only */
        memmove(out + kept, in + at + 2, part - 2);
        kept += part - 2;
    }
    return kept;
}
