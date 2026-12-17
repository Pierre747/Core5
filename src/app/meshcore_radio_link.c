#include "meshcore_radio_link.h"
#include <stdio.h>
#include "meshcore_i18n.h"
#include "meshcore_usb_serial.h"
#include <string.h>

static const char *const names[MESHCORE_RADIO_LINK_MODES] = {"auto", "grove", "usb", "bluetooth"};
static meshcore_radio_link_status_t current;

const char *meshcore_radio_link_mode_name(meshcore_radio_link_mode_t mode)
{
    return (unsigned int)mode < MESHCORE_RADIO_LINK_MODES ? names[mode] : names[0];
}

bool meshcore_radio_link_mode_parse(const char *text, meshcore_radio_link_mode_t *out)
{
    if (text == NULL || out == NULL)
        return false;
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i) {
        if (strcmp(text, names[i]) == 0) {
            *out = (meshcore_radio_link_mode_t)i;
            return true;
        }
    }
    return false;
}

meshcore_radio_port_t meshcore_radio_link_choose(meshcore_radio_link_mode_t mode, bool usb_present, bool ble_present)
{
    switch (mode) {
    case MESHCORE_RADIO_LINK_GROVE:
        return MESHCORE_RADIO_PORT_GROVE;
    case MESHCORE_RADIO_LINK_USB:
        return usb_present ? MESHCORE_RADIO_PORT_USB : MESHCORE_RADIO_PORT_NONE;
    case MESHCORE_RADIO_LINK_BLUETOOTH:
        return ble_present ? MESHCORE_RADIO_PORT_BLE : MESHCORE_RADIO_PORT_NONE;
    default:
        return usb_present ? MESHCORE_RADIO_PORT_USB
               : ble_present ? MESHCORE_RADIO_PORT_BLE
                             : MESHCORE_RADIO_PORT_GROVE;
    }
}

void meshcore_radio_link_publish(const meshcore_radio_link_status_t *status)
{
    if (status == NULL) {
        memset(&current, 0, sizeof(current));
        return;
    }
    current = *status;
    current.device[sizeof(current.device) - 1] = '\0';
}

const meshcore_radio_link_status_t *meshcore_radio_link_status(void) { return &current; }

void meshcore_grove_watch_start(meshcore_grove_watch_t *w, uint32_t now, bool heard_now)
{
    if (w == NULL)
        return;
    memset(w, 0, sizeof(*w));
    w->on = true;
    w->heard = heard_now;
    w->heard_at = now;
    w->asked_at = now; /* the first question waits one period */
}

void meshcore_grove_watch_stop(meshcore_grove_watch_t *w)
{
    if (w != NULL)
        memset(w, 0, sizeof(*w));
}

size_t meshcore_grove_watch_poll(meshcore_grove_watch_t *w, uint32_t now, uint8_t *out, size_t size)
{
    if (w == NULL || !w->on || out == NULL || size < 4 || (uint32_t)(now - w->asked_at) < MESHCORE_GROVE_WATCH_EVERY_MS)
        return 0;
    w->asked_at = now;
    w->asked = true;
    out[0] = '<'; /* host to radio, length 1, CMD_GET_DEVICE_TIME */
    out[1] = 1;
    out[2] = 0;
    out[3] = 5;
    return 4;
}

void meshcore_grove_watch_feed(meshcore_grove_watch_t *w, const uint8_t *data, size_t length, uint32_t now)
{
    if (w == NULL || !w->on || data == NULL)
        return;
    static const uint8_t answer[4] = {'>', 5, 0, 9}; /* then four bytes of time */
    for (size_t i = 0; i < length; ++i) {
        uint8_t b = data[i];
        if (w->state < 4) {
            if (b == answer[w->state])
                ++w->state;
            else
                w->state = b == answer[0] ? 1 : 0;
            continue;
        }
        if (++w->state < 8)
            continue;
        w->state = 0; /* the whole answer: only right after our question */
        if (w->asked && (uint32_t)(now - w->asked_at) <= MESHCORE_GROVE_WATCH_ANSWER_MS) {
            w->heard = true;
            w->heard_at = now;
            w->asked = false;
        }
    }
}

bool meshcore_grove_watch_present(const meshcore_grove_watch_t *w, uint32_t now)
{
    return w != NULL && w->on && w->heard && (uint32_t)(now - w->heard_at) < MESHCORE_GROVE_WATCH_GONE_MS;
}

bool meshcore_radio_link_bridge_vid(uint16_t vid)
{
    /* 0.9.35: CP210x, CH34x/CH9102 and FTDI have their driver; only the
     * Prolific PL2303 is left (its vendor ID alone tells it). */
    return meshcore_usb_chip(vid, 0) == MESHCORE_USB_CHIP_UNSUPPORTED;
}

