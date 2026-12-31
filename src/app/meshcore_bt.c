#include "meshcore_bt.h"
#include "meshcore_i18n.h"
#include <stdio.h>
#include <string.h>

/* The simulation: what a search finds near the desk, one every 600 ms. */
static const struct {
    const char *name, *address;
    meshcore_bt_kind_t kind;
    int rssi;
} pretend[] = {
    {"Logitech K380", "F4:73:35:1A:2B:01", MESHCORE_BT_KEYBOARD, -52},
    {"MX Anywhere 3S", "D2:41:8C:77:10:5E", MESHCORE_BT_MOUSE, -58},
    {"Rapoo E9350 Keyboard", "C8:2E:47:90:AA:13", MESHCORE_BT_KEYBOARD, -71},
    {"JBL Flip 6", "B8:F6:53:02:4C:9D", MESHCORE_BT_OTHER, -66},
};
#define PRETEND_COUNT (sizeof(pretend) / sizeof(pretend[0]))
#define PRETEND_EVERY_MS 600U

static bool due(uint32_t now, uint32_t at) { return (int32_t)(now - at) >= 0; }

static void say(meshcore_bt_t *bt, const char *text) { snprintf(bt->message, sizeof(bt->message), "%s", text); }

void meshcore_bt_init(meshcore_bt_t *bt, bool simulated)
{
    if (bt == NULL)
        return;
    memset(bt, 0, sizeof(*bt));
    bt->simulated = simulated;
}

static meshcore_bt_device_t *paired_by(meshcore_bt_t *bt, const char *address)
{
    for (size_t i = 0; i < bt->paired_count; ++i)
        if (strcmp(bt->paired[i].address, address) == 0)
            return &bt->paired[i];
    return NULL;
}

static meshcore_bt_device_t *found_by(meshcore_bt_t *bt, const char *address)
{
    for (size_t i = 0; i < bt->found_count; ++i)
        if (strcmp(bt->found[i].address, address) == 0)
            return &bt->found[i];
    return NULL;
}

void meshcore_bt_set_enabled(meshcore_bt_t *bt, bool enabled, uint32_t now_ms)
{
    if (bt == NULL || bt->enabled == enabled)
        return;
    bt->enabled = enabled;
    bt->scanning = false;
    bt->pairing[0] = '\0';
    bt->found_count = 0;
    for (size_t i = 0; i < bt->paired_count; ++i)
        bt->paired[i].state = MESHCORE_BT_AWAY;
    bt->sim_reconnect = enabled && bt->simulated && bt->paired_count > 0 ? now_ms + 800U : 0; /* they come back by themselves */
    say(bt, enabled ? _("Bluetooth on.") : _("Bluetooth off: devices disconnected, pairings kept."));
}

static bool valid_text(const char *s, size_t size)
{
    size_t n = s != NULL ? strnlen(s, size) : size;
    if (n == 0 || n >= size)
        return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)s[i] < 0x20)
            return false;
    return true;
}

static bool valid_address(const char *a)
{
    if (a == NULL || strlen(a) != MESHCORE_BT_ADDRESS_SIZE - 1)
        return false;
    for (int i = 0; i < 17; ++i) {
        char c = a[i];
        bool hex = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
        if (i % 3 == 2 ? c != ':' : !hex)
            return false;
    }
    return true;
}

bool meshcore_bt_found(meshcore_bt_t *bt, const char *name, const char *address, meshcore_bt_kind_t kind, int rssi)
{
    if (bt == NULL || !bt->enabled || !bt->scanning || !valid_text(name, MESHCORE_BT_NAME_SIZE) ||
        !valid_address(address) || (unsigned int)kind > MESHCORE_BT_OTHER)
        return false;
    meshcore_bt_device_t *d = found_by(bt, address);
    if (d == NULL) {
        if (bt->found_count >= MESHCORE_BT_MAX_FOUND)
            return false;
        d = &bt->found[bt->found_count++];
        memset(d, 0, sizeof(*d));
    }
    snprintf(d->name, sizeof(d->name), "%s", name);
    snprintf(d->address, sizeof(d->address), "%s", address);
    d->kind = kind;
    d->rssi = rssi < -127 ? -127 : rssi > 0 ? 0 : rssi;
    meshcore_bt_device_t *p = paired_by(bt, address);
    d->state = p != NULL ? p->state : MESHCORE_BT_SEEN;
    return true;
}

bool meshcore_bt_scan(meshcore_bt_t *bt, uint32_t now_ms)
{
    if (bt == NULL || !bt->enabled)
        return false;
    bt->scanning = true;
    bt->found_count = 0;
    bt->scan_until = now_ms + MESHCORE_BT_SCAN_MS;
    bt->sim_shown = 0;
    bt->sim_next = now_ms + PRETEND_EVERY_MS;
    say(bt, _("Searching for nearby keyboards and mice…"));
    return true;
}

bool meshcore_bt_pair(meshcore_bt_t *bt, size_t index, uint32_t now_ms)
{
    if (bt == NULL || !bt->enabled || index >= bt->found_count || bt->pairing[0] != '\0')
        return false;
    meshcore_bt_device_t *d = &bt->found[index];
    if (d->kind == MESHCORE_BT_OTHER) {
        d->state = MESHCORE_BT_REFUSED;
        say(bt, _("Only keyboards and mice are supported."));
        return false;
    }
    if (paired_by(bt, d->address) != NULL)
        return false;
    if (bt->paired_count >= MESHCORE_BT_MAX_PAIRED) {
        say(bt, _("Four paired devices at most: forget one first."));
        return false;
    }
    d->state = MESHCORE_BT_PAIRING;
    snprintf(bt->pairing, sizeof(bt->pairing), "%s", d->address);
    bt->pair_due = now_ms + MESHCORE_BT_PAIR_MS;
    char text[96];
    snprintf(text, sizeof(text), _("Pairing %s…"), d->name);
    say(bt, text);
    return true;
}

