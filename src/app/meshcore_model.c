#include "meshcore_model.h"
#include "meshcore_attr.h"
#include "meshcore_attr.h"
#include <stdio.h>
#include <string.h>

static const uint32_t bandwidths[] = {7800, 10400, 15600, 20800, 31250, 41700, 62500, 125000, 250000, 500000};

/* Bounded length; returns size when no NUL is found within it. */
static size_t bounded_length(const char *text, size_t size)
{
    size_t n = 0;
    while (n < size && text[n] != '\0')
        ++n;
    return n;
}

/* Strict UTF-8: no overlong forms, surrogates, code points above U+10FFFF
 * or C0/DEL control characters. Names arrive from the radio later on. */
static bool utf8_valid(const unsigned char *s, size_t length)
{
    size_t i = 0;
    while (i < length) {
        unsigned char c = s[i];
        if (c < 0x80) {
            if (c < 0x20 || c == 0x7F)
                return false;
            ++i;
            continue;
        }
        size_t extra;
        uint32_t cp, min;
        if (c >= 0xC2 && c <= 0xDF) {
            extra = 1;
            cp = c & 0x1FU;
            min = 0x80;
        } else if (c >= 0xE0 && c <= 0xEF) {
            extra = 2;
            cp = c & 0x0FU;
            min = 0x800;
        } else if (c >= 0xF0 && c <= 0xF4) {
            extra = 3;
            cp = c & 0x07U;
            min = 0x10000;
        } else
            return false;
        if (length - i <= extra)
            return false;
        for (size_t k = 1; k <= extra; ++k) {
            if ((s[i + k] & 0xC0U) != 0x80U)
                return false;
            cp = (cp << 6) | (s[i + k] & 0x3FU);
        }
        if (cp < min || cp > 0x10FFFFUL || (cp >= 0xD800 && cp <= 0xDFFF))
            return false;
        i += extra + 1;
    }
    return true;
}

static bool text_valid(const char *text, size_t size)
{
    if (text == NULL)
        return false;
    size_t length = bounded_length(text, size);
    return length < size && utf8_valid((const unsigned char *)text, length);
}

bool meshcore_model_name_valid(const char *name) { return text_valid(name, MESHCORE_MODEL_NAME_SIZE); }
bool meshcore_model_text_valid(const char *text)
{
    return text_valid(text, MESHCORE_MODEL_TEXT_SIZE) && text[0] != '\0';
}

bool meshcore_model_radio_valid(const meshcore_radio_config_t *r)
{
    if (r == NULL)
        return false;
    /* SX126x tuning range; regional limits belong to the settings layer. */
    if (r->frequency_hz < 150000000UL || r->frequency_hz > 960000000UL)
        return false;
    bool bandwidth = false;
    for (size_t i = 0; i < sizeof(bandwidths) / sizeof(bandwidths[0]); ++i)
        bandwidth = bandwidth || r->bandwidth_hz == bandwidths[i];
    if (!bandwidth || r->spreading_factor < 5 || r->spreading_factor > 12 || r->coding_rate < 5 ||
        r->coding_rate > 8)
        return false;
    if (r->has_tx_power && (r->tx_power_dbm < -9 || r->tx_power_dbm > 22))
        return false;
    return text_valid(r->preset, MESHCORE_MODEL_PRESET_SIZE);
}

bool meshcore_model_device_valid(const meshcore_device_status_t *d)
{
    if (d == NULL || (unsigned int)d->wifi > (unsigned int)MESHCORE_WIFI_CONNECTED)
        return false;
    if (d->has_clock && (d->hour > 23 || d->minute > 59))
        return false;
    if (d->has_wifi_rssi && (d->wifi != MESHCORE_WIFI_CONNECTED || d->wifi_rssi_dbm > 0 || d->wifi_rssi_dbm < -127))
        return false;
    return !d->has_battery || d->battery_percent <= 100;
}

/* Copy with every field that has no meaning cleared, so equality is exact. */
static meshcore_device_status_t normalized(const meshcore_device_status_t *d)
{
    meshcore_device_status_t n;
    memset(&n, 0, sizeof(n));
    n.has_clock = d->has_clock;
    if (d->has_clock) {
        n.hour = d->hour;
        n.minute = d->minute;
    }
    n.wifi = d->wifi;
    n.has_wifi_rssi = d->has_wifi_rssi;
    if (d->has_wifi_rssi)
        n.wifi_rssi_dbm = d->wifi_rssi_dbm;
    n.has_battery = d->has_battery;
    if (d->has_battery) {
        n.battery_percent = d->battery_percent;
        n.charging = d->charging;
    }
    n.external_power = d->external_power || n.charging; /* charging implies a cable */
    return n;
}

static bool same_device(const meshcore_device_status_t *a, const meshcore_device_status_t *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    return a->has_clock == b->has_clock && a->hour == b->hour && a->minute == b->minute && a->wifi == b->wifi &&
           a->has_wifi_rssi == b->has_wifi_rssi && a->wifi_rssi_dbm == b->wifi_rssi_dbm &&
           a->has_battery == b->has_battery && a->battery_percent == b->battery_percent &&
           a->charging == b->charging && a->external_power == b->external_power;
}

static bool key_valid(const uint8_t *key)
{
    if (key == NULL)
        return false;
    for (size_t i = 0; i < MESHCORE_MODEL_KEY_PREFIX; ++i)
        if (key[i] != 0)
            return true;
    return false;
}

static bool node_valid(const meshcore_node_t *n)
{
    if (n == NULL || !key_valid(n->key) || !meshcore_model_name_valid(n->name))
        return false;
    if ((unsigned int)n->type > (unsigned int)MESHCORE_NODE_SENSOR)
        return false;
    if (n->has_signal && (n->rssi_dbm < -200 || n->rssi_dbm > 30 || n->snr_tenth_db < -400 ||
                          n->snr_tenth_db > 400))
        return false;
    if (n->has_location && (n->latitude_e6 < -90000000L || n->latitude_e6 > 90000000L ||
                            n->longitude_e6 < -180000000L || n->longitude_e6 > 180000000L))
        return false;
    return !n->has_battery || n->battery_percent <= 100;
}

static bool writable(const meshcore_model_t *m) { return m != NULL && m->notify_depth == 0; }

static void notify(meshcore_model_t *m)
{
    ++m->revision;
    /* Iterate over a copy: a listener may unsubscribe itself. */
    struct {
        meshcore_model_listener_t callback;
        void *user_data;
    } copy[MESHCORE_MODEL_MAX_LISTENERS];
    memcpy(copy, m->listeners, sizeof(copy));
    ++m->notify_depth;
    for (size_t i = 0; i < MESHCORE_MODEL_MAX_LISTENERS; ++i)
        if (copy[i].callback != NULL)
            copy[i].callback(m, copy[i].user_data);
    --m->notify_depth;
}

static void record(meshcore_model_t *m, meshcore_event_type_t type, const uint8_t *key,
                   meshcore_link_state_t link, uint32_t now_ms)
{
    meshcore_event_t *e = &m->events[m->event_next];
    memset(e, 0, sizeof(*e));
    e->time_ms = now_ms;
    e->type = type;
    e->link = link;
    if (key != NULL)
        memcpy(e->key, key, MESHCORE_MODEL_KEY_PREFIX);
    m->event_next = (m->event_next + 1) % MESHCORE_MODEL_MAX_EVENTS;
    if (m->event_count < MESHCORE_MODEL_MAX_EVENTS)
        ++m->event_count;
}

void meshcore_model_init(meshcore_model_t *m)
{
    if (m == NULL)
        return;
    memset(m, 0, sizeof(*m));
    m->link = MESHCORE_LINK_DISCONNECTED;
    /* CORE5 default, also the companion firmware's: add every node heard. */
    m->autoadd.manual = false;
    m->autoadd.config = MESHCORE_AUTOADD_ALL_TYPES;
    m->autoadd.max_hops = 0;
    m->autoadd_queued = true;
}

void meshcore_model_clear(meshcore_model_t *m)
{
    if (!writable(m))
        return;
    uint32_t revision = m->revision;
    struct {
        meshcore_model_listener_t callback;
        void *user_data;
    } keep[MESHCORE_MODEL_MAX_LISTENERS];
    memcpy(keep, m->listeners, sizeof(keep));
    /* 0.9.49: what was learned of the nodes stays (it is about them, not
     * about this radio); only the emergency wipe clears it. */
    static meshcore_node_details_t details[MESHCORE_MODEL_MAX_DETAILS] MESHCORE_PSRAM_BSS;
    size_t detail_count = m->detail_count;
    uint32_t generation = m->detail_generation, wall = m->wall_epoch, wall_ms = m->wall_epoch_ms;
    memcpy(details, m->details, detail_count * sizeof(details[0]));
    meshcore_model_init(m);
    memcpy(m->listeners, keep, sizeof(m->listeners));
    memcpy(m->details, details, detail_count * sizeof(details[0]));
    m->detail_count = detail_count;
    m->detail_generation = generation;
    m->wall_epoch = wall;
    m->wall_epoch_ms = wall_ms;
    m->revision = revision;
    notify(m);
}

bool meshcore_model_subscribe(meshcore_model_t *m, meshcore_model_listener_t callback, void *user_data)
{
    if (m == NULL || callback == NULL)
        return false;
    size_t free_slot = MESHCORE_MODEL_MAX_LISTENERS;
    for (size_t i = 0; i < MESHCORE_MODEL_MAX_LISTENERS; ++i) {
        if (m->listeners[i].callback == callback && m->listeners[i].user_data == user_data)
            return false;
        if (m->listeners[i].callback == NULL && free_slot == MESHCORE_MODEL_MAX_LISTENERS)
            free_slot = i;
    }
    if (free_slot == MESHCORE_MODEL_MAX_LISTENERS)
        return false;
    m->listeners[free_slot].callback = callback;
    m->listeners[free_slot].user_data = user_data;
    return true;
}

bool meshcore_model_unsubscribe(meshcore_model_t *m, meshcore_model_listener_t callback, void *user_data)
{
    if (m == NULL || callback == NULL)
        return false;
    for (size_t i = 0; i < MESHCORE_MODEL_MAX_LISTENERS; ++i)
        if (m->listeners[i].callback == callback && m->listeners[i].user_data == user_data) {
            m->listeners[i].callback = NULL;
            m->listeners[i].user_data = NULL;
            return true;
        }
    return false;
}

bool meshcore_model_set_simulated(meshcore_model_t *m, bool simulated)
{
    if (!writable(m))
        return false;
    if (m->simulated != simulated) {
        m->simulated = simulated;
        notify(m);
    }
    return true;
}

bool meshcore_model_set_self_name(meshcore_model_t *m, const char *name)
{
    if (!writable(m) || !meshcore_model_name_valid(name))
        return false;
    if (strcmp(m->self_name, name) != 0) {
        strcpy(m->self_name, name); /* length checked by name_valid */
        notify(m);
    }
    return true;
}

bool meshcore_model_set_radio(meshcore_model_t *m, const meshcore_radio_config_t *radio)
{
    if (!writable(m) || !meshcore_model_radio_valid(radio))
        return false;
    m->radio = *radio;
    m->has_radio = true;
    notify(m);
    return true;
}

bool meshcore_model_clear_radio(meshcore_model_t *m)
{
    if (!writable(m))
        return false;
    if (m->has_radio) {
        memset(&m->radio, 0, sizeof(m->radio));
        m->has_radio = false;
        notify(m);
    }
    return true;
}

bool meshcore_model_device_equal(const meshcore_device_status_t *a, const meshcore_device_status_t *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    meshcore_device_status_t x = normalized(a), y = normalized(b);
    return same_device(&x, &y);
}

bool meshcore_model_set_device(meshcore_model_t *m, const meshcore_device_status_t *device)
{
    if (!writable(m) || !meshcore_model_device_valid(device))
        return false;
    meshcore_device_status_t next = normalized(device);
    if (m->wifi_owned) {
        next.wifi = m->own_wifi;
        next.has_wifi_rssi = m->own_has_rssi;
        next.wifi_rssi_dbm = m->own_rssi;
        next = normalized(&next);
    }
    if (!same_device(&m->device, &next)) {
        m->device = next;
        notify(m);
    }
    return true;
}

bool meshcore_model_set_wifi(meshcore_model_t *m, meshcore_wifi_state_t wifi, bool has_rssi, int8_t rssi)
{
    if (!writable(m) || (unsigned int)wifi > (unsigned int)MESHCORE_WIFI_CONNECTED || rssi > 0)
        return false;
    m->wifi_owned = true;
    m->own_wifi = wifi;
    m->own_has_rssi = has_rssi && wifi == MESHCORE_WIFI_CONNECTED;
    m->own_rssi = rssi;
    meshcore_device_status_t d = m->device;
    return meshcore_model_set_device(m, &d);
}

bool meshcore_model_set_link(meshcore_model_t *m, meshcore_link_state_t link, uint32_t now_ms)
{
    if (!writable(m) || (unsigned int)link > (unsigned int)MESHCORE_LINK_ERROR)
        return false;
    if (m->link != link) {
        m->link = link;
        record(m, MESHCORE_EVENT_LINK, NULL, link, now_ms);
        notify(m);
    }
    return true;
}

/* a heard after b: wrap-safe while the two are less than ~24 days apart;
 * equal times fall back to the order in which they were recorded. */