meshcore_usb_problem_t meshcore_radio_link_usb_problem(const meshcore_usb_seen_t *seen)
{
    if (seen == NULL || seen->not_used)
        return MESHCORE_USB_FINE; /* 0.9.37: a C6L powered by the USB-A port in Bluetooth mode is no problem */
    if (seen->open) {
        if (seen->answered)
            return MESHCORE_USB_FINE;
        /* A chip CORE5 has no driver for: said after two tries. */
        if (meshcore_radio_link_bridge_vid(seen->vid) && seen->open_ms >= MESHCORE_USB_BRIDGE_MS)
            return MESHCORE_USB_BRIDGE;
        return seen->open_ms >= MESHCORE_USB_ANSWER_MS ? MESHCORE_USB_NO_COMPANION : MESHCORE_USB_FINE;
    }
    return seen->unopened && seen->unopened_ms >= MESHCORE_USB_NOT_SERIAL_MS ? MESHCORE_USB_NOT_SERIAL
                                                                            : MESHCORE_USB_FINE;
}

void meshcore_radio_link_problem_text(meshcore_usb_problem_t problem, const char *ids, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    const char *id = ids != NULL && ids[0] != '\0' ? ids : "?";
    switch (problem) {
    case MESHCORE_USB_NOT_SERIAL:
        snprintf(out, size,
                 _("The device on the USB-A port (%s) is not a serial port: this port is for MeshCore radios with the "
                   "companion firmware for USB."),
                 id);
        break;
    case MESHCORE_USB_BRIDGE:
        snprintf(out, size,
                 _("The board on the USB-A port (%s) talks through a Prolific USB-to-serial chip (PL2303), which "
                   "CORE5 does not support. CP210x, CH340, CH9102 and FTDI chips work."),
                 id);
        break;
    case MESHCORE_USB_NO_COMPANION:
        snprintf(out, size,
                 _("The board on the USB-A port (%s) does not answer as a MeshCore companion: flash it with the "
                   "companion firmware for USB (not Bluetooth, not repeater), for example on flasher.meshcore.io."),
                 id);
        break;
    default:
        out[0] = '\0';
        break;
    }
}

meshcore_ble_icon_t meshcore_radio_link_ble_icon(const meshcore_radio_link_status_t *link, bool paired)
{
    if (link == NULL || !link->available)
        return MESHCORE_BLE_ICON_NONE;
    bool used = link->mode == MESHCORE_RADIO_LINK_BLUETOOTH || link->port == MESHCORE_RADIO_PORT_BLE ||
                (link->mode == MESHCORE_RADIO_LINK_AUTO && paired && link->port != MESHCORE_RADIO_PORT_USB);
    if (!used)
        return MESHCORE_BLE_ICON_NONE;
    return link->port == MESHCORE_RADIO_PORT_BLE && link->ready ? MESHCORE_BLE_ICON_READY : MESHCORE_BLE_ICON_WAIT;
}

meshcore_ble_watch_event_t meshcore_ble_watch(meshcore_ble_watch_t *w, uint32_t now, bool ready_on_ble, bool wanted)
{
    if (w == NULL)
        return MESHCORE_BLE_WATCH_NONE;
    if (ready_on_ble) {
        bool back = w->told;
        w->ready_once = true;
        w->down = w->told = false;
        return back ? MESHCORE_BLE_WATCH_BACK : MESHCORE_BLE_WATCH_NONE;
    }
    if (!wanted) { /* another mode chosen: nothing to tell */
        w->ready_once = w->down = w->told = false;
        return MESHCORE_BLE_WATCH_NONE;
    }
    if (!w->ready_once)
        return MESHCORE_BLE_WATCH_NONE;
    if (!w->down) {
        w->down = true;
        w->down_at = now;
    }
    if (!w->told && (uint32_t)(now - w->down_at) >= MESHCORE_BLE_LOST_MS) {
        w->told = true;
        return MESHCORE_BLE_WATCH_LOST;
    }
    return MESHCORE_BLE_WATCH_NONE;
}

int meshcore_radio_link_battery_percent(uint16_t mv)
{
    static const uint16_t volts[] = {3300, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200};
    static const uint8_t levels[] = {0, 5, 10, 25, 45, 60, 75, 90, 100};
    if (mv < 3000 || mv > 4350)
        return -1;
    if (mv <= volts[0])
        return 0;
    for (size_t i = 1; i < sizeof(volts) / sizeof(volts[0]); ++i)
        if (mv <= volts[i])
            return levels[i - 1] + (int)((mv - volts[i - 1]) * (unsigned)(levels[i] - levels[i - 1]) /
                                         (unsigned)(volts[i] - volts[i - 1]));
    return 100;
}

void meshcore_radio_link_battery_text(uint16_t mv, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (mv == 0)
        return;
    int pct = meshcore_radio_link_battery_percent(mv);
    char volts[16];
    snprintf(volts, sizeof(volts), "%u%c%02u V", mv / 1000U, meshcore_i18n_decimal(), mv % 1000U / 10U);
    if (pct >= 0)
        snprintf(out, size, _("%s (about %d %%)"), volts, pct);
    else
        snprintf(out, size, "%s", volts);
}