bool meshcore_bt_pair_result(meshcore_bt_t *bt, const char *address, bool ok)
{
    if (bt == NULL || address == NULL || strcmp(bt->pairing, address) != 0)
        return false;
    bt->pairing[0] = '\0';
    meshcore_bt_device_t *d = found_by(bt, address);
    if (d == NULL)
        return true;
    char text[96];
    if (ok && bt->paired_count < MESHCORE_BT_MAX_PAIRED) {
        d->state = MESHCORE_BT_CONNECTED;
        bt->paired[bt->paired_count++] = *d;
        snprintf(text, sizeof(text), _("%s connected."), d->name);
    } else {
        d->state = MESHCORE_BT_REFUSED;
        snprintf(text, sizeof(text), _("Pairing with %s failed."), d->name);
    }
    say(bt, text);
    return true;
}

bool meshcore_bt_set_connected(meshcore_bt_t *bt, const char *address, bool connected)
{
    meshcore_bt_device_t *p = bt != NULL && address != NULL ? paired_by(bt, address) : NULL;
    if (p == NULL || (connected && !bt->enabled))
        return false;
    p->state = connected ? MESHCORE_BT_CONNECTED : MESHCORE_BT_AWAY;
    meshcore_bt_device_t *f = found_by(bt, address);
    if (f != NULL)
        f->state = p->state;
    return true;
}

bool meshcore_bt_forget(meshcore_bt_t *bt, size_t index)
{
    if (bt == NULL || index >= bt->paired_count)
        return false;
    meshcore_bt_device_t *f = found_by(bt, bt->paired[index].address);
    if (f != NULL)
        f->state = MESHCORE_BT_SEEN;
    char text[96];
    snprintf(text, sizeof(text), _("%s forgotten."), bt->paired[index].name);
    memmove(&bt->paired[index], &bt->paired[index + 1], (bt->paired_count - index - 1U) * sizeof(bt->paired[0]));
    --bt->paired_count;
    memset(&bt->paired[bt->paired_count], 0, sizeof(bt->paired[0]));
    say(bt, text);
    return true;
}

bool meshcore_bt_advance(meshcore_bt_t *bt, uint32_t now_ms)
{
    if (bt == NULL || !bt->enabled)
        return false;
    bool changed = false;
    if (bt->simulated) {
        if (bt->scanning && bt->sim_shown < PRETEND_COUNT && due(now_ms, bt->sim_next)) {
            unsigned int i = bt->sim_shown++;
            meshcore_bt_found(bt, pretend[i].name, pretend[i].address, pretend[i].kind, pretend[i].rssi);
            bt->sim_next = now_ms + PRETEND_EVERY_MS;
            changed = true;
        }
        if (bt->pairing[0] != '\0' && due(now_ms, bt->pair_due)) {
            char address[MESHCORE_BT_ADDRESS_SIZE];
            snprintf(address, sizeof(address), "%s", bt->pairing);
            meshcore_bt_pair_result(bt, address, true);
            changed = true;
        }
        if (bt->sim_reconnect != 0 && due(now_ms, bt->sim_reconnect)) { /* reconnection after power on */
            bt->sim_reconnect = 0;
            for (size_t i = 0; i < bt->paired_count; ++i)
                if (bt->paired[i].state == MESHCORE_BT_AWAY) {
                    bt->paired[i].state = MESHCORE_BT_CONNECTED;
                    changed = true;
                }
        }
    }
    if (bt->scanning && due(now_ms, bt->scan_until)) {
        bt->scanning = false;
        bt->sim_next = 0;
        char text[96];
        snprintf(text, sizeof(text), bt->found_count ? _("Search done: %u device%s.") : _("Search done: nothing found."),
                 (unsigned int)bt->found_count, meshcore_i18n_plural_s(bt->found_count > 1));
        say(bt, text);
        changed = true;
    }
    return changed;
}

unsigned int meshcore_bt_connected(const meshcore_bt_t *bt, meshcore_bt_kind_t kind)
{
    unsigned int n = 0;
    for (size_t i = 0; bt != NULL && i < bt->paired_count; ++i)
        if (bt->paired[i].kind == kind && bt->paired[i].state == MESHCORE_BT_CONNECTED)
            ++n;
    return n;
}

const char *meshcore_bt_kind_name(meshcore_bt_kind_t kind)
{
    return kind == MESHCORE_BT_KEYBOARD ? _("Keyboard") : kind == MESHCORE_BT_MOUSE ? _("Mouse") : _("Other device");
}

const char *meshcore_bt_state_name(meshcore_bt_state_t state)
{
    switch (state) {
    case MESHCORE_BT_PAIRING:
        return _("pairing…");
    case MESHCORE_BT_CONNECTED:
        return _("connected");
    case MESHCORE_BT_AWAY:
        return _("paired, out of range");
    case MESHCORE_BT_REFUSED:
        return _("refused");
    default:
        return _("found");
    }
}
