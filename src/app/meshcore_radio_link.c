#include "meshcore_radio_link.h"
#include <string.h>

static const char *const names[MESHCORE_RADIO_LINK_MODES] = {"auto", "grove", "usb"};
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

meshcore_radio_port_t meshcore_radio_link_choose(meshcore_radio_link_mode_t mode, bool usb_present)
{
    switch (mode) {
    case MESHCORE_RADIO_LINK_GROVE:
        return MESHCORE_RADIO_PORT_GROVE;
    case MESHCORE_RADIO_LINK_USB:
        return usb_present ? MESHCORE_RADIO_PORT_USB : MESHCORE_RADIO_PORT_NONE;
    default:
        return usb_present ? MESHCORE_RADIO_PORT_USB : MESHCORE_RADIO_PORT_GROVE;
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
