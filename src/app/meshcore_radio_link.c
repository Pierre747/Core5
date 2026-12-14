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
