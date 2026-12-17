#include "meshcore_ble_link.h"
#include "meshcore_i18n.h"
#include <stdio.h>
#include <string.h>

static meshcore_ble_status_t current;
static meshcore_ble_request_t pending;

void meshcore_ble_publish(const meshcore_ble_status_t *status)
{
    if (status == NULL) {
        memset(&current, 0, sizeof(current));
        return;
    }
    current = *status;
    if (current.found_count > MESHCORE_BLE_FOUND_MAX)
        current.found_count = MESHCORE_BLE_FOUND_MAX;
    current.peer_name[sizeof(current.peer_name) - 1] = '\0';
    current.peer_address[sizeof(current.peer_address) - 1] = '\0';
}

const meshcore_ble_status_t *meshcore_ble_status(void) { return &current; }

void meshcore_ble_request_scan(void)
{
    memset(&pending, 0, sizeof(pending));
    pending.ask = MESHCORE_BLE_ASK_SCAN;
}

void meshcore_ble_request_connect(const meshcore_ble_found_t *device, uint32_t pin)
{
    if (device == NULL || device->address[0] == '\0' || pin > 999999U)
        return;
    memset(&pending, 0, sizeof(pending));
    pending.ask = MESHCORE_BLE_ASK_CONNECT;
    pending.device = *device;
    pending.device.name[sizeof(pending.device.name) - 1] = '\0';
    pending.device.address[sizeof(pending.device.address) - 1] = '\0';
    pending.pin = pin;
}

void meshcore_ble_request_forget(void)
{
    memset(&pending, 0, sizeof(pending));
    pending.ask = MESHCORE_BLE_ASK_FORGET;
}

void meshcore_ble_request_forget_address(const char *address, unsigned int type)
{
    memset(&pending, 0, sizeof(pending));
    pending.ask = MESHCORE_BLE_ASK_FORGET;
    if (address != NULL)
        snprintf(pending.device.address, sizeof(pending.device.address), "%s", address);
    pending.device.type = (uint8_t)type;
}

void meshcore_ble_request_cancel(void)
{
    memset(&pending, 0, sizeof(pending)); /* a connection not yet taken goes too */
    pending.ask = MESHCORE_BLE_ASK_CANCEL;
}

bool meshcore_ble_take_request(meshcore_ble_request_t *out)
{
    if (out == NULL || pending.ask == MESHCORE_BLE_ASK_NONE)
        return false;
    *out = pending;
    memset(&pending, 0, sizeof(pending));
    return true;
}

/* 6E400001-B5A3-F393-E0A9-E50E24DCCA9E, as advertised: least significant
 * byte first. */
static const uint8_t nus_uuid[16] = {0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
                                     0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E};

static void take_name(char *name, size_t size, const uint8_t *text, size_t length)
{
    if (name == NULL || size == 0)
        return;
    size_t n = 0;
    for (size_t i = 0; i < length && n + 1 < size; ++i) {
        uint8_t c = text[i];
        if (c == 0)
            break;
        name[n++] = c < 0x20 || c == 0x7F ? '?' : (char)c; /* UTF-8 bytes kept */
    }
    name[n] = '\0';
}

bool meshcore_ble_adv_parse(const uint8_t *data, size_t length, char *name, size_t name_size, bool *nus)
{
    if (data == NULL)
        return false;
    bool complete_name = false;
    for (size_t i = 0; i < length;) {
        uint8_t field = data[i];
        if (field == 0) /* padding to the end */
            return true;
        if (i + 1 + field > length)
            return false;
        uint8_t type = data[i + 1];
        const uint8_t *value = &data[i + 2];
        size_t value_length = field - 1U;
        if (type == 0x09 || (type == 0x08 && !complete_name)) { /* complete / shortened local name */
            take_name(name, name_size, value, value_length);
            complete_name = complete_name || type == 0x09;
        } else if ((type == 0x06 || type == 0x07) && nus != NULL) { /* 128-bit service UUIDs */
            for (size_t k = 0; k + 16 <= value_length; k += 16)
                if (memcmp(value + k, nus_uuid, 16) == 0)
                    *nus = true;
        }
        i += 1U + field;
    }
    return true;
}

bool meshcore_ble_is_companion(bool nus, const char *name)
{
    return nus || (name != NULL && strncmp(name, "MeshCore", 8) == 0);
}

static meshcore_ble_found_t *find(meshcore_ble_found_t *list, size_t count, const char *address)
{
    for (size_t i = 0; i < count; ++i)
        if (strcmp(list[i].address, address) == 0)
            return &list[i];
    return NULL;
}

static void fill(meshcore_ble_found_t *f, const char *address, uint8_t type, const char *name, int8_t rssi)
{
    memset(f, 0, sizeof(*f));
    snprintf(f->name, sizeof(f->name), "%s", name != NULL && name[0] ? name : "MeshCore");
    snprintf(f->address, sizeof(f->address), "%s", address);
    f->type = type;
    f->rssi = rssi;
}