static bool heard_after(const meshcore_model_t *m, size_t a, size_t b)
{
    int32_t delta = (int32_t)(m->nodes[a].last_heard_ms - m->nodes[b].last_heard_ms);
    return delta != 0 ? delta > 0 : m->heard_order[a] > m->heard_order[b];
}

static size_t node_index(const meshcore_model_t *m, const uint8_t *key)
{
    for (size_t i = 0; i < m->node_count; ++i)
        if (memcmp(m->nodes[i].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return i;
    return MESHCORE_MODEL_MAX_NODES;
}

/* Slot of this key: its own, a free one, or the node heard least recently. */
static size_t node_slot(meshcore_model_t *m, const uint8_t *key)
{
    size_t i = node_index(m, key);
    if (i == MESHCORE_MODEL_MAX_NODES) {
        if (m->node_count < MESHCORE_MODEL_MAX_NODES)
            i = m->node_count++;
        else {
            i = 0;
            for (size_t k = 1; k < m->node_count; ++k)
                if (heard_after(m, i, k))
                    i = k;
        }
    }
    return i;
}

static size_t detail_index(const meshcore_model_t *m, const uint8_t *key)
{
    for (size_t i = 0; i < m->detail_count; ++i)
        if (memcmp(m->details[i].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return i;
    return MESHCORE_MODEL_MAX_DETAILS;
}

/* 0.9.49: a node shown without a name or a position takes those it
 * advertised before (kept in its details, also across restarts). */
static void node_from_details(const meshcore_model_t *m, meshcore_node_t *n)
{
    size_t d = detail_index(m, n->key);
    if (d == MESHCORE_MODEL_MAX_DETAILS)
        return;
    const meshcore_node_details_t *e = &m->details[d];
    if (n->name[0] == '\0' && e->name[0] != '\0')
        memcpy(n->name, e->name, sizeof(n->name));
    if (!n->has_location && e->has_location) {
        n->has_location = true;
        n->latitude_e6 = e->latitude_e6;
        n->longitude_e6 = e->longitude_e6;
    }
    if (n->type == MESHCORE_NODE_UNKNOWN)
        n->type = e->type;
}

/* And what a repeater, room or sensor advertises is kept in its details
 * (people's positions are not kept). */
static void details_from_node(meshcore_model_t *m, const meshcore_node_t *n)
{
    if (n->type != MESHCORE_NODE_REPEATER && n->type != MESHCORE_NODE_ROOM && n->type != MESHCORE_NODE_SENSOR)
        return;
    if (!n->has_location && n->name[0] == '\0')
        return;
    meshcore_node_details_t *e = meshcore_model_details_edit(m, n->key, true);
    if (e == NULL)
        return;
    bool changed = e->type != n->type;
    e->type = n->type;
    if (n->name[0] != '\0' && strcmp(e->name, n->name) != 0) {
        memcpy(e->name, n->name, sizeof(e->name));
        changed = true;
    }
    if (n->has_location && (!e->has_location || e->latitude_e6 != n->latitude_e6 || e->longitude_e6 != n->longitude_e6)) {
        e->has_location = true;
        e->latitude_e6 = n->latitude_e6;
        e->longitude_e6 = n->longitude_e6;
        changed = true;
    }
    if (changed) {
        uint32_t now = meshcore_model_wall_epoch(m, n->last_heard_ms);
        if (now != 0)
            e->learned_epoch = now;
        ++m->detail_generation;
    }
}

bool meshcore_model_heard_node(meshcore_model_t *m, const meshcore_node_t *node)
{
    if (!writable(m) || !node_valid(node))
        return false;
    size_t i = node_slot(m, node->key);
    m->nodes[i] = *node;
    node_from_details(m, &m->nodes[i]);
    details_from_node(m, &m->nodes[i]);
    for (size_t d = 0; m->nodes[i].name[0] != '\0' && d < m->discovered_count; ++d) /* 0.9.49: the DISCOVER list too */
        if (memcmp(m->discovered[d].key, node->key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            memcpy(m->discovered[d].name, m->nodes[i].name, sizeof(m->discovered[d].name));
    m->heard_order[i] = ++m->heard_counter;
    record(m, MESHCORE_EVENT_ADVERT, node->key, m->link, node->last_heard_ms);
    notify(m);
    return true;
}

bool meshcore_model_set_node_name(meshcore_model_t *m, const uint8_t *key, const char *name)
{
    if (!writable(m) || key == NULL || name == NULL || name[0] == '\0' || !meshcore_model_name_valid(name))
        return false;
    size_t i = node_index(m, key);
    if (i == MESHCORE_MODEL_MAX_NODES)
        return false;
    if (strcmp(m->nodes[i].name, name) == 0)
        return false; /* nothing new */
    memcpy(m->nodes[i].name, name, strlen(name) + 1U);
    for (size_t d = 0; d < m->discovered_count; ++d) /* the DISCOVER list names it too */
        if (memcmp(m->discovered[d].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            memcpy(m->discovered[d].name, name, strlen(name) + 1U);
    notify(m);
    return true;
}

/* ---- Names given by the user (0.9.44) ----------------------------------------------------- */

static size_t alias_index(const meshcore_model_t *m, const uint8_t *key)
{
    for (size_t i = 0; i < m->alias_count; ++i)
        if (memcmp(m->aliases[i].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return i;
    return MESHCORE_MODEL_MAX_ALIASES;
}

bool meshcore_model_set_alias(meshcore_model_t *m, const uint8_t *key, const char *name)
{
    if (!writable(m) || key == NULL || !key_valid(key))
        return false;
    bool remove = name == NULL || name[0] == '\0';
    if (!remove && !meshcore_model_name_valid(name))
        return false;
    for (const unsigned char *p = (const unsigned char *)name; !remove && *p != '\0'; ++p)
        if (*p < 0x20U || *p == 0x7FU)
            return false; /* one line of names.txt */
    size_t i = alias_index(m, key);
    if (remove) {
        if (i == MESHCORE_MODEL_MAX_ALIASES)
            return false;
        memmove(&m->aliases[i], &m->aliases[i + 1], (m->alias_count - i - 1U) * sizeof(m->aliases[0]));
        --m->alias_count;
    } else if (i < MESHCORE_MODEL_MAX_ALIASES) {
        if (strcmp(m->aliases[i].name, name) == 0)
            return false;
        memcpy(m->aliases[i].name, name, strlen(name) + 1U);
    } else {
        if (m->alias_count >= MESHCORE_MODEL_MAX_ALIASES)
            return false;
        meshcore_alias_t *a = &m->aliases[m->alias_count++];
        memset(a, 0, sizeof(*a));
        memcpy(a->key, key, MESHCORE_MODEL_KEY_PREFIX);
        memcpy(a->name, name, strlen(name) + 1U);
    }
    ++m->alias_generation;
    notify(m);
    return true;
}

const char *meshcore_model_alias(const meshcore_model_t *m, const uint8_t *key)
{
    if (m == NULL || key == NULL)
        return NULL;
    size_t i = alias_index(m, key);
    return i < MESHCORE_MODEL_MAX_ALIASES ? m->aliases[i].name : NULL;
}

size_t meshcore_model_alias_count(const meshcore_model_t *m) { return m ? m->alias_count : 0; }

const meshcore_alias_t *meshcore_model_alias_at(const meshcore_model_t *m, size_t index)
{
    return m != NULL && index < m->alias_count ? &m->aliases[index] : NULL;
}

uint32_t meshcore_model_alias_generation(const meshcore_model_t *m) { return m ? m->alias_generation : 0; }

void meshcore_model_clear_aliases(meshcore_model_t *m)
{
    if (!writable(m) || m->alias_count == 0)
        return;
    memset(m->aliases, 0, sizeof(m->aliases));
    m->alias_count = 0;
    ++m->alias_generation;
    notify(m);
}

const char *meshcore_model_node_name(const meshcore_model_t *m, const meshcore_node_t *node)
{
    if (node == NULL)
        return "";
    const char *alias = meshcore_model_alias(m, node->key);
    return alias != NULL ? alias : node->name;
}

const char *meshcore_model_conversation_name(const meshcore_model_t *m, const meshcore_conversation_t *c)
{
    if (c == NULL)
        return "";
    if (m == NULL || c->type == MESHCORE_CONVERSATION_CHANNEL)
        return c->name;
    const char *alias = meshcore_model_alias(m, c->key);
    if (alias != NULL)
        return alias;
    size_t i = node_index(m, c->key); /* the name as advertised now (renamed by its owner) */
    return i < MESHCORE_MODEL_MAX_NODES && m->nodes[i].name[0] != '\0' ? m->nodes[i].name : c->name;
}

const char *meshcore_model_sender_name(const meshcore_model_t *m, const char *sender)
{
    if (sender == NULL)
        return "";
    if (m == NULL || m->alias_count == 0 || sender[0] == '\0')
        return sender;
    for (size_t i = 0; i < m->node_count; ++i)
        if (strcmp(m->nodes[i].name, sender) == 0) {
            const char *alias = meshcore_model_alias(m, m->nodes[i].key);
            if (alias != NULL)
                return alias;
        }
    return sender;
}

static bool busy(meshcore_action_state_t state);

/* ---- Stage 2 options --------------------------------------------------------------------- */

bool meshcore_model_set_path_hash_mode(meshcore_model_t *m, uint8_t mode)
{
    if (!writable(m) || mode >= MESHCORE_PATH_HASH_MODES)
        return false;
    if (m->has_path_hash_mode && m->path_hash_mode == mode)
        return true;
    m->path_hash_mode = mode;
    m->has_path_hash_mode = true;
    notify(m);
    return true;
}

static bool location_valid(const meshcore_advert_location_t *l)
{
    return l != NULL && l->latitude_e6 >= -90000000L && l->latitude_e6 <= 90000000L &&
           l->longitude_e6 >= -180000000L && l->longitude_e6 <= 180000000L;
}

bool meshcore_model_set_advert_location(meshcore_model_t *m, const meshcore_advert_location_t *l)
{
    if (!writable(m) || !location_valid(l))
        return false;
    if (m->has_advert_location && memcmp(&m->advert_location, l, sizeof(*l)) == 0)
        return true;
    m->advert_location = *l;
    m->has_advert_location = true;
    notify(m);
    return true;
}

bool meshcore_model_path_hash_mode(const meshcore_model_t *m, uint8_t *mode)
{
    if (m == NULL || !m->has_path_hash_mode)
        return false;
    if (mode != NULL)
        *mode = m->path_hash_mode;
    return true;
}

const meshcore_advert_location_t *meshcore_model_advert_location(const meshcore_model_t *m)
{
    return m != NULL && m->has_advert_location ? &m->advert_location : NULL;
}

bool meshcore_model_request_path_hash_mode(meshcore_model_t *m, uint8_t mode)
{
    if (!writable(m) || busy(m->path_hash_state) || mode >= MESHCORE_PATH_HASH_MODES)
        return false;
    m->path_hash_request = mode;
    m->path_hash_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_path_hash_mode(meshcore_model_t *m, uint8_t *mode)
{
    if (!writable(m) || m->path_hash_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->path_hash_state = MESHCORE_ACTION_RUNNING;
    if (mode != NULL)
        *mode = m->path_hash_request;
    notify(m);
    return true;
}

bool meshcore_model_path_hash_result(meshcore_model_t *m, bool stored)
{
    if (!writable(m) || m->path_hash_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (stored) {
        m->path_hash_mode = m->path_hash_request;
        m->has_path_hash_mode = true;
    }
    m->path_hash_state = stored ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

meshcore_action_state_t meshcore_model_path_hash_state(const meshcore_model_t *m)
{
    return m ? m->path_hash_state : MESHCORE_ACTION_IDLE;
}

bool meshcore_model_request_advert_location(meshcore_model_t *m, const meshcore_advert_location_t *l)
{
    if (!writable(m) || busy(m->advert_location_state) || !location_valid(l))
        return false;
    m->advert_location_request = *l;
    if (!l->share) /* nothing to give away: the radio forgets the position too */
        m->advert_location_request.latitude_e6 = m->advert_location_request.longitude_e6 = 0;
    m->advert_location_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_advert_location(meshcore_model_t *m, meshcore_advert_location_t *l)
{
    if (!writable(m) || m->advert_location_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->advert_location_state = MESHCORE_ACTION_RUNNING;
    if (l != NULL)
        *l = m->advert_location_request;
    notify(m);
    return true;
}

bool meshcore_model_advert_location_result(meshcore_model_t *m, bool stored)
{
    if (!writable(m) || m->advert_location_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (stored) {
        m->advert_location = m->advert_location_request;
        m->has_advert_location = true;
    }
    m->advert_location_state = stored ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

meshcore_action_state_t meshcore_model_advert_location_state(const meshcore_model_t *m)
{
    return m ? m->advert_location_state : MESHCORE_ACTION_IDLE;
}

bool meshcore_model_request_favourite(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                      bool favourite)
{
    if (!writable(m) || busy(m->favourite_state) || key == NULL)
        return false;
    const meshcore_node_t *n = meshcore_model_find_node(m, key);
    if (n == NULL || n->pending) /* only the radio's contacts carry the mark */
        return false;
    memcpy(m->favourite_key, key, MESHCORE_MODEL_KEY_PREFIX);
    m->favourite_request = favourite;
    m->favourite_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_favourite(meshcore_model_t *m, uint8_t key[MESHCORE_MODEL_KEY_PREFIX], bool *favourite)
{
    if (!writable(m) || m->favourite_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->favourite_state = MESHCORE_ACTION_RUNNING;
    if (key != NULL)
        memcpy(key, m->favourite_key, MESHCORE_MODEL_KEY_PREFIX);
    if (favourite != NULL)
        *favourite = m->favourite_request;
    notify(m);
    return true;
}

bool meshcore_model_favourite_result(meshcore_model_t *m, bool stored)
{
    if (!writable(m) || m->favourite_state != MESHCORE_ACTION_RUNNING)
        return false;
    for (size_t i = 0; stored && i < m->node_count; ++i)
        if (memcmp(m->nodes[i].key, m->favourite_key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            m->nodes[i].favourite = m->favourite_request;
    m->favourite_state = stored ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

meshcore_action_state_t meshcore_model_favourite_state(const meshcore_model_t *m)
{
    return m ? m->favourite_state : MESHCORE_ACTION_IDLE;
}

bool meshcore_model_request_radio_stats(meshcore_model_t *m)
{
    if (!writable(m) || busy(m->radio_stats_state))
        return false;
    m->radio_stats_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_radio_stats(meshcore_model_t *m)
{
    if (!writable(m) || m->radio_stats_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->radio_stats_state = MESHCORE_ACTION_RUNNING;
    notify(m);
    return true;
}

bool meshcore_model_radio_stats_result(meshcore_model_t *m, const meshcore_radio_stats_t *stats)
{
    if (!writable(m) || m->radio_stats_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (stats != NULL) {
        m->radio_stats = *stats;
        m->has_radio_stats = true;
    }
    m->radio_stats_state = stats != NULL ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

const meshcore_radio_stats_t *meshcore_model_radio_stats(const meshcore_model_t *m)
{
    return m != NULL && m->has_radio_stats ? &m->radio_stats : NULL;
}

meshcore_action_state_t meshcore_model_radio_stats_state(const meshcore_model_t *m)
{
    return m ? m->radio_stats_state : MESHCORE_ACTION_IDLE;
}

bool meshcore_model_new_contact(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX], uint32_t now_ms)
{
    if (!writable(m) || key == NULL || !key_valid(key))
        return false;
    ++m->new_contacts;
    memcpy(m->new_contact_key, key, MESHCORE_MODEL_KEY_PREFIX);
    record(m, MESHCORE_EVENT_NEW_CONTACT, key, m->link, now_ms);
    notify(m);
    return true;
}

uint32_t meshcore_model_new_contact_count(const meshcore_model_t *m) { return m ? m->new_contacts : 0U; }

const uint8_t *meshcore_model_last_new_contact(const meshcore_model_t *m)
{
    return m != NULL && m->new_contacts > 0 ? m->new_contact_key : NULL;
}

bool meshcore_model_push_event(meshcore_model_t *m, meshcore_event_type_t type, const uint8_t *key,
                               uint32_t now_ms)
{
    if (!writable(m) || (type != MESHCORE_EVENT_MESSAGE_RECEIVED && type != MESHCORE_EVENT_MESSAGE_SENT &&
                         type != MESHCORE_EVENT_MESSAGE_FAILED))
        return false;
    if (key != NULL && !key_valid(key))
        return false;
    record(m, type, key, m->link, now_ms);
    notify(m);
    return true;
}

static meshcore_message_t *slot(meshcore_conversation_t *c, size_t index);

/* Channel messages sent and tracked, without a relay after the wait: the
 * provider would have heard one if a repeater had passed it on. */
static bool mark_unrelayed(meshcore_model_t *m)
{
    bool changed = false;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        meshcore_conversation_t *c = &m->conversations[i];
        if (c->type != MESHCORE_CONVERSATION_CHANNEL)
            continue;
        for (size_t k = 0; k < c->count; ++k) {
            meshcore_message_t *msg = slot(c, k);
            if (msg->relays_tracked && !msg->unrelayed && msg->relays == 0 && msg->status == MESHCORE_MESSAGE_SENT &&
                m->now_ms - msg->time_ms >= MESHCORE_MODEL_RELAY_WAIT_MS) {
                msg->unrelayed = true;
                changed = true;
            }
        }
    }
    return changed;
}

bool meshcore_model_set_time(meshcore_model_t *m, uint32_t now_ms)
{
    if (!writable(m))
        return false;
    bool step = !m->has_now || now_ms / 10000U != m->now_ms / 10000U;
    m->now_ms = now_ms;
    m->has_now = true;
    if (mark_unrelayed(m) || step)
        notify(m);
    return true;
}

static bool busy(meshcore_action_state_t state)
{
    return state == MESHCORE_ACTION_QUEUED || state == MESHCORE_ACTION_RUNNING;
}

bool meshcore_model_request_advert(meshcore_model_t *m, meshcore_advert_scope_t scope)
{
    if (!writable(m) || busy(m->advert_state) || (scope != MESHCORE_ADVERT_ZERO_HOP && scope != MESHCORE_ADVERT_FLOOD))
        return false;
    m->advert_state = MESHCORE_ACTION_QUEUED;
    m->advert_scope = scope;
    notify(m);
    return true;
}

bool meshcore_model_take_advert(meshcore_model_t *m, meshcore_advert_scope_t *scope)
{
    if (!writable(m) || m->advert_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->advert_state = MESHCORE_ACTION_RUNNING;
    if (scope != NULL)
        *scope = m->advert_scope;
    notify(m);
    return true;
}

bool meshcore_model_advert_result(meshcore_model_t *m, bool sent, uint32_t now_ms)
{
    if (!writable(m) || m->advert_state != MESHCORE_ACTION_RUNNING)
        return false;
    m->advert_state = sent ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    if (sent) {
        m->self_advert_ms = now_ms;
        m->has_self_advert = true;
        m->self_advert_scope = m->advert_scope;
        m->has_self_advert_scope = true;
    }
    notify(m);
    return true;
}

bool meshcore_model_request_discovery(meshcore_model_t *m)
{
    if (!writable(m) || m->discovery_state == MESHCORE_ACTION_QUEUED)
        return false;
    m->discovery_state = MESHCORE_ACTION_QUEUED;
    memset(m->discovered, 0, sizeof(m->discovered));
    m->discovered_count = 0;
    notify(m);
    return true;
}

bool meshcore_model_take_discovery(meshcore_model_t *m, uint32_t now_ms)
{
    if (!writable(m) || m->discovery_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->discovery_state = MESHCORE_ACTION_RUNNING;
    m->discovery_started_ms = now_ms;
    notify(m);
    return true;
}

bool meshcore_model_discovery_reply(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                    const char *name, meshcore_node_type_t type, int snr_tenth_db, uint32_t now_ms)
{
    if (!writable(m) || m->discovery_state != MESHCORE_ACTION_RUNNING || key == NULL || !key_valid(key) ||
        (name != NULL && !meshcore_model_name_valid(name)) || type < MESHCORE_NODE_UNKNOWN ||
        type > MESHCORE_NODE_SENSOR || snr_tenth_db < INT16_MIN || snr_tenth_db > INT16_MAX)
        return false;
    meshcore_discovered_t *d = NULL;
    for (size_t i = 0; i < m->discovered_count && d == NULL; ++i)
        if (memcmp(m->discovered[i].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            d = &m->discovered[i];
    if (d == NULL) {
        if (m->discovered_count >= MESHCORE_MODEL_MAX_DISCOVERED)
            return false;
        d = &m->discovered[m->discovered_count++];
        memcpy(d->key, key, MESHCORE_MODEL_KEY_PREFIX);
    }
    if (name != NULL && name[0] != '\0')
        memcpy(d->name, name, strlen(name) + 1U);
    d->type = type;
    d->snr_tenth_db = (int16_t)snr_tenth_db;
    d->time_ms = now_ms;
    /* A reply is a packet received just now: a known node is heard again,
     * an unknown one is added (no name before its advert). */
    size_t i = node_index(m, key);
    if (i == MESHCORE_MODEL_MAX_NODES) {
        i = node_slot(m, key);
        meshcore_node_t *n = &m->nodes[i];
        memset(n, 0, sizeof(*n));
        memcpy(n->key, key, MESHCORE_MODEL_KEY_PREFIX);
        if (name != NULL && name[0] != '\0')
            memcpy(n->name, name, strlen(name) + 1U);
        n->type = type;
        n->pending = !meshcore_model_autoadd_allows(m, type, 0);
        node_from_details(m, n); /* 0.9.49: as it advertised before */
        if (d->name[0] == '\0' && n->name[0] != '\0')
            memcpy(d->name, n->name, sizeof(d->name));
    }
    m->nodes[i].last_heard_ms = now_ms;
    m->nodes[i].snr_tenth_db = (int16_t)snr_tenth_db;
    m->heard_order[i] = ++m->heard_counter;
    notify(m);
    return true;
}

bool meshcore_model_end_discovery(meshcore_model_t *m, bool completed, uint32_t now_ms)
{
    (void)now_ms;
    if (!writable(m) || m->discovery_state != MESHCORE_ACTION_RUNNING)
        return false;
    m->discovery_state = completed ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    if (completed)
        m->has_discovery = true;
    notify(m);
    return true;
}

bool meshcore_model_set_self_advert(meshcore_model_t *m, uint32_t time_ms)
{
    if (!writable(m))
        return false;
    m->self_advert_ms = time_ms;
    m->has_self_advert = true;
    m->has_self_advert_scope = false; /* sent by the device itself: scope unknown */
    notify(m);
    return true;
}

bool meshcore_model_set_channel_count(meshcore_model_t *m, uint8_t channels)
{
    if (!writable(m))
        return false;
    if (!m->has_channels || m->channels != channels) {
        m->channels = channels;
        m->has_channels = true;
        notify(m);
    }
    return true;
}

bool meshcore_model_set_self_key(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE])
{
    if (!writable(m) || key == NULL)
        return false;
    bool any = false;
    for (size_t i = 0; i < MESHCORE_MODEL_PUBLIC_KEY_SIZE; ++i)
        any = any || key[i] != 0;
    if (!any)
        return false;
    if (!m->has_self_key || memcmp(m->self_key, key, MESHCORE_MODEL_PUBLIC_KEY_SIZE) != 0) {
        memcpy(m->self_key, key, MESHCORE_MODEL_PUBLIC_KEY_SIZE);
        m->has_self_key = true;
        notify(m);
    }
    return true;
}

bool meshcore_model_set_autoadd(meshcore_model_t *m, const meshcore_autoadd_t *autoadd)
{
    if (!writable(m) || autoadd == NULL || autoadd->max_hops > 64 ||
        (autoadd->config & ~(MESHCORE_AUTOADD_OVERWRITE_OLDEST | MESHCORE_AUTOADD_ALL_TYPES)) != 0)
        return false;
    m->autoadd.manual = autoadd->manual;
    m->autoadd.config = autoadd->config;
    m->autoadd.max_hops = autoadd->max_hops;
    m->autoadd_queued = true;
    notify(m);
    return true;
}

bool meshcore_model_take_autoadd(meshcore_model_t *m, meshcore_autoadd_t *autoadd)
{
    if (!writable(m) || !m->autoadd_queued)
        return false;
    m->autoadd_queued = false;
    if (autoadd != NULL)
        *autoadd = m->autoadd;
    return true;
}

bool meshcore_model_autoadd_allows(const meshcore_model_t *m, meshcore_node_type_t type, unsigned int hops)
{
    if (m == NULL)
        return false;
    if (m->autoadd.max_hops > 0 && hops >= m->autoadd.max_hops)
        return false;
    if (!m->autoadd.manual)
        return true;
    static const uint8_t bits[] = {0, MESHCORE_AUTOADD_CHAT, MESHCORE_AUTOADD_REPEATER, MESHCORE_AUTOADD_ROOM,
                                   MESHCORE_AUTOADD_SENSOR};
    return type > MESHCORE_NODE_UNKNOWN && type <= MESHCORE_NODE_SENSOR && (m->autoadd.config & bits[type]) != 0;
}

bool meshcore_model_mark_read(meshcore_model_t *m)
{
    if (!writable(m))
        return false;
    bool changed = false;
    for (size_t i = 0; i < m->conversation_count; ++i)
        if (m->conversations[i].unread != 0) {
            m->conversations[i].unread = 0;
            changed = true;
        }
    if (changed)
        notify(m);
    return true;
}

/* ---- Conversations and messages ---------------------------------------- */

/* Ring position of the index-th oldest message. */
static size_t ring(const meshcore_conversation_t *c, size_t index)
{
    return (c->first + index) % MESHCORE_MODEL_MAX_MESSAGES;
}

static meshcore_message_t *slot(meshcore_conversation_t *c, size_t index) { return &c->messages[ring(c, index)]; }

static bool locate(const meshcore_model_t *m, uint32_t id, size_t *conversation, size_t *position)
{
    if (m == NULL || id == 0)
        return false;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        const meshcore_conversation_t *c = &m->conversations[i];
        for (size_t k = 0; k < c->count; ++k)
            if (c->messages[ring(c, k)].id == id) {
                *conversation = i;
                *position = ring(c, k);
                return true;
            }
    }
    return false;
}

static meshcore_message_t *find(meshcore_model_t *m, uint32_t id, size_t *conversation)
{
    size_t position = 0;
    return locate(m, id, conversation, &position) ? &m->conversations[*conversation].messages[position] : NULL;
}

/* Appends a cleared message, dropping the oldest when full. */
static meshcore_message_t *append(meshcore_model_t *m, meshcore_conversation_t *c, uint32_t now_ms)
{
    meshcore_message_t *msg;
    if (c->count < MESHCORE_MODEL_MAX_MESSAGES) {
        msg = slot(c, c->count);
        ++c->count;
    } else {
        msg = slot(c, 0);
        c->first = (uint8_t)((c->first + 1U) % MESHCORE_MODEL_MAX_MESSAGES);
    }
    memset(msg, 0, sizeof(*msg));
    if (++m->message_counter == 0) /* ids are never 0 */
        m->message_counter = 1;
    msg->id = m->message_counter;
    msg->time_ms = now_ms;
    c->activity = ++m->activity_counter;
    return msg;
}

bool meshcore_model_add_conversation(meshcore_model_t *m, meshcore_conversation_type_t type, const char *name,
                                     const uint8_t *key, uint8_t channel, size_t *index)
{
    if (!writable(m) || m->conversation_count >= MESHCORE_MODEL_MAX_CONVERSATIONS ||
        (type != MESHCORE_CONVERSATION_CHANNEL && type != MESHCORE_CONVERSATION_DIRECT &&
         type != MESHCORE_CONVERSATION_ROOM) ||
        !meshcore_model_name_valid(name) || name[0] == '\0')
        return false;
    bool channel_type = type == MESHCORE_CONVERSATION_CHANNEL;
    if (!channel_type && (key == NULL || !key_valid(key)))
        return false;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        const meshcore_conversation_t *c = &m->conversations[i];
        if (channel_type ? (c->type == type && c->channel == channel)
                         : (c->type != MESHCORE_CONVERSATION_CHANNEL &&
                            memcmp(c->key, key, MESHCORE_MODEL_KEY_PREFIX) == 0))
            return false;
    }
    meshcore_conversation_t *c = &m->conversations[m->conversation_count];
    memset(c, 0, sizeof(*c));
    c->type = type;
    memcpy(c->name, name, strlen(name) + 1U);
    if (channel_type)
        c->channel = channel;
    else
        memcpy(c->key, key, MESHCORE_MODEL_KEY_PREFIX);
    if (index != NULL)
        *index = m->conversation_count;
    ++m->conversation_count;
    notify(m);
    return true;
}

static uint32_t time_of(uint32_t epoch, uint32_t now_ms, uint32_t now_epoch)
{
    uint32_t age_s = now_epoch > epoch ? now_epoch - epoch : 0U;
    if (age_s > MESHCORE_MODEL_MAX_AGE_S)
        age_s = MESHCORE_MODEL_MAX_AGE_S;
    return now_ms - age_s * 1000U; /* ages are taken modulo 2^32 */
}

bool meshcore_model_restore_messages(meshcore_model_t *m, size_t conversation, const meshcore_message_t *messages,
                                     size_t count, uint16_t unread, uint32_t now_ms, uint32_t now_epoch)
{
    if (!writable(m) || conversation >= m->conversation_count || (count > 0 && messages == NULL))
        return false;
    meshcore_conversation_t *c = &m->conversations[conversation];
    if (count > MESHCORE_MODEL_MAX_MESSAGES)
        count = MESHCORE_MODEL_MAX_MESSAGES;
    /* The newer ones (this session) stay; the oldest restored ones give way. */
    size_t keep = c->count, room = MESHCORE_MODEL_MAX_MESSAGES - keep, skip = count > room ? count - room : 0;
    static meshcore_message_t newer[MESHCORE_MODEL_MAX_MESSAGES] MESHCORE_PSRAM_BSS;
    for (size_t k = 0; k < keep; ++k)
        newer[k] = *slot(c, k);
    c->first = 0;
    c->count = 0;
    for (size_t k = skip; k < count; ++k) {
        const meshcore_message_t *in = &messages[k];
        meshcore_message_t *msg = &c->messages[c->count++];
        *msg = *in;
        if (++m->message_counter == 0)
            m->message_counter = 1;
        msg->id = m->message_counter;
        msg->queued = false;
        msg->restored = true;
        msg->text[MESHCORE_MODEL_TEXT_SIZE - 1U] = '\0';
        msg->sender[MESHCORE_MODEL_NAME_SIZE - 1U] = '\0';
        if (msg->status == MESHCORE_MESSAGE_PENDING)
            msg->status = MESHCORE_MESSAGE_FAILED; /* the restart cut its send short */
        msg->undated = now_epoch == 0;
        msg->time_ms = now_epoch != 0 ? time_of(msg->epoch, now_ms, now_epoch) : now_ms;
    }
    for (size_t k = 0; k < keep; ++k)
        c->messages[c->count++] = newer[k];
    memset(newer, 0, keep * sizeof(newer[0]));
    if (c->unread <= UINT16_MAX - unread)
        c->unread = (uint16_t)(c->unread + unread);
    if (count > skip)
        c->activity = ++m->activity_counter;
    notify(m);
    return true;
}

void meshcore_model_date_messages(meshcore_model_t *m, uint32_t now_ms, uint32_t now_epoch)
{
    if (!writable(m) || now_epoch == 0)
        return;
    bool moved = false;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        meshcore_conversation_t *c = &m->conversations[i];
        for (size_t k = 0; k < c->count; ++k) {
            meshcore_message_t *msg = slot(c, k);
            if (msg->undated) {
                msg->time_ms = msg->epoch != 0 ? time_of(msg->epoch, now_ms, now_epoch)
                                               : now_ms - MESHCORE_MODEL_MAX_AGE_S * 1000U;
                msg->undated = false;
                moved = true;
            } else if (msg->epoch == 0) {
                uint32_t age_ms = now_ms - msg->time_ms;
                msg->epoch = (int32_t)age_ms < 0 ? now_epoch : now_epoch - age_ms / 1000U;
            }
        }
    }
    if (moved)
        notify(m);
}

bool meshcore_model_receive_message(meshcore_model_t *m, size_t conversation, const char *sender, const char *text,
                                    int hops, uint32_t now_ms)
{
    return meshcore_model_receive_message_with(m, conversation, sender, text, hops, NULL, now_ms, NULL);
}

bool meshcore_model_receive_message_with(meshcore_model_t *m, size_t conversation, const char *sender,
                                         const char *text, int hops, const meshcore_reception_t *reception,
                                         uint32_t now_ms, uint32_t *id)
{
    if (!writable(m) || conversation >= m->conversation_count || !meshcore_model_text_valid(text) || hops > 255)
        return false;
    meshcore_conversation_t *c = &m->conversations[conversation];
    bool direct = c->type == MESHCORE_CONVERSATION_DIRECT;
    if (!direct && (!meshcore_model_name_valid(sender) || sender[0] == '\0'))
        return false;
    meshcore_message_t *msg = append(m, c, now_ms);
    msg->status = MESHCORE_MESSAGE_RECEIVED;
    if (hops >= 0) {
        msg->has_hops = true;
        msg->hops = (uint8_t)hops;
    }
    if (!direct)
        memcpy(msg->sender, sender, strlen(sender) + 1U);
    memcpy(msg->text, text, strlen(text) + 1U);
    if (reception != NULL) {
        msg->has_snr = reception->has_snr;
        msg->snr_quarter_db = reception->snr_quarter_db;
        msg->direct_route = reception->direct_route;
        msg->sent_epoch = reception->sent_epoch;
    }
    if (id != NULL)
        *id = msg->id;
    if (c->unread < UINT16_MAX)
        ++c->unread;
    record(m, MESHCORE_EVENT_MESSAGE_RECEIVED, direct ? c->key : NULL, m->link, now_ms);
    notify(m);
    return true;
}

bool meshcore_model_message_clock(const meshcore_model_t *m, const meshcore_message_t *msg, uint8_t *hour,
                                  uint8_t *minute, uint32_t *days_ago)
{
    if (m == NULL || msg == NULL || hour == NULL || minute == NULL || !m->device.has_clock || !m->has_now)
        return false;
    /* Minutes elapsed since the message; a message stamped ahead of the
     * provider clock counts as now. */
    uint32_t age = m->now_ms - msg->time_ms;
    uint32_t back = (int32_t)age < 0 ? 0U : age / 60000U;
    uint32_t day = 24U * 60U, now = m->device.hour * 60U + m->device.minute;
    uint32_t then = (now + day - back % day) % day;
    *hour = (uint8_t)(then / 60U);
    *minute = (uint8_t)(then % 60U);
    if (days_ago != NULL)
        *days_ago = back <= now ? 0U : 1U + (back - now - 1U) / day;
    return true;
}

size_t meshcore_model_text_limit(const meshcore_model_t *m, size_t conversation)
{
    if (m == NULL || conversation >= m->conversation_count)
        return 0;
    if (m->conversations[conversation].type != MESHCORE_CONVERSATION_CHANNEL)
        return MESHCORE_MODEL_DIRECT_TEXT_MAX;
    size_t prefix = strlen(m->self_name) + 2U; /* "<name>: " */
    return MESHCORE_MODEL_TEXT_MAX - prefix;    /* names hold at most 32 bytes */
}

bool meshcore_model_send_message(meshcore_model_t *m, size_t conversation, const char *text, uint32_t now_ms,
                                 uint32_t *id)
{
    if (!writable(m) || conversation >= m->conversation_count || !meshcore_model_text_valid(text) ||
        strlen(text) > meshcore_model_text_limit(m, conversation))
        return false;
    meshcore_message_t *msg = append(m, &m->conversations[conversation], now_ms);
    msg->status = MESHCORE_MESSAGE_PENDING;
    msg->queued = true;
    memcpy(msg->text, text, strlen(text) + 1U);
    if (id != NULL)
        *id = msg->id;
    notify(m);
    return true;
}

bool meshcore_model_take_outgoing(meshcore_model_t *m, uint32_t *id)
{
    if (!writable(m))
        return false;
    meshcore_message_t *oldest = NULL;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        meshcore_conversation_t *c = &m->conversations[i];
        for (size_t k = 0; k < c->count; ++k) {
            meshcore_message_t *msg = slot(c, k);
            /* Ids grow with time; the comparison is wrap-safe for live ids. */
            if (msg->queued && (oldest == NULL || (int32_t)(msg->id - oldest->id) < 0))
                oldest = msg;
        }
    }
    if (oldest == NULL)
        return false;
    oldest->queued = false;
    if (oldest->attempts < UINT8_MAX)
        ++oldest->attempts;
    if (id != NULL)
        *id = oldest->id;
    return true;
}

bool meshcore_model_message_result(meshcore_model_t *m, uint32_t id, meshcore_message_status_t status,
                                   uint32_t now_ms)
{
    size_t index = 0;
    meshcore_message_t *msg = writable(m) ? find(m, id, &index) : NULL;
    if (msg == NULL || msg->queued)
        return false;
    meshcore_conversation_t *c = &m->conversations[index];
    bool direct = c->type == MESHCORE_CONVERSATION_DIRECT;
    bool pending = msg->status == MESHCORE_MESSAGE_PENDING;
    bool waiting_ack = direct && (pending || msg->status == MESHCORE_MESSAGE_SENT);
    bool allowed = (status == MESHCORE_MESSAGE_SENT && pending) ||
                   (status == MESHCORE_MESSAGE_DELIVERED && waiting_ack) ||
                   (status == MESHCORE_MESSAGE_FAILED && (pending || waiting_ack));
    if (!allowed)
        return false;
    /* 0.9.14: a DM not received is tried again by itself, the last time
     * after the radio forgets its route (flood, see the companion). */
    if (direct && status == MESHCORE_MESSAGE_FAILED && msg->attempts < MESHCORE_MODEL_DM_ATTEMPTS) {
        msg->status = MESHCORE_MESSAGE_PENDING; /* written then: its time stays */
        msg->queued = true;
        notify(m);
        return true;
    }
    msg->status = status;
    msg->awaiting = direct && status == MESHCORE_MESSAGE_FAILED;
    /* A DM transmitted but not yet acknowledged is not an outcome yet. */
    if (!(direct && status == MESHCORE_MESSAGE_SENT))
        record(m, status == MESHCORE_MESSAGE_FAILED ? MESHCORE_EVENT_MESSAGE_FAILED : MESHCORE_EVENT_MESSAGE_SENT,
               direct ? c->key : NULL, m->link, now_ms);
    notify(m);
    return true;
}

bool meshcore_model_resend_message(meshcore_model_t *m, uint32_t id, uint32_t now_ms)
{
    size_t index = 0;
    meshcore_message_t *msg = writable(m) ? find(m, id, &index) : NULL;
    /* Not received (DM), or a channel message no repeater passed on. */
    if (msg == NULL || !(msg->status == MESHCORE_MESSAGE_FAILED || (msg->unrelayed && msg->status == MESHCORE_MESSAGE_SENT)))
        return false;
    msg->status = MESHCORE_MESSAGE_PENDING;
    msg->queued = true;
    msg->time_ms = now_ms;
    msg->unrelayed = false;
    msg->awaiting = false;
    msg->attempts = 0; /* a full set of tries again */
    m->conversations[index].activity = ++m->activity_counter;
    notify(m);
    return true;
}

bool meshcore_model_set_node_route(meshcore_model_t *m, const meshcore_node_t *route)
{
    size_t i = writable(m) && route != NULL ? node_index(m, route->key) : MESHCORE_MODEL_MAX_NODES;
    if (i == MESHCORE_MODEL_MAX_NODES || route->path_hash_size > 3U ||
        (size_t)route->path_hash_size * route->path_hops > MESHCORE_MODEL_PATH_BYTES)
        return false;
    meshcore_node_t *n = &m->nodes[i];
    n->has_path = route->has_path;
    n->path_hash_size = route->path_hash_size;
    n->path_hops = route->path_hops;
    memcpy(n->path, route->path, sizeof(n->path));
    notify(m);
    return true;
}

void meshcore_model_contact_heard(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX], uint32_t now_ms)
{
    (void)now_ms; /* the messages keep the time they were written */
    if (!writable(m) || key == NULL)
        return;
    bool changed = false;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        meshcore_conversation_t *c = &m->conversations[i];
        if (c->type != MESHCORE_CONVERSATION_DIRECT || memcmp(c->key, key, MESHCORE_MODEL_KEY_PREFIX) != 0)
            continue;
        for (size_t k = 0; k < c->count; ++k) {
            meshcore_message_t *msg = slot(c, k);
            if (msg->status != MESHCORE_MESSAGE_FAILED || !msg->awaiting)
                continue;
            msg->status = MESHCORE_MESSAGE_PENDING; /* written then: its time stays */
            msg->queued = true;
            msg->awaiting = false;
            msg->attempts = 0;
            changed = true;
        }
    }
    if (changed)
        notify(m);
}

bool meshcore_model_delete_message(meshcore_model_t *m, uint32_t id)
{
    size_t index = 0;
    meshcore_message_t *msg = writable(m) ? find(m, id, &index) : NULL;
    if (msg == NULL)
        return false;
    meshcore_conversation_t *c = &m->conversations[index];
    size_t k = 0;
    while (k < c->count && slot(c, k) != msg)
        ++k;
    if (k == c->count)
        return false;
    for (; k + 1 < c->count; ++k) /* the later ones move up */
        *slot(c, k) = *slot(c, k + 1);
    memset(slot(c, c->count - 1), 0, sizeof(meshcore_message_t));
    --c->count;
    if (c->count == 0)
        c->first = 0;
    notify(m);
    return true;
}

bool meshcore_model_relay_tracking(meshcore_model_t *m, uint32_t id)
{
    size_t index = 0;
    meshcore_message_t *msg = writable(m) ? find(m, id, &index) : NULL;
    if (msg == NULL || m->conversations[index].type != MESHCORE_CONVERSATION_CHANNEL ||
        msg->status == MESHCORE_MESSAGE_RECEIVED)
        return false;
    msg->relays_tracked = true;
    msg->unrelayed = false;
    msg->relays = 0;
    msg->relay_paths = 0;
    memset(msg->paths, 0, sizeof(msg->paths));
    return true; /* nothing shown changes yet */
}

bool meshcore_model_relay_heard(meshcore_model_t *m, uint32_t id, const uint8_t *path, uint8_t hash_size,
                                uint8_t hash_count, int8_t snr_quarter_db)
{
    size_t index = 0;
    meshcore_message_t *msg = writable(m) ? find(m, id, &index) : NULL;
    if (msg == NULL || !msg->relays_tracked || hash_size < 1 || hash_size > 3 || (hash_count > 0 && path == NULL))
        return false;
    if (msg->relays < 255)
        ++msg->relays;
    msg->unrelayed = false;
    uint8_t kept = (uint8_t)(hash_count * hash_size <= MESHCORE_MODEL_RELAY_PATH_BYTES
                                 ? hash_count
                                 : MESHCORE_MODEL_RELAY_PATH_BYTES / hash_size);
    bool known = false;
    for (unsigned int i = 0; i < msg->relay_paths && !known; ++i)
        known = msg->paths[i].hash_size == hash_size && msg->paths[i].hash_count == kept &&
                memcmp(msg->paths[i].hashes, path, (size_t)kept * hash_size) == 0;
    if (!known && msg->relay_paths < MESHCORE_MODEL_RELAY_PATHS && kept > 0) {
        meshcore_relay_path_t *p = &msg->paths[msg->relay_paths++];
        p->hash_size = hash_size;
        p->hash_count = kept;
        memcpy(p->hashes, path, (size_t)kept * hash_size);
        p->snr_quarter_db = snr_quarter_db;
    }
    notify(m);
    return true;
}

bool meshcore_model_message_copy(meshcore_model_t *m, uint32_t id, uint32_t packet_hash, const uint8_t *path,
                                  uint8_t hash_size, uint8_t hash_count, int8_t snr_quarter_db, int8_t rssi)
{
    size_t index = 0;
    meshcore_message_t *msg = writable(m) ? find(m, id, &index) : NULL;
    if (msg == NULL || msg->status != MESHCORE_MESSAGE_RECEIVED || hash_size < 1 || hash_size > 3 ||
        (hash_count > 0 && path == NULL))
        return false;
    if (msg->relays < 255)
        ++msg->relays;
    if (msg->packet_hash == 0)
        msg->packet_hash = packet_hash;
    if (!msg->has_rssi) {
        msg->has_rssi = true;
        msg->rssi = rssi;
    }
    uint8_t kept = (uint8_t)(hash_count * hash_size <= MESHCORE_MODEL_RELAY_PATH_BYTES
                                 ? hash_count
                                 : MESHCORE_MODEL_RELAY_PATH_BYTES / hash_size);
    bool known = false;
    for (unsigned int i = 0; i < msg->relay_paths && !known; ++i)
        known = msg->paths[i].hash_size == hash_size && msg->paths[i].hash_count == kept &&
                memcmp(msg->paths[i].hashes, path, (size_t)kept * hash_size) == 0;
    if (!known && msg->relay_paths < MESHCORE_MODEL_RELAY_PATHS && kept > 0) {
        meshcore_relay_path_t *p = &msg->paths[msg->relay_paths++];
        p->hash_size = hash_size;
        p->hash_count = kept;
        memcpy(p->hashes, path, (size_t)kept * hash_size);
        p->snr_quarter_db = snr_quarter_db;
    }
    notify(m);
    return true;
}

bool meshcore_model_mark_conversation_read(meshcore_model_t *m, size_t conversation)
{
    if (!writable(m) || conversation >= m->conversation_count)
        return false;
    if (m->conversations[conversation].unread != 0) {
        m->conversations[conversation].unread = 0;
        notify(m);
    }
    return true;
}

bool meshcore_model_clear_conversation(meshcore_model_t *m, size_t conversation)
{
    if (!writable(m) || conversation >= m->conversation_count)
        return false;
    meshcore_conversation_t *c = &m->conversations[conversation];
    if (c->count != 0 || c->unread != 0) {
        memset(c->messages, 0, sizeof(c->messages));
        c->first = 0;
        c->count = 0;
        c->unread = 0;
        notify(m);
    }
    return true;
}

/* ---- Channels ------------------------------------------------------------- */

static bool secret_set(const uint8_t *secret)
{
    if (secret == NULL)
        return false;
    for (size_t i = 0; i < MESHCORE_MODEL_CHANNEL_SECRET; ++i)
        if (secret[i] != 0)
            return true;
    return false;
}

bool meshcore_model_find_channel(const meshcore_model_t *m, const uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET],
                                 size_t *index)
{
    if (m == NULL || !secret_set(secret))
        return false;
    for (size_t i = 0; i < m->conversation_count; ++i) {
        const meshcore_conversation_t *c = &m->conversations[i];
        if (c->type == MESHCORE_CONVERSATION_CHANNEL && c->has_secret &&
            memcmp(c->secret, secret, MESHCORE_MODEL_CHANNEL_SECRET) == 0) {
            if (index != NULL)
                *index = i;
            return true;
        }
    }
    return false;
}

bool meshcore_model_request_channel(meshcore_model_t *m, const char *name,
                                    const uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET])
{
    /* The radio keeps 32 bytes with the NUL (CMD_SET_CHANNEL). */
    if (!writable(m) || busy(m->channel_state) || !meshcore_model_name_valid(name) || name[0] == '\0' ||
        strlen(name) > 31U || !secret_set(secret) || meshcore_model_find_channel(m, secret, NULL) ||
        m->conversation_count >= MESHCORE_MODEL_MAX_CONVERSATIONS)
        return false;
    /* Lowest slot no channel conversation uses. */
    unsigned int slot = 0;
    for (bool taken = true; taken && slot <= UINT8_MAX; slot += taken) {
        taken = false;
        for (size_t i = 0; i < m->conversation_count && !taken; ++i)
            taken = m->conversations[i].type == MESHCORE_CONVERSATION_CHANNEL && m->conversations[i].channel == slot;
    }
    if (slot > UINT8_MAX)
        return false;
    memcpy(m->channel_name, name, strlen(name) + 1U);
    memcpy(m->channel_secret, secret, MESHCORE_MODEL_CHANNEL_SECRET);
    m->channel_slot = (uint8_t)slot;
    m->channel_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_channel(meshcore_model_t *m, char name[MESHCORE_MODEL_NAME_SIZE],
                                 uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET], uint8_t *slot)
{
    if (!writable(m) || m->channel_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->channel_state = MESHCORE_ACTION_RUNNING;
    if (name != NULL)
        memcpy(name, m->channel_name, MESHCORE_MODEL_NAME_SIZE);
    if (secret != NULL)
        memcpy(secret, m->channel_secret, MESHCORE_MODEL_CHANNEL_SECRET);
    if (slot != NULL)
        *slot = m->channel_slot;
    notify(m);
    return true;
}

bool meshcore_model_channel_result(meshcore_model_t *m, bool added, size_t *conversation)
{
    if (!writable(m) || m->channel_state != MESHCORE_ACTION_RUNNING)
        return false;
    /* The conversation may have been filled meanwhile: then it fails. */
    size_t index = m->conversation_count;
    if (added && (m->conversation_count >= MESHCORE_MODEL_MAX_CONVERSATIONS ||
                  meshcore_model_find_channel(m, m->channel_secret, NULL)))
        added = false;
    if (added) {
        meshcore_conversation_t *c = &m->conversations[index];
        memset(c, 0, sizeof(*c));
        c->type = MESHCORE_CONVERSATION_CHANNEL;
        memcpy(c->name, m->channel_name, sizeof(c->name));
        c->channel = m->channel_slot;
        c->has_secret = true;
        memcpy(c->secret, m->channel_secret, MESHCORE_MODEL_CHANNEL_SECRET);
        c->activity = ++m->activity_counter; /* newest: first in the list */
        ++m->conversation_count;
        if (m->has_channels && m->channels < UINT8_MAX)
            ++m->channels;
        if (conversation != NULL)
            *conversation = index;
    }
    m->channel_state = added ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

bool meshcore_model_set_channel_secret(meshcore_model_t *m, size_t conversation,
                                       const uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET])
{
    if (!writable(m) || conversation >= m->conversation_count || !secret_set(secret) ||
        m->conversations[conversation].type != MESHCORE_CONVERSATION_CHANNEL)
        return false;
    size_t other = 0;
    if (meshcore_model_find_channel(m, secret, &other) && other != conversation)
        return false;
    meshcore_conversation_t *c = &m->conversations[conversation];
    memcpy(c->secret, secret, MESHCORE_MODEL_CHANNEL_SECRET);
    c->has_secret = true;
    notify(m);
    return true;
}

/* ---- Contacts added by hand ---------------------------------------------------- */

bool meshcore_model_request_contact(meshcore_model_t *m, const char *name,
                                    const uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE], meshcore_node_type_t type)
{
    bool any = false;
    for (size_t i = 0; key != NULL && i < MESHCORE_MODEL_PUBLIC_KEY_SIZE; ++i)
        any = any || key[i] != 0;
    if (!writable(m) || busy(m->contact_state) || !meshcore_model_name_valid(name) || name[0] == '\0' || !any ||
        type < MESHCORE_NODE_CHAT || type > MESHCORE_NODE_SENSOR ||
        (m->has_self_key && memcmp(m->self_key, key, MESHCORE_MODEL_PUBLIC_KEY_SIZE) == 0))
        return false;
    memcpy(m->contact_name, name, strlen(name) + 1U);
    memcpy(m->contact_key, key, MESHCORE_MODEL_PUBLIC_KEY_SIZE);
    m->contact_type = type;
    m->contact_adopt = false;
    m->contact_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_request_adopt(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    const meshcore_node_t *n = key != NULL ? meshcore_model_find_node(m, key) : NULL;
    if (!writable(m) || busy(m->contact_state) || n == NULL || !n->pending || n->name[0] == '\0' ||
        n->type < MESHCORE_NODE_CHAT || n->type > MESHCORE_NODE_SENSOR)
        return false;
    memset(m->contact_key, 0, sizeof(m->contact_key));
    memcpy(m->contact_key, n->key, MESHCORE_MODEL_KEY_PREFIX);
    memcpy(m->contact_name, n->name, sizeof(m->contact_name));
    m->contact_name[sizeof(m->contact_name) - 1U] = '\0';
    m->contact_type = n->type;
    m->contact_adopt = true;
    m->contact_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_contact_adopting(const meshcore_model_t *m)
{
    return m != NULL && m->contact_adopt &&
           (m->contact_state == MESHCORE_ACTION_QUEUED || m->contact_state == MESHCORE_ACTION_RUNNING);
}

bool meshcore_model_take_contact(meshcore_model_t *m, char name[MESHCORE_MODEL_NAME_SIZE],
                                 uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE], meshcore_node_type_t *type)
{
    if (!writable(m) || m->contact_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->contact_state = MESHCORE_ACTION_RUNNING;
    if (name != NULL)
        memcpy(name, m->contact_name, MESHCORE_MODEL_NAME_SIZE);
    if (key != NULL)
        memcpy(key, m->contact_key, MESHCORE_MODEL_PUBLIC_KEY_SIZE);
    if (type != NULL)
        *type = m->contact_type;
    notify(m);
    return true;
}

bool meshcore_model_contact_result(meshcore_model_t *m, bool added, uint32_t now_ms)
{
    if (!writable(m) || m->contact_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (added) {
        size_t i = node_slot(m, m->contact_key); /* the list keeps the key prefix */
        meshcore_node_t *n = &m->nodes[i];
        bool known = memcmp(n->key, m->contact_key, MESHCORE_MODEL_KEY_PREFIX) == 0;
        if (!known)
            memset(n, 0, sizeof(*n));
        memcpy(n->key, m->contact_key, MESHCORE_MODEL_KEY_PREFIX);
        if (!m->contact_adopt || n->name[0] == '\0') /* an adopted node keeps what it announced */
            memcpy(n->name, m->contact_name, sizeof(n->name));
        n->type = m->contact_type;
        n->pending = false;
        n->last_heard_ms = now_ms;
        m->heard_order[i] = ++m->heard_counter;
    }
    m->contact_state = added ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

bool meshcore_model_request_name(meshcore_model_t *m, const char *name)
{
    if (!writable(m) || busy(m->name_state) || !meshcore_model_name_valid(name) || name[0] == '\0' ||
        strcmp(name, m->self_name) == 0)
        return false;
    memcpy(m->name_request, name, strlen(name) + 1U);
    m->name_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_name(meshcore_model_t *m, char name[MESHCORE_MODEL_NAME_SIZE])
{
    if (!writable(m) || m->name_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->name_state = MESHCORE_ACTION_RUNNING;
    if (name != NULL)
        memcpy(name, m->name_request, MESHCORE_MODEL_NAME_SIZE);
    notify(m);
    return true;
}

bool meshcore_model_name_result(meshcore_model_t *m, bool stored)
{
    if (!writable(m) || m->name_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (stored)
        memcpy(m->self_name, m->name_request, sizeof(m->self_name));
    m->name_state = stored ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

bool meshcore_model_request_radio(meshcore_model_t *m, const meshcore_radio_config_t *radio)
{
    if (!writable(m) || busy(m->radio_state) || !meshcore_model_radio_valid(radio))
        return false;
    m->radio_request = *radio;
    m->radio_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_radio(meshcore_model_t *m, meshcore_radio_config_t *radio)
{
    if (!writable(m) || m->radio_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->radio_state = MESHCORE_ACTION_RUNNING;
    if (radio != NULL)
        *radio = m->radio_request;
    notify(m);
    return true;
}

bool meshcore_model_radio_result(meshcore_model_t *m, bool stored)
{
    if (!writable(m) || m->radio_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (stored) {
        m->radio = m->radio_request;
        m->has_radio = true;
    }
    m->radio_state = stored ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

meshcore_action_state_t meshcore_model_radio_state(const meshcore_model_t *m)
{
    return m != NULL ? m->radio_state : MESHCORE_ACTION_IDLE;
}

static bool has_conversation(const meshcore_model_t *m, const uint8_t *key)
{
    for (size_t i = 0; i < m->conversation_count; ++i) {
        const meshcore_conversation_t *c = &m->conversations[i];
        if (c->type != MESHCORE_CONVERSATION_CHANNEL && memcmp(c->key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return true;
    }
    return false;
}

static bool purgeable(const meshcore_model_t *m, const meshcore_node_t *n, uint32_t age_ms, uint32_t now_ms)
{
    return !n->pending && !n->favourite && (uint32_t)(now_ms - n->last_heard_ms) >= age_ms && !has_conversation(m, n->key);
}

bool meshcore_model_request_wipe(meshcore_model_t *m)
{
    if (!writable(m) || busy(m->purge_state) || m->node_count == 0)
        return false;
    m->purge_count = 0;
    for (size_t i = 0; i < m->node_count && i < MESHCORE_MODEL_MAX_NODES; ++i)
        memcpy(m->purge_keys[m->purge_count++], m->nodes[i].key, MESHCORE_MODEL_KEY_PREFIX);
    m->purge_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

size_t meshcore_model_purge_count(const meshcore_model_t *m, uint32_t age_ms, uint32_t now_ms)
{
    size_t n = 0;
    for (size_t i = 0; m != NULL && i < m->node_count; ++i)
        n += purgeable(m, &m->nodes[i], age_ms, now_ms) ? 1U : 0U;
    return n;
}

bool meshcore_model_request_purge(meshcore_model_t *m, uint32_t age_ms, uint32_t now_ms)
{
    if (!writable(m) || busy(m->purge_state))
        return false;
    m->purge_count = 0;
    for (size_t i = 0; i < m->node_count; ++i)
        if (purgeable(m, &m->nodes[i], age_ms, now_ms))
            memcpy(m->purge_keys[m->purge_count++], m->nodes[i].key, MESHCORE_MODEL_KEY_PREFIX);
    if (m->purge_count == 0)
        return false;
    m->purge_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_purge(meshcore_model_t *m, uint8_t keys[][MESHCORE_MODEL_KEY_PREFIX], size_t max, size_t *count)
{
    if (!writable(m) || m->purge_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->purge_state = MESHCORE_ACTION_RUNNING;
    size_t n = m->purge_count < max ? m->purge_count : max;
    if (keys != NULL)
        memcpy(keys, m->purge_keys, n * MESHCORE_MODEL_KEY_PREFIX);
    if (count != NULL)
        *count = keys != NULL ? n : m->purge_count;
    notify(m);
    return true;
}

bool meshcore_model_purge_result(meshcore_model_t *m, bool removed)
{
    if (!writable(m) || m->purge_state != MESHCORE_ACTION_RUNNING)
        return false;
    m->purge_state = removed ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    for (size_t k = 0; removed && k < m->purge_count; ++k) {
        size_t n = node_index(m, m->purge_keys[k]);
        if (n >= m->node_count)
            continue;
        memmove(&m->nodes[n], &m->nodes[n + 1], (m->node_count - n - 1U) * sizeof(m->nodes[0]));
        memmove(&m->heard_order[n], &m->heard_order[n + 1], (m->node_count - n - 1U) * sizeof(m->heard_order[0]));
        --m->node_count;
        memset(&m->nodes[m->node_count], 0, sizeof(m->nodes[0]));
        m->heard_order[m->node_count] = 0;
    }
    m->purge_count = 0;
    notify(m);
    return true;
}

meshcore_action_state_t meshcore_model_purge_state(const meshcore_model_t *m)
{
    return m != NULL ? m->purge_state : MESHCORE_ACTION_IDLE;
}

bool meshcore_model_request_remove(meshcore_model_t *m, size_t conversation)
{
    if (!writable(m) || busy(m->remove_state) || conversation >= m->conversation_count)
        return false;
    const meshcore_conversation_t *c = &m->conversations[conversation];
    m->remove_type = c->type;
    memcpy(m->remove_key, c->key, sizeof(m->remove_key));
    m->remove_channel = c->channel;
    m->remove_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_remove(meshcore_model_t *m, meshcore_conversation_type_t *type,
                                uint8_t key[MESHCORE_MODEL_KEY_PREFIX], uint8_t *channel)
{
    if (!writable(m) || m->remove_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->remove_state = MESHCORE_ACTION_RUNNING;
    if (type != NULL)
        *type = m->remove_type;
    if (key != NULL)
        memcpy(key, m->remove_key, MESHCORE_MODEL_KEY_PREFIX);
    if (channel != NULL)
        *channel = m->remove_channel;
    notify(m);
    return true;
}

bool meshcore_model_remove_result(meshcore_model_t *m, bool removed)
{
    if (!writable(m) || m->remove_state != MESHCORE_ACTION_RUNNING)
        return false;
    m->remove_state = removed ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    if (removed) {
        bool channel = m->remove_type == MESHCORE_CONVERSATION_CHANNEL;
        for (size_t i = 0; i < m->conversation_count; ++i) {
            const meshcore_conversation_t *c = &m->conversations[i];
            if (c->type != m->remove_type ||
                (channel ? c->channel != m->remove_channel : memcmp(c->key, m->remove_key, sizeof(c->key)) != 0))
                continue;
            memmove(&m->conversations[i], &m->conversations[i + 1],
                    (m->conversation_count - i - 1U) * sizeof(m->conversations[0]));
            --m->conversation_count;
            memset(&m->conversations[m->conversation_count], 0, sizeof(m->conversations[0]));
            break;
        }
        size_t n = channel ? MESHCORE_MODEL_MAX_NODES : node_index(m, m->remove_key);
        if (n < m->node_count) { /* the contact leaves the list too */
            memmove(&m->nodes[n], &m->nodes[n + 1], (m->node_count - n - 1U) * sizeof(m->nodes[0]));
            memmove(&m->heard_order[n], &m->heard_order[n + 1], (m->node_count - n - 1U) * sizeof(m->heard_order[0]));
            --m->node_count;
            memset(&m->nodes[m->node_count], 0, sizeof(m->nodes[0]));
            m->heard_order[m->node_count] = 0;
        }
    }
    notify(m);
    return true;
}

bool meshcore_model_request_status(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    const meshcore_node_t *n = key ? meshcore_model_find_node(m, key) : NULL;
    if (!writable(m) || busy(m->status_state) || n == NULL ||
        (n->type != MESHCORE_NODE_REPEATER && n->type != MESHCORE_NODE_SENSOR))
        return false;
    memcpy(m->status_key, key, sizeof(m->status_key));
    m->status_state = MESHCORE_ACTION_QUEUED;
    m->status_failure = MESHCORE_STATUS_FAIL_NONE;
    notify(m);
    return true;
}

bool meshcore_model_take_status(meshcore_model_t *m, uint8_t key[MESHCORE_MODEL_KEY_PREFIX], meshcore_node_type_t *type)
{
    if (!writable(m) || m->status_state != MESHCORE_ACTION_QUEUED)
        return false;
    const meshcore_node_t *n = meshcore_model_find_node(m, m->status_key);
    m->status_state = MESHCORE_ACTION_RUNNING;
    if (key != NULL)
        memcpy(key, m->status_key, MESHCORE_MODEL_KEY_PREFIX);
    if (type != NULL)
        *type = n ? n->type : MESHCORE_NODE_UNKNOWN;
    notify(m);
    return true;
}

bool meshcore_model_status_result(meshcore_model_t *m, const meshcore_node_status_t *status, uint32_t now_ms)
{
    if (!writable(m) || m->status_state != MESHCORE_ACTION_RUNNING)
        return false;
    if (status != NULL) {
        m->status = *status;
        memcpy(m->status.key, m->status_key, sizeof(m->status.key)); /* answer of the node asked */
        m->status.received_ms = now_ms;
        m->has_status = true;
    }
    m->status_state = status != NULL ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    m->status_failure = status != NULL ? MESHCORE_STATUS_FAIL_NONE : MESHCORE_STATUS_FAIL_NO_ANSWER;
    notify(m);
    return true;
}

bool meshcore_model_status_failed(meshcore_model_t *m, meshcore_status_failure_t reason)
{
    if (!meshcore_model_status_result(m, NULL, 0))
        return false;
    m->status_failure = reason == MESHCORE_STATUS_FAIL_NONE ? MESHCORE_STATUS_FAIL_NO_ANSWER : reason;
    notify(m);
    return true;
}

meshcore_status_failure_t meshcore_model_status_failure(const meshcore_model_t *m)
{
    return m ? m->status_failure : MESHCORE_STATUS_FAIL_NONE;
}

meshcore_action_state_t meshcore_model_status_state(const meshcore_model_t *m)
{
    return m ? m->status_state : MESHCORE_ACTION_IDLE;
}

const meshcore_node_status_t *meshcore_model_node_status(const meshcore_model_t *m,
                                                         const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    return m && key && m->has_status && memcmp(m->status.key, key, MESHCORE_MODEL_KEY_PREFIX) == 0 ? &m->status
                                                                                                   : NULL;
}

/* ---- Trace-route (0.9.14) ------------------------------------------------------------------ */

bool meshcore_model_request_trace(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    const meshcore_node_t *n = key ? meshcore_model_find_node(m, key) : NULL;
    if (!writable(m) || busy(m->trace_state) || n == NULL || n->pending)
        return false;
    memcpy(m->trace_key, key, sizeof(m->trace_key));
    m->trace_state = MESHCORE_ACTION_QUEUED;
    m->trace_failure = MESHCORE_TRACE_FAIL_NONE;
    notify(m);
    return true;
}

bool meshcore_model_take_trace(meshcore_model_t *m, uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    if (!writable(m) || m->trace_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->trace_state = MESHCORE_ACTION_RUNNING;
    if (key != NULL)
        memcpy(key, m->trace_key, MESHCORE_MODEL_KEY_PREFIX);
    notify(m);
    return true;
}

size_t meshcore_model_trace_plan(const meshcore_node_t *n, uint8_t hashes[MESHCORE_MODEL_TRACE_HOPS][2],
                                 uint8_t *hash_size, meshcore_trace_failure_t *failure)
{
    meshcore_trace_failure_t why = MESHCORE_TRACE_FAIL_NONE;
    size_t count = 0;
    unsigned int size = n != NULL && n->path_hash_size >= 2U ? 2U : 1U;
    bool repeater = n != NULL && n->type == MESHCORE_NODE_REPEATER;
    unsigned int hops = n != NULL ? n->path_hops : 0U;
    if (n == NULL || !n->has_path || n->path_hash_size == 0 || (size_t)n->path_hash_size * hops > MESHCORE_MODEL_PATH_BYTES)
        why = MESHCORE_TRACE_FAIL_NO_ROUTE;
    else if (hops == 0 && !repeater)
        why = MESHCORE_TRACE_FAIL_DIRECT;
    else if (hops + (repeater ? 1U + hops : hops - 1U) > MESHCORE_MODEL_TRACE_HOPS)
        why = MESHCORE_TRACE_FAIL_NO_ROUTE; /* longer than a trace carries here */
    if (why == MESHCORE_TRACE_FAIL_NONE) {
        /* There: r1..rk (and the node); back: rk-1..r1 (rk..r1 after a repeater). */
        for (unsigned int i = 0; i < hops; ++i)
            memcpy(hashes[count++], n->path + (size_t)i * n->path_hash_size, size);
        if (repeater)
            memcpy(hashes[count++], n->key, size);
        for (unsigned int i = repeater ? hops : hops - 1U; i > 0; --i)
            memcpy(hashes[count++], n->path + (size_t)(i - 1U) * n->path_hash_size, size);
    }
    if (hash_size != NULL)
        *hash_size = (uint8_t)size;
    if (failure != NULL)
        *failure = why;
    return count;
}

bool meshcore_model_trace_result(meshcore_model_t *m, const meshcore_trace_t *trace, meshcore_trace_failure_t reason,
                                 uint32_t now_ms)
{
    if (!writable(m) || !busy(m->trace_state))
        return false;
    if (trace != NULL) {
        m->trace = *trace;
        if (m->trace.hops > MESHCORE_MODEL_TRACE_HOPS)
            m->trace.hops = MESHCORE_MODEL_TRACE_HOPS;
        memcpy(m->trace.key, m->trace_key, sizeof(m->trace.key));
        m->trace.received_ms = now_ms;
        m->has_trace = true;
    }
    m->trace_state = trace != NULL ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    m->trace_failure = trace != NULL ? MESHCORE_TRACE_FAIL_NONE
                       : reason == MESHCORE_TRACE_FAIL_NONE ? MESHCORE_TRACE_FAIL_NO_ANSWER
                                                            : reason;
    notify(m);
    return true;
}

meshcore_action_state_t meshcore_model_trace_state(const meshcore_model_t *m)
{
    return m ? m->trace_state : MESHCORE_ACTION_IDLE;
}

meshcore_trace_failure_t meshcore_model_trace_failure(const meshcore_model_t *m)
{
    return m ? m->trace_failure : MESHCORE_TRACE_FAIL_NONE;
}

const meshcore_trace_t *meshcore_model_node_trace(const meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    return m && key && m->has_trace && memcmp(m->trace.key, key, MESHCORE_MODEL_KEY_PREFIX) == 0 ? &m->trace : NULL;
}

bool meshcore_model_request_login(meshcore_model_t *m, size_t conversation, const char *password)
{
    if (!writable(m) || busy(m->login_state) || conversation >= m->conversation_count || password == NULL ||
        strlen(password) >= MESHCORE_MODEL_PASSWORD_SIZE ||
        m->conversations[conversation].type != MESHCORE_CONVERSATION_ROOM)
        return false;
    memcpy(m->login_key, m->conversations[conversation].key, sizeof(m->login_key));
    memcpy(m->login_password, password, strlen(password) + 1U);
    m->login_state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_take_login(meshcore_model_t *m, uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                               char password[MESHCORE_MODEL_PASSWORD_SIZE])
{
    if (!writable(m) || m->login_state != MESHCORE_ACTION_QUEUED)
        return false;
    m->login_state = MESHCORE_ACTION_RUNNING;
    if (key != NULL)
        memcpy(key, m->login_key, MESHCORE_MODEL_KEY_PREFIX);
    if (password != NULL)
        memcpy(password, m->login_password, MESHCORE_MODEL_PASSWORD_SIZE);
    memset(m->login_password, 0, sizeof(m->login_password)); /* not kept once sent */
    notify(m);
    return true;
}

bool meshcore_model_login_result(meshcore_model_t *m, bool accepted)
{
    if (!writable(m) || m->login_state != MESHCORE_ACTION_RUNNING)
        return false;
    for (size_t i = 0; accepted && i < m->conversation_count; ++i)
        if (m->conversations[i].type == MESHCORE_CONVERSATION_ROOM &&
            memcmp(m->conversations[i].key, m->login_key, sizeof(m->login_key)) == 0)
            m->conversations[i].logged_in = true;
    m->login_state = accepted ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

bool meshcore_model_set_logged_in(meshcore_model_t *m, size_t conversation, bool logged_in)
{
    if (!writable(m) || conversation >= m->conversation_count ||
        m->conversations[conversation].type != MESHCORE_CONVERSATION_ROOM)
        return false;
    if (m->conversations[conversation].logged_in != logged_in) {
        m->conversations[conversation].logged_in = logged_in;
        notify(m);
    }
    return true;
}

meshcore_action_state_t meshcore_model_login_state(const meshcore_model_t *m)
{
    return m ? m->login_state : MESHCORE_ACTION_IDLE;
}

bool meshcore_model_contact_conversation(meshcore_model_t *m, const meshcore_node_t *node, size_t *conversation)
{
    if (!writable(m) || node == NULL || (node->type != MESHCORE_NODE_CHAT && node->type != MESHCORE_NODE_ROOM))
        return false;
    meshcore_conversation_type_t type =
        node->type == MESHCORE_NODE_ROOM ? MESHCORE_CONVERSATION_ROOM : MESHCORE_CONVERSATION_DIRECT;
    for (size_t i = 0; i < m->conversation_count; ++i)
        if (m->conversations[i].type == type &&
            memcmp(m->conversations[i].key, node->key, MESHCORE_MODEL_KEY_PREFIX) == 0) {
            if (conversation != NULL)
                *conversation = i;
            return true;
        }
    char name[MESHCORE_MODEL_NAME_SIZE];
    if (node->name[0] != '\0')
        snprintf(name, sizeof(name), "%s", node->name);
    else
        snprintf(name, sizeof(name), "%s %02X%02X%02X", type == MESHCORE_CONVERSATION_ROOM ? "Room" : "Client",
                 node->key[0], node->key[1], node->key[2]);
    return meshcore_model_add_conversation(m, type, name, node->key, 0, conversation);
}

meshcore_action_state_t meshcore_model_remove_state(const meshcore_model_t *m)
{
    return m ? m->remove_state : MESHCORE_ACTION_IDLE;
}

meshcore_action_state_t meshcore_model_name_state(const meshcore_model_t *m)
{
    return m ? m->name_state : MESHCORE_ACTION_IDLE;
}

meshcore_action_state_t meshcore_model_contact_state(const meshcore_model_t *m)
{
    return m ? m->contact_state : MESHCORE_ACTION_IDLE;
}

meshcore_action_state_t meshcore_model_channel_state(const meshcore_model_t *m)
{
    return m ? m->channel_state : MESHCORE_ACTION_IDLE;
}

const meshcore_autoadd_t *meshcore_model_autoadd(const meshcore_model_t *m) { return m ? &m->autoadd : NULL; }

const uint8_t *meshcore_model_self_key(const meshcore_model_t *m)
{
    return m != NULL && m->has_self_key ? m->self_key : NULL;
}

size_t meshcore_model_conversation_count(const meshcore_model_t *m) { return m ? m->conversation_count : 0; }

const meshcore_conversation_t *meshcore_model_conversation(const meshcore_model_t *m, size_t index)
{
    return m != NULL && index < m->conversation_count ? &m->conversations[index] : NULL;
}

size_t meshcore_model_conversation_count_of(const meshcore_model_t *m, meshcore_conversation_type_t type)
{
    size_t n = 0;
    for (size_t i = 0; m != NULL && i < m->conversation_count; ++i)
        n += m->conversations[i].type == type;
    return n;
}

unsigned int meshcore_model_unread_of(const meshcore_model_t *m, meshcore_conversation_type_t type)
{
    unsigned int n = 0;
    for (size_t i = 0; m != NULL && i < m->conversation_count; ++i)
        if (m->conversations[i].type == type)
            n += m->conversations[i].unread;
    return n;
}

const meshcore_message_t *meshcore_model_message(const meshcore_model_t *m, size_t conversation, size_t index)
{
    if (m == NULL || conversation >= m->conversation_count)
        return NULL;
    const meshcore_conversation_t *c = &m->conversations[conversation];
    return index < c->count ? &c->messages[ring(c, index)] : NULL;
}

const meshcore_message_t *meshcore_model_find_message(const meshcore_model_t *m, uint32_t id, size_t *conversation)
{
    size_t index = 0, position = 0;
    if (!locate(m, id, &index, &position))
        return NULL;
    if (conversation != NULL)
        *conversation = index;
    return &m->conversations[index].messages[position];
}

uint32_t meshcore_model_revision(const meshcore_model_t *m) { return m ? m->revision : 0; }
bool meshcore_model_is_simulated(const meshcore_model_t *m) { return m && m->simulated; }
meshcore_link_state_t meshcore_model_link(const meshcore_model_t *m)
{
    return m ? m->link : MESHCORE_LINK_DISCONNECTED;
}
const char *meshcore_model_self_name(const meshcore_model_t *m) { return m ? m->self_name : ""; }
const meshcore_device_status_t *meshcore_model_device(const meshcore_model_t *m) { return m ? &m->device : NULL; }
const meshcore_radio_config_t *meshcore_model_radio(const meshcore_model_t *m)
{
    return m && m->has_radio ? &m->radio : NULL;
}
size_t meshcore_model_node_count(const meshcore_model_t *m) { return m ? m->node_count : 0; }
const meshcore_node_t *meshcore_model_node(const meshcore_model_t *m, size_t index)
{
    return m && index < m->node_count ? &m->nodes[index] : NULL;
}
const meshcore_node_t *meshcore_model_find_node(const meshcore_model_t *m, const uint8_t *key)
{
    if (m == NULL || !key_valid(key))
        return NULL;
    size_t i = node_index(m, key);
    return i < m->node_count ? &m->nodes[i] : NULL;
}

size_t meshcore_model_heard_within(const meshcore_model_t *m, uint32_t window_ms, uint32_t now_ms)
{
    size_t count = 0;
    for (size_t i = 0; m != NULL && i < m->node_count; ++i)
        if (now_ms - m->nodes[i].last_heard_ms <= window_ms)
            ++count;
    return count;
}

const meshcore_node_t *meshcore_model_last_signal(const meshcore_model_t *m)
{
    size_t best = MESHCORE_MODEL_MAX_NODES;
    for (size_t i = 0; m != NULL && i < m->node_count; ++i)
        if (m->nodes[i].has_signal && (best == MESHCORE_MODEL_MAX_NODES || heard_after(m, i, best)))
            best = i;
    return best < MESHCORE_MODEL_MAX_NODES ? &m->nodes[best] : NULL;
}

size_t meshcore_model_event_count(const meshcore_model_t *m) { return m ? m->event_count : 0; }

bool meshcore_model_now(const meshcore_model_t *m, uint32_t *now_ms)
{
    if (m == NULL || !m->has_now || now_ms == NULL)
        return false;
    *now_ms = m->now_ms;
    return true;
}

bool meshcore_model_self_advert_scope(const meshcore_model_t *m, meshcore_advert_scope_t *scope)
{
    if (m == NULL || !m->has_self_advert_scope || scope == NULL)
        return false;
    *scope = m->self_advert_scope;
    return true;
}
meshcore_action_state_t meshcore_model_advert_state(const meshcore_model_t *m)
{
    return m ? m->advert_state : MESHCORE_ACTION_IDLE;
}
meshcore_action_state_t meshcore_model_discovery_state(const meshcore_model_t *m)
{
    return m ? m->discovery_state : MESHCORE_ACTION_IDLE;
}
bool meshcore_model_discovery_done(const meshcore_model_t *m, uint32_t *started_ms)
{
    if (m == NULL || !m->has_discovery)
        return false;
    if (started_ms != NULL)
        *started_ms = m->discovery_started_ms;
    return true;
}
size_t meshcore_model_discovered_count(const meshcore_model_t *m) { return m ? m->discovered_count : 0; }
const meshcore_discovered_t *meshcore_model_discovered(const meshcore_model_t *m, size_t index)
{
    return m != NULL && index < m->discovered_count ? &m->discovered[index] : NULL;
}
const meshcore_discovered_t *meshcore_model_find_discovered(const meshcore_model_t *m,
                                                            const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    for (size_t i = 0; m != NULL && key != NULL && i < m->discovered_count; ++i)
        if (memcmp(m->discovered[i].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return &m->discovered[i];
    return NULL;
}

bool meshcore_model_self_advert(const meshcore_model_t *m, uint32_t *time_ms)
{
    if (m == NULL || !m->has_self_advert || time_ms == NULL)
        return false;
    *time_ms = m->self_advert_ms;
    return true;
}

unsigned int meshcore_model_unread(const meshcore_model_t *m)
{
    unsigned int n = 0;
    for (size_t i = 0; m != NULL && i < m->conversation_count; ++i)
        n += m->conversations[i].unread;
    return n;
}

bool meshcore_model_channel_count(const meshcore_model_t *m, unsigned int *channels)
{
    if (m == NULL || !m->has_channels || channels == NULL)
        return false;
    *channels = m->channels;
    return true;
}

size_t meshcore_model_heard_type_within(const meshcore_model_t *m, meshcore_node_type_t type, uint32_t window_ms,
                                        uint32_t now_ms)
{
    size_t count = 0;
    for (size_t i = 0; m != NULL && i < m->node_count; ++i)
        if (m->nodes[i].type == type && now_ms - m->nodes[i].last_heard_ms <= window_ms)
            ++count;
    return count;
}

bool meshcore_model_event(const meshcore_model_t *m, size_t index, meshcore_event_t *output)
{
    if (m == NULL || output == NULL || index >= m->event_count)
        return false;
    size_t slot = (m->event_next + MESHCORE_MODEL_MAX_EVENTS - 1 - index) % MESHCORE_MODEL_MAX_EVENTS;
    *output = m->events[slot];
    return true;
}

meshcore_freshness_t meshcore_model_freshness(const meshcore_node_t *node, uint32_t now_ms)
{
    if (node == NULL)
        return MESHCORE_FRESHNESS_UNKNOWN;
    uint32_t age = now_ms - node->last_heard_ms;
    if (age < MESHCORE_MODEL_RECENT_MS)
        return MESHCORE_FRESHNESS_RECENT;
    return age < MESHCORE_MODEL_STALE_MS ? MESHCORE_FRESHNESS_IDLE : MESHCORE_FRESHNESS_STALE;
}

/* ---- 0.9.49: details of repeaters, rooms and sensors ------------------------------------ */

size_t meshcore_model_detail_count(const meshcore_model_t *m) { return m != NULL ? m->detail_count : 0; }

const meshcore_node_details_t *meshcore_model_detail_at(const meshcore_model_t *m, size_t index)
{
    return m != NULL && index < m->detail_count ? &m->details[index] : NULL;
}

const meshcore_node_details_t *meshcore_model_details(const meshcore_model_t *m, const uint8_t *key)
{
    if (m == NULL || key == NULL)
        return NULL;
    size_t i = detail_index(m, key);
    return i < m->detail_count ? &m->details[i] : NULL;
}

meshcore_node_details_t *meshcore_model_details_edit(meshcore_model_t *m, const uint8_t *key, bool create)
{
    if (!writable(m) || key == NULL || !key_valid(key))
        return NULL;
    size_t i = detail_index(m, key);
    if (i < m->detail_count)
        return &m->details[i];
    if (!create)
        return NULL;
    if (m->detail_count < MESHCORE_MODEL_MAX_DETAILS) {
        i = m->detail_count++;
    } else { /* the one learned longest ago leaves */
        i = 0;
        for (size_t k = 1; k < m->detail_count; ++k)
            if (m->details[k].learned_epoch < m->details[i].learned_epoch)
                i = k;
    }
    meshcore_node_details_t *e = &m->details[i];
    memset(e, 0, sizeof(*e));
    memcpy(e->key, key, MESHCORE_MODEL_KEY_PREFIX);
    e->learned_epoch = meshcore_model_wall_epoch(m, m->now_ms);
    return e;
}

void meshcore_model_details_changed(meshcore_model_t *m, const uint8_t *key)
{
    if (!writable(m))
        return;
    ++m->detail_generation;
    if (key != NULL) {
        size_t n = node_index(m, key);
        if (n < m->node_count)
            node_from_details(m, &m->nodes[n]);
        size_t d = detail_index(m, key);
        for (size_t k = 0; d < m->detail_count && k < m->discovered_count; ++k)
            if (memcmp(m->discovered[k].key, key, MESHCORE_MODEL_KEY_PREFIX) == 0 && m->discovered[k].name[0] == '\0')
                memcpy(m->discovered[k].name, m->details[d].name, sizeof(m->discovered[k].name));
    }
    notify(m);
}

uint32_t meshcore_model_detail_generation(const meshcore_model_t *m) { return m != NULL ? m->detail_generation : 0; }

void meshcore_model_clear_details(meshcore_model_t *m)
{
    if (!writable(m))
        return;
    memset(m->details, 0, sizeof(m->details));
    m->detail_count = 0;
    ++m->detail_generation;
    notify(m);
}

void meshcore_model_set_wall_clock(meshcore_model_t *m, uint32_t epoch, uint32_t now_ms)
{
    if (m == NULL || epoch < 1600000000U)
        return;
    m->wall_epoch = epoch;
    m->wall_epoch_ms = now_ms;
}

uint32_t meshcore_model_wall_epoch(const meshcore_model_t *m, uint32_t now_ms)
{
    if (m == NULL || m->wall_epoch == 0)
        return 0;
    return m->wall_epoch + (uint32_t)((now_ms - m->wall_epoch_ms) / 1000U);
}

void meshcore_model_set_inquiry(meshcore_model_t *m, size_t done, size_t total)
{
    if (!writable(m))
        return;
    bool on = total != 0;
    if (on == m->inquiring && done == m->inquiry_done && total == m->inquiry_total)
        return;
    m->inquiring = on;
    m->inquiry_done = on ? done : 0;
    m->inquiry_total = total;
    notify(m);
}

bool meshcore_model_inquiry(const meshcore_model_t *m, size_t *done, size_t *total)
{
    if (m == NULL || !m->inquiring)
        return false;
    if (done != NULL)
        *done = m->inquiry_done;
    if (total != NULL)
        *total = m->inquiry_total;
    return true;
}

/* ---- 1.2.0: remote administration -------------------------------------------------------- */

static bool admin_key_zero(const uint8_t *key)
{
    for (size_t i = 0; i < MESHCORE_MODEL_KEY_PREFIX; ++i)
        if (key[i] != 0)
            return false;
    return true;
}

static void admin_wipe_password(meshcore_admin_t *a)
{
    volatile char *p = a->password;
    for (size_t i = 0; i < sizeof(a->password); ++i)
        p[i] = 0;
}

/* A new line at the end; the oldest leaves when full. */
static meshcore_admin_line_t *admin_line(meshcore_admin_t *a)
{
    if (a->line_count == MESHCORE_MODEL_ADMIN_LINES) {
        memmove(&a->lines[0], &a->lines[1], (MESHCORE_MODEL_ADMIN_LINES - 1U) * sizeof(a->lines[0]));
        --a->line_count;
    }
    meshcore_admin_line_t *l = &a->lines[a->line_count++];
    memset(l, 0, sizeof(*l));
    return l;
}

bool meshcore_model_admin_login(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                const char *password)
{
    const meshcore_node_t *n = key ? meshcore_model_find_node(m, key) : NULL;
    if (!writable(m) || busy(m->admin.state) || n == NULL || password == NULL ||
        strlen(password) >= MESHCORE_MODEL_PASSWORD_SIZE ||
        (n->type != MESHCORE_NODE_REPEATER && n->type != MESHCORE_NODE_ROOM))
        return false;
    meshcore_admin_t *a = &m->admin;
    if (memcmp(a->key, key, sizeof(a->key)) != 0) { /* another node: a new console */
        memset(a, 0, sizeof(*a));
        memcpy(a->key, key, sizeof(a->key));
    }
    a->logged_in = false;
    a->login = true;
    memcpy(a->password, password, strlen(password) + 1U);
    a->failure = MESHCORE_ADMIN_FAIL_NONE;
    a->state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

bool meshcore_model_admin_command(meshcore_model_t *m, const char *command)
{
    if (!writable(m) || busy(m->admin.state) || !m->admin.logged_in || command == NULL)
        return false;
    while (*command == ' ' || *command == '\t')
        ++command;
    size_t n = strlen(command);
    while (n > 0 && (command[n - 1] == ' ' || command[n - 1] == '\t'))
        --n;
    if (n == 0 || n >= MESHCORE_MODEL_ADMIN_COMMAND_SIZE || memchr(command, '\n', n) != NULL ||
        memchr(command, '\r', n) != NULL)
        return false;
    meshcore_admin_t *a = &m->admin;
    meshcore_admin_line_t *l = admin_line(a);
    memcpy(l->command, command, n);
    l->command[n] = '\0';
    l->sent_ms = m->now_ms;
    a->login = false;
    a->failure = MESHCORE_ADMIN_FAIL_NONE;
    a->state = MESHCORE_ACTION_QUEUED;
    notify(m);
    return true;
}

void meshcore_model_admin_logout(meshcore_model_t *m)
{
    if (!writable(m))
        return;
    admin_wipe_password(&m->admin);
    memset(&m->admin, 0, sizeof(m->admin));
    notify(m);
}

const meshcore_admin_t *meshcore_model_admin(const meshcore_model_t *m) { return m ? &m->admin : NULL; }

bool meshcore_model_take_admin(meshcore_model_t *m, uint8_t key[MESHCORE_MODEL_KEY_PREFIX], bool *login,
                               char password[MESHCORE_MODEL_PASSWORD_SIZE],
                               char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE])
{
    if (!writable(m) || m->admin.state != MESHCORE_ACTION_QUEUED)
        return false;
    meshcore_admin_t *a = &m->admin;
    a->state = MESHCORE_ACTION_RUNNING;
    if (key != NULL)
        memcpy(key, a->key, MESHCORE_MODEL_KEY_PREFIX);
    if (login != NULL)
        *login = a->login;
    if (password != NULL)
        memcpy(password, a->login ? a->password : "", a->login ? MESHCORE_MODEL_PASSWORD_SIZE : 1U);
    if (command != NULL) {
        command[0] = '\0';
        if (!a->login && a->line_count > 0)
            memcpy(command, a->lines[a->line_count - 1U].command, MESHCORE_MODEL_ADMIN_COMMAND_SIZE);
    }
    admin_wipe_password(a); /* not kept once sent */
    notify(m);
    return true;
}

bool meshcore_model_admin_login_result(meshcore_model_t *m, meshcore_admin_failure_t failure)
{
    if (!writable(m) || m->admin.state != MESHCORE_ACTION_RUNNING || !m->admin.login)
        return false;
    m->admin.logged_in = failure == MESHCORE_ADMIN_FAIL_NONE;
    m->admin.failure = failure;
    m->admin.state = failure == MESHCORE_ADMIN_FAIL_NONE ? MESHCORE_ACTION_IDLE : MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}

bool meshcore_model_admin_reply(meshcore_model_t *m, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX], const char *text,
                                uint32_t now_ms)
{
    meshcore_admin_t *a = m ? &m->admin : NULL;
    if (!writable(m) || key == NULL || text == NULL || admin_key_zero(a->key) ||
        memcmp(a->key, key, sizeof(a->key)) != 0)
        return false;
    meshcore_admin_line_t *l = NULL;
    if (a->state == MESHCORE_ACTION_RUNNING && !a->login && a->line_count > 0) {
        l = &a->lines[a->line_count - 1U];
        a->state = MESHCORE_ACTION_IDLE;
        a->failure = MESHCORE_ADMIN_FAIL_NONE;
    } else {
        l = admin_line(a); /* an answer that came late, or unasked */
    }
    snprintf(l->reply, sizeof(l->reply), "%s", text);
    l->answered = true;
    l->failed = false;
    l->answered_ms = now_ms;
    notify(m);
    return true;
}

bool meshcore_model_admin_failed(meshcore_model_t *m, meshcore_admin_failure_t failure)
{
    if (!writable(m) || m->admin.state != MESHCORE_ACTION_RUNNING || m->admin.login)
        return false;
    meshcore_admin_t *a = &m->admin;
    meshcore_admin_line_t *l = a->line_count > 0 ? &a->lines[a->line_count - 1U] : NULL;
    if (l != NULL && failure == MESHCORE_ADMIN_FAIL_NO_ANSWER && strcmp(l->command, "reboot") == 0) {
        l->answered = true; /* a node that restarts never answers: done, its session gone */
        l->answered_ms = m->now_ms;
        a->logged_in = false;
        a->failure = MESHCORE_ADMIN_FAIL_NONE;
        a->state = MESHCORE_ACTION_IDLE;
        notify(m);
        return true;
    }
    if (l != NULL)
        l->failed = true;
    a->failure = failure == MESHCORE_ADMIN_FAIL_NONE ? MESHCORE_ADMIN_FAIL_NO_ANSWER : failure;
    if (failure == MESHCORE_ADMIN_FAIL_NO_RADIO)
        a->logged_in = false; /* the radio restarts: its sessions with it */
    a->state = MESHCORE_ACTION_FAILED;
    notify(m);
    return true;
}