meshcore_ble_seen_t meshcore_ble_seen(meshcore_ble_status_t *st, const char *address, uint8_t type, const char *name,
                                      bool nus, int8_t rssi)
{
    if (st == NULL || address == NULL || address[0] == '\0')
        return MESHCORE_BLE_SEEN_IGNORED;
    bool named = name != NULL && name[0] != '\0';
    bool companion = meshcore_ble_is_companion(nus, name);
    meshcore_ble_found_t *f = find(st->found, st->found_count, address);
    if (f != NULL) {
        if (named && strcmp(f->name, "MeshCore") == 0) /* the name came in the scan answer */
            snprintf(f->name, sizeof(f->name), "%s", name);
        f->rssi = rssi;
        return MESHCORE_BLE_SEEN_KNOWN;
    }
    meshcore_ble_found_t *o = find(st->others, st->others_count, address);
    if (o != NULL) {
        if (!companion || st->found_count >= MESHCORE_BLE_FOUND_MAX) {
            o->rssi = rssi;
            return MESHCORE_BLE_SEEN_KNOWN;
        }
        /* Its scan answer lists the service: a companion after all. */
        meshcore_ble_found_t moved = *o;
        size_t at = (size_t)(o - st->others);
        memmove(&st->others[at], &st->others[at + 1], (st->others_count - at - 1) * sizeof(*o));
        --st->others_count;
        moved.rssi = rssi;
        st->found[st->found_count++] = moved;
        return MESHCORE_BLE_SEEN_COMPANION;
    }
    if (companion) {
        if (st->found_count >= MESHCORE_BLE_FOUND_MAX)
            return MESHCORE_BLE_SEEN_IGNORED;
        fill(&st->found[st->found_count++], address, type, name, rssi);
        return MESHCORE_BLE_SEEN_COMPANION;
    }
    if (!named || st->others_count >= MESHCORE_BLE_OTHERS_MAX)
        return MESHCORE_BLE_SEEN_IGNORED;
    fill(&st->others[st->others_count++], address, type, name, rssi);
    return MESHCORE_BLE_SEEN_OTHER;
}

void meshcore_ble_address_text(const uint8_t value[6], char out[MESHCORE_BLE_ADDRESS_SIZE])
{
    if (out == NULL)
        return;
    if (value == NULL) {
        out[0] = '\0';
        return;
    }
    snprintf(out, MESHCORE_BLE_ADDRESS_SIZE, "%02X:%02X:%02X:%02X:%02X:%02X", value[5], value[4], value[3], value[2],
             value[1], value[0]);
}

static int hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool meshcore_ble_address_parse(const char *text, uint8_t value[6])
{
    if (text == NULL || value == NULL || strlen(text) != 17)
        return false;
    uint8_t v[6];
    for (int i = 0; i < 6; ++i) {
        int hi = hex(text[i * 3]), lo = hex(text[i * 3 + 1]);
        if (hi < 0 || lo < 0 || (i < 5 && text[i * 3 + 2] != ':'))
            return false;
        v[5 - i] = (uint8_t)(hi << 4 | lo);
    }
    memcpy(value, v, 6);
    return true;
}

enum { UF_IDLE, UF_LEN1, UF_LEN2, UF_BODY };

void meshcore_ble_unframer_reset(meshcore_ble_unframer_t *u)
{
    if (u != NULL)
        memset(u, 0, sizeof(*u));
}

size_t meshcore_ble_unframe(meshcore_ble_unframer_t *u, const uint8_t *data, size_t length, meshcore_ble_payload_cb cb,
                            void *user)
{
    if (u == NULL || data == NULL)
        return 0;
    size_t frames = 0;
    for (size_t i = 0; i < length; ++i) {
        uint8_t b = data[i];
        switch (u->state) {
        case UF_IDLE:
            if (b == '<')
                u->state = UF_LEN1;
            break;
        case UF_LEN1:
            u->want = b;
            u->state = UF_LEN2;
            break;
        case UF_LEN2:
            u->want |= (uint16_t)(b << 8);
            u->got = 0;
            u->state = u->want > 0 && u->want <= MESHCORE_BLE_FRAME_MAX ? UF_BODY : UF_IDLE;
            break;
        default:
            u->frame[u->got++] = b;
            if (u->got >= u->want) {
                u->state = UF_IDLE;
                ++frames;
                if (cb != NULL)
                    cb(u->frame, u->want, user);
            }
            break;
        }
    }
    return frames;
}

size_t meshcore_ble_frame(const uint8_t *payload, size_t length, uint8_t *out, size_t size)
{
    if (payload == NULL || out == NULL || length == 0 || length > MESHCORE_BLE_FRAME_MAX || size < length + 3U)
        return 0;
    out[0] = '>';
    out[1] = (uint8_t)length;
    out[2] = (uint8_t)(length >> 8);
    memcpy(out + 3, payload, length);
    return length + 3U;
}

const char *meshcore_ble_fail_text(meshcore_ble_fail_t fail)
{
    switch (fail) {
    case MESHCORE_BLE_FAIL_PIN:
        return _("Pairing refused: check the PIN (123456 by default, or the one shown on the companion's screen).");
    case MESHCORE_BLE_FAIL_NO_ANSWER:
        return _("The companion does not answer: is it on, in reach, and not connected to a phone?");
    case MESHCORE_BLE_FAIL_NOT_MESHCORE:
        return _("This device is no MeshCore companion: flash it with the companion firmware for Bluetooth.");
    case MESHCORE_BLE_FAIL_LOST:
        return _("Bluetooth link lost: CORE5 tries again by itself.");
    case MESHCORE_BLE_FAIL_NO_STACK:
        return _("The Bluetooth of the Tab5 (its ESP32-C6) does not answer: restart the Tab5; if it stays so, send the "
                 "serial log.");
    default:
        return "";
    }
}
