/* MeshCore companion protocol, see meshcore_companion.h. Codes and frame
 * layouts are those of examples/companion_radio/MyMesh.cpp. Every frame from
 * the radio is external input: lengths are checked before each field is
 * read, texts are cleaned to strict UTF-8 before they reach the model. */
#include "meshcore_companion.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Commands (app -> radio). */
#define CMD_APP_START 1
#define CMD_SEND_TXT_MSG 2
#define CMD_SEND_CHANNEL_TXT_MSG 3
#define CMD_GET_CONTACTS 4
#define CMD_GET_DEVICE_TIME 5
#define CMD_SET_DEVICE_TIME 6
#define CMD_SEND_SELF_ADVERT 7
#define CMD_SET_ADVERT_NAME 8
#define CMD_ADD_UPDATE_CONTACT 9
#define CMD_SYNC_NEXT_MESSAGE 10
#define CMD_SET_RADIO_PARAMS 11
#define CMD_SET_RADIO_TX_POWER 12
#define CMD_REMOVE_CONTACT 15
#define CMD_DEVICE_QUERY 22
#define CMD_GET_CHANNEL 31
#define CMD_SET_CHANNEL 32
#define CMD_SET_OTHER_PARAMS 38
#define CMD_SEND_CONTROL_DATA 55
#define CMD_SET_AUTOADD_CONFIG 58
#define CMD_GET_AUTOADD_CONFIG 59

/* Replies and pushes (radio -> app). */
#define RESP_OK 0
#define RESP_ERR 1
#define RESP_CONTACTS_START 2
#define RESP_CONTACT 3
#define RESP_END_OF_CONTACTS 4
#define RESP_SELF_INFO 5
#define RESP_SENT 6
#define RESP_CONTACT_MSG 7
#define RESP_CHANNEL_MSG 8
#define RESP_CURR_TIME 9
#define RESP_NO_MORE_MESSAGES 10
#define RESP_DEVICE_INFO 13
#define RESP_CONTACT_MSG_V3 16
#define RESP_CHANNEL_MSG_V3 17
#define RESP_CHANNEL_INFO 18
#define RESP_AUTOADD_CONFIG 25
#define PUSH_ADVERT 0x80
#define PUSH_SEND_CONFIRMED 0x82
#define PUSH_MSG_WAITING 0x83
#define PUSH_LOG_RX_DATA 0x88
#define PUSH_NEW_ADVERT 0x8A
#define PUSH_CONTROL_DATA 0x8E

#define PUB_KEY 32U
#define PATH_MAX_BYTES 64U
#define CONTACT_FRAME (1U + PUB_KEY + 3U + PATH_MAX_BYTES + 32U + 16U) /* 148 */
#define TXT_TYPE_PLAIN 0
#define TXT_TYPE_SIGNED 2
#define DISCOVER_REQ 0x80U
#define DISCOVER_RESP 0x90U
#define OLDEST_AGE_S (20U * 24U * 3600U) /* ages beyond this are clamped (ms clock) */

/* Start-up steps. */
enum {
    STEP_QUERY,
    STEP_HELLO,
    STEP_SET_TIME,
    STEP_GET_TIME,
    STEP_AUTOADD,
    STEP_CONTACTS,
    STEP_CHANNELS,
    STEP_SYNC,
    STEP_DONE
};

/* Why the command in flight was sent. */
enum {
    KIND_START,
    KIND_KEEPALIVE,
    KIND_SYNC,
    KIND_ADVERT,
    KIND_DISCOVERY,
    KIND_MESSAGE,
    KIND_CHANNEL,
    KIND_CONTACT,
    KIND_NAME,
    KIND_RADIO,
    KIND_POWER,
    KIND_AUTOADD,
    KIND_OTHER_PARAMS,
    KIND_REMOVE,
    KIND_PURGE,
    KIND_CLOCK
};

enum { RX_IDLE, RX_LEN1, RX_LEN2, RX_BODY };

static void logf_(meshcore_companion_t *c, const char *format, ...)
{
    if (c->log == NULL)
        return;
    char line[160];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    c->log(line, c->log_user);
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static bool due(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }

size_t meshcore_companion_encode(const uint8_t *frame, size_t length, uint8_t *out, size_t out_size)
{
    if (frame == NULL || out == NULL || length == 0 || length > MESHCORE_COMPANION_FRAME_MAX ||
        out_size < length + 3U)
        return 0;
    out[0] = '<';
    out[1] = (uint8_t)length;
    out[2] = (uint8_t)(length >> 8);
    memcpy(out + 3, frame, length);
    return length + 3U;
}

/* Length of the valid UTF-8 sequence at p (at most left bytes), 0 if invalid. */
static size_t utf8_sequence(const uint8_t *p, size_t left)
{
    uint8_t b = p[0];
    size_t n;
    uint32_t cp;
    if (b < 0x80)
        return 1;
    if (b >= 0xC2 && b <= 0xDF) {
        n = 2;
        cp = b & 0x1FU;
    } else if (b >= 0xE0 && b <= 0xEF) {
        n = 3;
        cp = b & 0x0FU;
    } else if (b >= 0xF0 && b <= 0xF4) {
        n = 4;
        cp = b & 0x07U;
    } else {
        return 0;
    }
    if (left < n)
        return 0;
    for (size_t i = 1; i < n; ++i) {
        if ((p[i] & 0xC0) != 0x80)
            return 0;
        cp = (cp << 6) | (p[i] & 0x3FU);
    }
    if ((n == 3 && (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF))) || (n == 4 && (cp < 0x10000 || cp > 0x10FFFF)))
        return 0;
    return n;
}

void meshcore_companion_clean_text(const uint8_t *raw, size_t raw_length, char *out, size_t max)
{
    if (out == NULL)
        return;
    size_t o = 0;
    for (size_t i = 0; raw != NULL && i < raw_length && raw[i] != 0;) {
        size_t n = utf8_sequence(raw + i, raw_length - i);
        if (n == 0) {
            if (o + 1 > max)
                break;
            out[o++] = '?';
            ++i;
            continue;
        }
        if (o + n > max)
            break; /* never cut a character */
        if (n == 1 && (raw[i] < 0x20 || raw[i] == 0x7F))
            out[o++] = ' ';
        else
            memcpy(out + o, raw + i, n), o += n;
        i += n;
    }
    while (o > 0 && out[o - 1] == ' ')
        --o;
    out[o] = '\0';
}

/* ---- Sending ------------------------------------------------------------ */

static bool send(meshcore_companion_t *c, const uint8_t *frame, size_t length, unsigned int kind)
{
    uint8_t out[MESHCORE_COMPANION_FRAME_MAX + 3U];
    size_t n = meshcore_companion_encode(frame, length, out, sizeof(out));
    if (n == 0 || c->write == NULL || c->write(out, n, c->write_user) != n) {
        logf_(c, "MeshCore: command %u not sent (link write failed)", (unsigned)frame[0]);
        return false;
    }
    c->pending = frame[0];
    c->pending_kind = kind;
    c->pending_ms = c->now_ms;
    return true;
}

static bool send_simple(meshcore_companion_t *c, uint8_t code, unsigned int kind)
{
    return send(c, &code, 1, kind);
}

/* Radio epoch now, or the host's, or 0. */
static uint32_t epoch_now(const meshcore_companion_t *c)
{
    if (c->has_radio_epoch)
        return c->radio_epoch + (c->now_ms - c->radio_epoch_ms) / 1000U;
    if (c->has_host_epoch)
        return c->host_epoch + (c->now_ms - c->host_epoch_ms) / 1000U;
    return 0;
}

/* ---- Keys --------------------------------------------------------------- */

static void remember_key(meshcore_companion_t *c, const uint8_t key[PUB_KEY])
{
    size_t free_slot = MESHCORE_COMPANION_MAX_KEYS;
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_KEYS; ++i) {
        if (c->keys[i].used && memcmp(c->keys[i].key, key, PUB_KEY) == 0)
            return;
        if (!c->keys[i].used && free_slot == MESHCORE_COMPANION_MAX_KEYS)
            free_slot = i;
    }
    if (free_slot == MESHCORE_COMPANION_MAX_KEYS) {
        /* Full: reuse a key whose node left the model, else the next slot. */
        for (size_t i = 0; i < MESHCORE_COMPANION_MAX_KEYS && free_slot == MESHCORE_COMPANION_MAX_KEYS; ++i)
            if (meshcore_model_find_node(c->model, c->keys[i].key) == NULL)
                free_slot = i;
        if (free_slot == MESHCORE_COMPANION_MAX_KEYS) {
            free_slot = c->key_next;
            c->key_next = (c->key_next + 1U) % MESHCORE_COMPANION_MAX_KEYS;
        }
    }
    memcpy(c->keys[free_slot].key, key, PUB_KEY);
    c->keys[free_slot].used = true;
}

static const uint8_t *full_key(const meshcore_companion_t *c, const uint8_t prefix[MESHCORE_MODEL_KEY_PREFIX])
{
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_KEYS; ++i)
        if (c->keys[i].used && memcmp(c->keys[i].key, prefix, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return c->keys[i].key;
    return NULL;
}

static void forget_key(meshcore_companion_t *c, const uint8_t prefix[MESHCORE_MODEL_KEY_PREFIX])
{
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_KEYS; ++i)
        if (c->keys[i].used && memcmp(c->keys[i].key, prefix, MESHCORE_MODEL_KEY_PREFIX) == 0)
            c->keys[i].used = false;
}

/* ---- Start-up ----------------------------------------------------------- */

bool meshcore_companion_init(meshcore_companion_t *c, meshcore_model_t *model, meshcore_companion_write_t write,
                             void *write_user)
{
    if (c == NULL || model == NULL || write == NULL)
        return false;
    memset(c, 0, sizeof(*c));
    c->model = model;
    c->write = write;
    c->write_user = write_user;
    c->state = MESHCORE_COMPANION_IDLE;
    c->random_state = 0x2545F491U;
    return true;
}

void meshcore_companion_set_log(meshcore_companion_t *c, meshcore_companion_log_t log, void *user)
{
    if (c == NULL)
        return;
    c->log = log;
    c->log_user = user;
}

void meshcore_companion_set_host_time(meshcore_companion_t *c, uint32_t epoch_s, uint32_t now_ms)
{
    if (c == NULL)
        return;
    c->has_host_epoch = epoch_s != 0;
    c->host_epoch = epoch_s;
    c->host_epoch_ms = now_ms;
    c->random_state ^= epoch_s;
}

bool meshcore_companion_request_clock(meshcore_companion_t *c)
{
    if (c == NULL || !c->has_host_epoch)
        return false;
    c->clock_wanted = true;
    return true;
}

static void next_step(meshcore_companion_t *c);

void meshcore_companion_start(meshcore_companion_t *c, uint32_t now_ms)
{
    if (c == NULL)
        return;
    c->now_ms = now_ms;
    c->state = MESHCORE_COMPANION_STARTING;
    c->step = STEP_QUERY;
    c->pending = 0;
    c->answered = 0;
    c->rx_state = RX_IDLE;
    c->sync_wanted = false;
    c->clock_wanted = false; /* the start-up sends the time anyway */
    c->discovery_running = false;
    memset(&c->info, 0, sizeof(c->info));
    memset(c->acks, 0, sizeof(c->acks));
    /* CORE5's default auto-add must not overwrite the radio's own setting:
     * it is read from the radio below. */
    (void)meshcore_model_take_autoadd(c->model, NULL);
    meshcore_model_set_link(c->model, MESHCORE_LINK_CONNECTING, now_ms);
    next_step(c);
}

/* Sends the command of the current start-up step, skipping empty ones. */
static void next_step(meshcore_companion_t *c)
{
    for (;;) {
        uint8_t f[8];
        switch (c->step) {
        case STEP_QUERY:
            f[0] = CMD_DEVICE_QUERY;
            f[1] = MESHCORE_COMPANION_PROTOCOL;
            send(c, f, 2, KIND_START);
            return;
        case STEP_HELLO: {
            static const char app[] = "CORE5";
            uint8_t hello[8 + sizeof(app) - 1];
            memset(hello, 0, sizeof(hello));
            hello[0] = CMD_APP_START;
            memcpy(hello + 8, app, sizeof(app) - 1);
            send(c, hello, sizeof(hello), KIND_START);
            return;
        }
        case STEP_SET_TIME:
            if (!c->has_host_epoch) {
                ++c->step;
                continue;
            }
            f[0] = CMD_SET_DEVICE_TIME;
            put32(f + 1, c->host_epoch + (c->now_ms - c->host_epoch_ms) / 1000U);
            send(c, f, 5, KIND_START);
            return;
        case STEP_GET_TIME:
            send_simple(c, CMD_GET_DEVICE_TIME, KIND_START);
            return;
        case STEP_AUTOADD:
            send_simple(c, CMD_GET_AUTOADD_CONFIG, KIND_START);
            return;
        case STEP_CONTACTS:
            send_simple(c, CMD_GET_CONTACTS, KIND_START);
            return;
        case STEP_CHANNELS:
            if (c->channel_next >= c->info.max_channels || c->channel_next == 0xFF) {
                meshcore_model_set_channel_count(c->model, (uint8_t)c->info.channels);
                ++c->step;
                continue;
            }
            f[0] = CMD_GET_CHANNEL;
            f[1] = c->channel_next;
            send(c, f, 2, KIND_START);
            return;
        case STEP_SYNC:
            send_simple(c, CMD_SYNC_NEXT_MESSAGE, KIND_START);
            return;
        default:
            c->state = MESHCORE_COMPANION_READY;
            c->step = STEP_DONE;
            c->keepalive_ms = c->now_ms + MESHCORE_COMPANION_KEEPALIVE_MS;
            meshcore_model_set_link(c->model, MESHCORE_LINK_CONNECTED, c->now_ms);
            logf_(c, "MeshCore: ready, %u contacts on the radio (%u shown), %u channels, %u waiting messages read",
                  c->info.contacts, c->info.contacts_kept, c->info.channels, c->info.messages);
            return;
        }
    }
}

/* The link is gone (no answer, or lost): actions in flight fail. */
static void lose(meshcore_companion_t *c, const char *why)
{
    bool was_ready = c->state == MESHCORE_COMPANION_READY;
    if (c->answered == 0 && !was_ready)
        ++c->silent_starts;
    logf_(c, "MeshCore: %s; trying again in %u s", why, MESHCORE_COMPANION_RETRY_MS / 1000U);
    unsigned int kind = c->pending_kind;
    c->pending = 0;
    c->state = MESHCORE_COMPANION_WAITING;
    c->retry_ms = c->now_ms + MESHCORE_COMPANION_RETRY_MS;
    meshcore_model_t *m = c->model;
    switch (kind) {
    case KIND_ADVERT: meshcore_model_advert_result(m, false, c->now_ms); break;
    case KIND_MESSAGE: meshcore_model_message_result(m, c->message_id, MESHCORE_MESSAGE_FAILED, c->now_ms); break;
    case KIND_CHANNEL: meshcore_model_channel_result(m, false, NULL); break;
    case KIND_CONTACT: meshcore_model_contact_result(m, false, c->now_ms); break;
    case KIND_NAME: meshcore_model_name_result(m, false); break;
    case KIND_RADIO:
    case KIND_POWER: meshcore_model_radio_result(m, false); break;
    case KIND_REMOVE: meshcore_model_remove_result(m, false); break;
    case KIND_PURGE: meshcore_model_purge_result(m, false); break;
    default: break;
    }
    if (c->discovery_running || kind == KIND_DISCOVERY) {
        c->discovery_running = false;
        meshcore_model_end_discovery(m, false, c->now_ms);
    }
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_ACKS; ++i)
        if (c->acks[i].used) {
            c->acks[i].used = false;
            meshcore_model_message_result(m, c->acks[i].message_id, MESHCORE_MESSAGE_FAILED, c->now_ms);
        }
    /* The radio's settings are no longer known: no stale frequency, SF... */
    meshcore_model_clear_radio(m);
    meshcore_model_set_link(m, MESHCORE_LINK_DISCONNECTED, c->now_ms);
}

/* ---- Frames from the radio ---------------------------------------------- */

static meshcore_node_type_t node_type(uint8_t t)
{
    return t >= MESHCORE_NODE_CHAT && t <= MESHCORE_NODE_SENSOR ? (meshcore_node_type_t)t : MESHCORE_NODE_UNKNOWN;
}

/* Model time of a radio epoch: its age on the radio's clock. */
static uint32_t heard_ms(const meshcore_companion_t *c, uint32_t epoch)
{
    uint32_t now = epoch_now(c);
    uint32_t age_s = OLDEST_AGE_S;
    if (now != 0 && epoch != 0)
        age_s = epoch >= now ? 0 : now - epoch;
    if (age_s > OLDEST_AGE_S)
        age_s = OLDEST_AGE_S;
    return c->now_ms - age_s * 1000U;
}

/* RESP_CODE_CONTACT and PUSH_CODE_NEW_ADVERT share this layout. */
static void contact_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    if (n < CONTACT_FRAME)
        return;
    const uint8_t *key = f + 1;
    size_t i = 1 + PUB_KEY;
    uint8_t type = f[i];
    i += 3 + PATH_MAX_BYTES;
    meshcore_node_t node;
    memset(&node, 0, sizeof(node));
    memcpy(node.key, key, MESHCORE_MODEL_KEY_PREFIX);
    meshcore_companion_clean_text(f + i, 32, node.name, MESHCORE_MODEL_NAME_SIZE - 1U);
    i += 32;
    i += 4; /* last advert, the sender's own clock */
    int32_t lat = (int32_t)le32(f + i), lon = (int32_t)le32(f + i + 4);
    i += 8;
    uint32_t lastmod = le32(f + i);
    node.type = node_type(type);
    node.last_heard_ms = f[0] == PUSH_NEW_ADVERT ? c->now_ms : heard_ms(c, lastmod);
    if ((lat != 0 || lon != 0) && lat >= -90000000L && lat <= 90000000L && lon >= -180000000L &&
        lon <= 180000000L) {
        node.has_location = true;
        node.latitude_e6 = lat;
        node.longitude_e6 = lon;
    }
    remember_key(c, key);
    if (meshcore_model_heard_node(c->model, &node) && f[0] == RESP_CONTACT)
        ++c->info.contacts_kept;
}

static size_t find_channel(const meshcore_model_t *m, uint8_t slot)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(m); ++i) {
        const meshcore_conversation_t *conv = meshcore_model_conversation(m, i);
        if (conv != NULL && conv->type == MESHCORE_CONVERSATION_CHANNEL && conv->channel == slot)
            return i;
    }
    return (size_t)-1;
}

static void channel_info(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    if (n < 2U + 32U + 16U)
        return;
    uint8_t slot = f[1];
    char name[MESHCORE_MODEL_NAME_SIZE];
    meshcore_companion_clean_text(f + 2, 32, name, sizeof(name) - 1U);
    static const uint8_t zero[16] = {0};
    if (name[0] == '\0' && memcmp(f + 34, zero, 16) == 0)
        return; /* empty slot */
    if (name[0] == '\0')
        snprintf(name, sizeof(name), "Canal %u", (unsigned)slot);
    size_t index = find_channel(c->model, slot);
    if (index == (size_t)-1 &&
        !meshcore_model_add_conversation(c->model, MESHCORE_CONVERSATION_CHANNEL, name, NULL, slot, &index)) {
        logf_(c, "MeshCore: channel %u \"%s\" not shown (conversation list full)", (unsigned)slot, name);
        return;
    }
    meshcore_model_set_channel_secret(c->model, index, f + 34);
    ++c->info.channels;
}

/* Hops of a received packet: 0xFF is a direct route (unknown here). */
static int hops_of(uint8_t path_len) { return path_len == 0xFF ? -1 : (int)(path_len & 0x3FU); }

static void message_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    size_t i = 1;
    bool v3 = f[0] == RESP_CONTACT_MSG_V3 || f[0] == RESP_CHANNEL_MSG_V3;
    bool channel = f[0] == RESP_CHANNEL_MSG || f[0] == RESP_CHANNEL_MSG_V3;
    if (v3)
        i += 3; /* SNR, two reserved bytes */
    char text[MESHCORE_MODEL_TEXT_SIZE];
    if (channel) {
        if (n < i + 7U)
            return;
        uint8_t slot = f[i];
        int hops = hops_of(f[i + 1]);
        uint8_t txt_type = f[i + 2];
        i += 7;
        if (txt_type != TXT_TYPE_PLAIN)
            return;
        char raw[MESHCORE_COMPANION_FRAME_MAX + 1];
        meshcore_companion_clean_text(f + i, n - i, raw, sizeof(raw) - 1U);
        /* "<sender>: <text>", as sendGroupMessage writes it. */
        char sender[MESHCORE_MODEL_NAME_SIZE] = "?";
        const char *body = raw;
        const char *colon = strstr(raw, ": ");
        if (colon != NULL && (size_t)(colon - raw) < sizeof(sender)) {
            memcpy(sender, raw, (size_t)(colon - raw));
            sender[colon - raw] = '\0';
            body = colon + 2;
        }
        meshcore_companion_clean_text((const uint8_t *)body, strlen(body), text, MESHCORE_MODEL_TEXT_MAX);
        size_t conv = find_channel(c->model, slot);
        if (conv == (size_t)-1 || text[0] == '\0' || sender[0] == '\0' ||
            !meshcore_model_receive_message(c->model, conv, sender, text, hops, c->now_ms))
            logf_(c, "MeshCore: message of channel %u dropped", (unsigned)slot);
        return;
    }
    if (n < i + 12U)
        return;
    const uint8_t *prefix = f + i;
    int hops = hops_of(f[i + 6]);
    uint8_t txt_type = f[i + 7];
    i += 12;
    if (txt_type == TXT_TYPE_SIGNED) /* room post: 4 bytes of the author's key first */
        i += 4;
    else if (txt_type != TXT_TYPE_PLAIN)
        return;
    if (n < i)
        return;
    meshcore_companion_clean_text(f + i, n - i, text, MESHCORE_MODEL_TEXT_MAX);
    const meshcore_node_t *node = meshcore_model_find_node(c->model, prefix);
    size_t conv = (size_t)-1;
    if (node != NULL) {
        (void)meshcore_model_contact_conversation(c->model, node, &conv);
    } else {
        char name[MESHCORE_MODEL_NAME_SIZE];
        snprintf(name, sizeof(name), "%02X%02X%02X", prefix[0], prefix[1], prefix[2]);
        for (size_t k = 0; k < meshcore_model_conversation_count(c->model) && conv == (size_t)-1; ++k) {
            const meshcore_conversation_t *cv = meshcore_model_conversation(c->model, k);
            if (cv != NULL && cv->type != MESHCORE_CONVERSATION_CHANNEL &&
                memcmp(cv->key, prefix, MESHCORE_MODEL_KEY_PREFIX) == 0)
                conv = k;
        }
        if (conv == (size_t)-1)
            (void)meshcore_model_add_conversation(c->model, MESHCORE_CONVERSATION_DIRECT, name, prefix, 0, &conv);
    }
    const meshcore_conversation_t *cv = meshcore_model_conversation(c->model, conv);
    const char *sender = node != NULL && node->name[0] != '\0' ? node->name : "?";
    if (cv == NULL || text[0] == '\0' ||
        !meshcore_model_receive_message(c->model, conv, sender, text, hops, c->now_ms))
        logf_(c, "MeshCore: direct message dropped");
}

static void control_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    /* code, SNR x4, RSSI, path length, then the control payload. */
    if (!c->discovery_running || n < 4U + 6U + MESHCORE_MODEL_KEY_PREFIX)
        return;
    const uint8_t *p = f + 4;
    if ((p[0] & 0xF0U) != DISCOVER_RESP || le32(p + 2) != c->discovery_tag)
        return;
    int snr_tenth = (int)(int8_t)f[1] * 10 / 4;
    meshcore_model_discovery_reply(c->model, p + 6, NULL, node_type(p[0] & 0x0FU), snr_tenth, c->now_ms);
}

static void advert_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    if (n < 1U + MESHCORE_MODEL_KEY_PREFIX)
        return;
    const meshcore_node_t *known = meshcore_model_find_node(c->model, f + 1);
    if (known == NULL)
        return; /* a contact the model dropped: its next full frame brings it back */
    meshcore_node_t node = *known;
    node.last_heard_ms = c->now_ms;
    if (n >= 1U + PUB_KEY)
        remember_key(c, f + 1);
    meshcore_model_heard_node(c->model, &node);
}

static void confirmed_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    if (n < 5)
        return;
    uint32_t ack = le32(f + 1);
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_ACKS; ++i)
        if (c->acks[i].used && c->acks[i].ack == ack) {
            c->acks[i].used = false;
            meshcore_model_message_result(c->model, c->acks[i].message_id, MESHCORE_MESSAGE_DELIVERED, c->now_ms);
        }
}

/* Reply to the command in flight during start-up. */
static void startup_reply(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    uint8_t code = f[0];
    switch (c->step) {
    case STEP_QUERY:
        if (code != RESP_DEVICE_INFO || n < 4)
            break;
        c->info.firmware_code = f[1];
        c->info.max_contacts = (unsigned)f[2] * 2U;
        c->info.max_channels = f[3];
        if (n >= 8U + 12U)
            meshcore_companion_clean_text(f + 8, 12, c->info.build_date, sizeof(c->info.build_date) - 1U);
        if (n >= 20U + 40U)
            meshcore_companion_clean_text(f + 20, 40, c->info.manufacturer, sizeof(c->info.manufacturer) - 1U);
        if (n >= 60U + 20U)
            meshcore_companion_clean_text(f + 60, 20, c->info.firmware, sizeof(c->info.firmware) - 1U);
        logf_(c, "MeshCore: radio found: %s, firmware %s (%s, protocol %u), up to %u contacts and %u channels",
              c->info.manufacturer[0] ? c->info.manufacturer : "?", c->info.firmware[0] ? c->info.firmware : "?",
              c->info.build_date, (unsigned)c->info.firmware_code, c->info.max_contacts, c->info.max_channels);
        break;
    case STEP_HELLO: {
        /* code, type, tx power, max power, key, lat, lon, multi acks, loc
         * policy, telemetry, manual add, freq (kHz), bw (Hz), sf, cr, name */
        const size_t fixed = 4U + PUB_KEY + 8U + 4U + 8U + 2U;
        if (code != RESP_SELF_INFO || n < fixed)
            break;
        size_t i = 4;
        meshcore_model_set_self_key(c->model, f + i);
        i += PUB_KEY + 8U;
        c->multi_acks = f[i];
        c->advert_loc_policy = f[i + 1];
        c->telemetry_modes = f[i + 2];
        c->manual_add = f[i + 3];
        i += 4;
        meshcore_radio_config_t radio;
        memset(&radio, 0, sizeof(radio));
        radio.frequency_hz = le32(f + i) * 1000U;
        radio.bandwidth_hz = le32(f + i + 4);
        radio.spreading_factor = f[i + 8];
        radio.coding_rate = f[i + 9];
        radio.tx_power_dbm = (int8_t)f[2];
        radio.has_tx_power = true;
        i += 10;
        char name[MESHCORE_MODEL_NAME_SIZE];
        meshcore_companion_clean_text(f + i, n - i, name, sizeof(name) - 1U);
        if (name[0] != '\0')
            meshcore_model_set_self_name(c->model, name);
        bool radio_ok = meshcore_model_set_radio(c->model, &radio);
        logf_(c, "MeshCore: profile: \"%s\", %lu.%03lu MHz, BW %lu.%lu kHz, SF%u, CR 4/%u, %d dBm%s", name,
              (unsigned long)(radio.frequency_hz / 1000000U), (unsigned long)(radio.frequency_hz / 1000U % 1000U),
              (unsigned long)(radio.bandwidth_hz / 1000U), (unsigned long)(radio.bandwidth_hz / 100U % 10U),
              (unsigned)radio.spreading_factor, (unsigned)radio.coding_rate, (int)radio.tx_power_dbm,
              radio_ok ? "" : " (not shown: outside the values CORE5 accepts)");
        break;
    }
    case STEP_SET_TIME:
        c->info.clock_set = code == RESP_OK;
        logf_(c, "MeshCore: radio clock %s", code == RESP_OK ? "set from the Tab5" : "kept (ahead of the Tab5)");
        break;
    case STEP_GET_TIME:
        if (code == RESP_CURR_TIME && n >= 5) {
            c->radio_epoch = le32(f + 1);
            c->radio_epoch_ms = c->now_ms;
            c->has_radio_epoch = c->radio_epoch > 1600000000U; /* else never set: ages unknown */
        }
        break;
    case STEP_AUTOADD:
        if (code == RESP_AUTOADD_CONFIG && n >= 3) {
            meshcore_autoadd_t a = {.manual = c->manual_add != 0, .config = f[1], .max_hops = f[2]};
            if (a.max_hops > 64)
                a.max_hops = 64;
            if (meshcore_model_set_autoadd(c->model, &a))
                (void)meshcore_model_take_autoadd(c->model, NULL); /* it is the radio's: nothing to send */
        }
        break;
    case STEP_CONTACTS:
        if (code == RESP_CONTACTS_START && n >= 5) {
            c->info.contacts = le32(f + 1);
            c->pending_ms = c->now_ms;
            return; /* contacts follow */
        }
        if (code == RESP_CONTACT) {
            contact_frame(c, f, n);
            c->pending_ms = c->now_ms;
            return;
        }
        if (code != RESP_END_OF_CONTACTS && code != RESP_ERR)
            return;
        logf_(c, "MeshCore: %u contacts read (%u shown)", c->info.contacts, c->info.contacts_kept);
        c->channel_next = 0;
        break;
    case STEP_CHANNELS:
        if (code == RESP_CHANNEL_INFO)
            channel_info(c, f, n);
        ++c->channel_next;
        c->pending = 0;
        next_step(c);
        return;
    case STEP_SYNC:
        if (code == RESP_NO_MORE_MESSAGES || code == RESP_ERR)
            break;
        if (code == RESP_CONTACT_MSG || code == RESP_CONTACT_MSG_V3 || code == RESP_CHANNEL_MSG ||
            code == RESP_CHANNEL_MSG_V3) {
            message_frame(c, f, n);
            ++c->info.messages;
        }
        c->pending = 0;
        next_step(c); /* the next one */
        return;
    default:
        return;
    }
    c->pending = 0;
    ++c->step;
    next_step(c);
}

/* Reply to an action while ready. */
static void action_reply(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    uint8_t code = f[0];
    bool ok = code == RESP_OK;
    meshcore_model_t *m = c->model;
    unsigned int kind = c->pending_kind;
    c->pending = 0;
    switch (kind) {
    case KIND_KEEPALIVE:
        if (code == RESP_CURR_TIME && n >= 5 && le32(f + 1) > 1600000000U) {
            c->radio_epoch = le32(f + 1);
            c->radio_epoch_ms = c->now_ms;
            c->has_radio_epoch = true;
        }
        break;
    case KIND_SYNC:
        if (code == RESP_CONTACT_MSG || code == RESP_CONTACT_MSG_V3 || code == RESP_CHANNEL_MSG ||
            code == RESP_CHANNEL_MSG_V3) {
            message_frame(c, f, n);
            c->sync_wanted = true; /* there may be more */
        }
        break;
    case KIND_ADVERT:
        meshcore_model_advert_result(m, ok, c->now_ms);
        break;
    case KIND_DISCOVERY:
        if (ok) {
            c->discovery_running = true;
            c->discovery_end_ms = c->now_ms + MESHCORE_COMPANION_DISCOVERY_MS;
        } else {
            meshcore_model_end_discovery(m, false, c->now_ms);
        }
        break;
    case KIND_MESSAGE: {
        if (code == RESP_SENT && n >= 10) {
            size_t conv = 0;
            const meshcore_message_t *msg = meshcore_model_find_message(m, c->message_id, &conv);
            const meshcore_conversation_t *cv = meshcore_model_conversation(m, conv);
            meshcore_model_message_result(m, c->message_id, MESHCORE_MESSAGE_SENT, c->now_ms);
            uint32_t ack = le32(f + 2), timeout = le32(f + 6);
            if (msg != NULL && cv != NULL && cv->type == MESHCORE_CONVERSATION_DIRECT && ack != 0) {
                size_t slot = 0;
                while (slot < MESHCORE_COMPANION_MAX_ACKS && c->acks[slot].used)
                    ++slot;
                if (slot == MESHCORE_COMPANION_MAX_ACKS) /* full: the oldest gives way */
                    slot = 0, meshcore_model_message_result(m, c->acks[0].message_id, MESHCORE_MESSAGE_FAILED,
                                                            c->now_ms);
                if (timeout > 60000U)
                    timeout = 60000U;
                c->acks[slot].used = true;
                c->acks[slot].ack = ack;
                c->acks[slot].message_id = c->message_id;
                c->acks[slot].deadline_ms = c->now_ms + timeout + MESHCORE_COMPANION_ACK_MARGIN_MS;
            }
        } else {
            meshcore_model_message_result(m, c->message_id, ok ? MESHCORE_MESSAGE_SENT : MESHCORE_MESSAGE_FAILED,
                                          c->now_ms);
        }
        break;
    }
    case KIND_CHANNEL:
        meshcore_model_channel_result(m, ok, NULL);
        break;
    case KIND_CONTACT:
        meshcore_model_contact_result(m, ok, c->now_ms);
        break;
    case KIND_NAME:
        meshcore_model_name_result(m, ok);
        break;
    case KIND_RADIO:
        if (ok && c->radio_request.has_tx_power) {
            uint8_t p[2] = {CMD_SET_RADIO_TX_POWER, (uint8_t)c->radio_request.tx_power_dbm};
            if (send(c, p, 2, KIND_POWER))
                return;
            ok = false;
        }
        meshcore_model_radio_result(m, ok);
        break;
    case KIND_POWER:
        meshcore_model_radio_result(m, ok);
        break;
    case KIND_AUTOADD:
    case KIND_OTHER_PARAMS:
        if (!ok)
            logf_(c, "MeshCore: auto-add setting refused by the radio");
        break;
    case KIND_CLOCK:
        c->info.clock_set = ok;
        logf_(c, "MeshCore: radio clock %s", ok ? "set from the Tab5 (network time)" : "kept (ahead of the Tab5)");
        if (ok) { /* the radio's clock is now the host's */
            c->radio_epoch = c->host_epoch + (c->now_ms - c->host_epoch_ms) / 1000U;
            c->radio_epoch_ms = c->now_ms;
            c->has_radio_epoch = true;
        }
        break;
    case KIND_REMOVE:
        meshcore_model_remove_result(m, ok);
        break;
    case KIND_PURGE:
        c->purge_failed = c->purge_failed || !ok;
        if (ok)
            forget_key(c, c->purge_keys[c->purge_next]);
        ++c->purge_next;
        if (c->purge_next < c->purge_count) {
            const uint8_t *key = full_key(c, c->purge_keys[c->purge_next]);
            uint8_t r[1 + PUB_KEY];
            r[0] = CMD_REMOVE_CONTACT;
            if (key != NULL) {
                memcpy(r + 1, key, PUB_KEY);
                if (send(c, r, sizeof(r), KIND_PURGE))
                    return;
            }
            c->purge_failed = true;
        }
        meshcore_model_purge_result(m, !c->purge_failed);
        break;
    default:
        break;
    }
}

static void rx_log_frame(meshcore_companion_t *c, const uint8_t *f, size_t n);

static void frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    ++c->answered;
    uint8_t code = f[0];
    switch (code) { /* pushes: any time */
    case PUSH_NEW_ADVERT:
        contact_frame(c, f, n);
        return;
    case PUSH_ADVERT:
        advert_frame(c, f, n);
        return;
    case PUSH_MSG_WAITING:
        c->sync_wanted = true;
        return;
    case PUSH_SEND_CONFIRMED:
        confirmed_frame(c, f, n);
        return;
    case PUSH_CONTROL_DATA:
        control_frame(c, f, n);
        return;
    case PUSH_LOG_RX_DATA:
        rx_log_frame(c, f, n);
        return;
    default:
        if (code >= 0x80)
            return; /* other pushes: not used yet */
        break;
    }
    if (c->pending == 0)
        return; /* nothing asked */
    if (c->state == MESHCORE_COMPANION_STARTING)
        startup_reply(c, f, n);
    else if (c->state == MESHCORE_COMPANION_READY)
        action_reply(c, f, n);
}

void meshcore_companion_feed(meshcore_companion_t *c, const uint8_t *data, size_t length, uint32_t now_ms)
{
    if (c == NULL || data == NULL)
        return;
    c->now_ms = now_ms;
    for (size_t i = 0; i < length; ++i) {
        uint8_t b = data[i];
        switch (c->rx_state) {
        case RX_IDLE:
            if (b == '>')
                c->rx_state = RX_LEN1;
            break;
        case RX_LEN1:
            c->rx_want = b;
            c->rx_state = RX_LEN2;
            break;
        case RX_LEN2:
            c->rx_want |= (uint16_t)((uint16_t)b << 8);
            c->rx_got = 0;
            /* A length the firmware never sends means we are out of step:
             * look for the next '>'. */
            c->rx_state = c->rx_want > 0 && c->rx_want <= MESHCORE_COMPANION_FRAME_MAX ? RX_BODY : RX_IDLE;
            break;
        default:
            c->rx[c->rx_got++] = b;
            if (c->rx_got >= c->rx_want) {
                c->rx_state = RX_IDLE;
                frame(c, c->rx, c->rx_want);
            }
            break;
        }
    }
}

/* ---- Actions ------------------------------------------------------------ */

static uint32_t random32(meshcore_companion_t *c)
{
    uint32_t x = c->random_state ^ c->now_ms;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->random_state = x;
    return x != 0 ? x : 1U;
}

/* The radio logs a received packet only when it fits a frame with SNR and
 * RSSI (MyMesh::logRxRaw: raw length + 3 <= MAX_FRAME_SIZE): a relay is
 * seen only if header, path length, a path of up to RELAY_PATH_MARGIN
 * repeaters and the payload fit. A longer message is not tracked (it would
 * look unrelayed when it was not). */
#define RELAY_PATH_MARGIN 8U

static void track_relays(meshcore_companion_t *c, uint32_t id, const meshcore_conversation_t *cv, uint32_t timestamp,
                         const char *text)
{
    const char *name = meshcore_model_self_name(c->model);
    uint8_t payload[MESHCORE_PACKET_MAX_PAYLOAD];
    size_t size = 0;
    if (!cv->has_secret || name == NULL || name[0] == '\0' ||
        !meshcore_packet_channel_text(cv->secret, timestamp, name, text, payload, &size) ||
        3U + 2U + RELAY_PATH_MARGIN + size > MESHCORE_COMPANION_FRAME_MAX)
        return;
    size_t k = c->relay_next++ % MESHCORE_COMPANION_MAX_RELAYS;
    memcpy(c->relays[k].payload, payload, size);
    c->relays[k].size = (uint8_t)size;
    c->relays[k].message_id = id;
    c->relays[k].sent_ms = c->now_ms;
    c->relays[k].used = true;
    (void)meshcore_model_relay_tracking(c->model, id);
}

/* PUSH_CODE_LOG_RX_DATA: SNR x 4, RSSI, the raw packet. A relay of a
 * channel message sent here has exactly its payload. */
static void rx_log_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    ++c->rx_log_frames;
    meshcore_packet_t p;
    if (n < 4 || !meshcore_packet_parse(f + 3, n - 3, &p) || p.type != MESHCORE_PACKET_TYPE_GRP_TXT)
        return;
    for (size_t k = 0; k < MESHCORE_COMPANION_MAX_RELAYS; ++k) {
        if (!c->relays[k].used)
            continue;
        if (c->now_ms - c->relays[k].sent_ms > MESHCORE_COMPANION_RELAY_WINDOW_MS) {
            c->relays[k].used = false;
            continue;
        }
        if (p.payload_size == c->relays[k].size && memcmp(p.payload, c->relays[k].payload, p.payload_size) == 0) {
            ++c->relays_heard;
            if (!meshcore_model_relay_heard(c->model, c->relays[k].message_id, p.path, p.hash_size, p.hash_count,
                                            (int8_t)f[1]))
                c->relays[k].used = false; /* the message went (deleted) */
            return;
        }
    }
}

static bool send_message(meshcore_companion_t *c, uint32_t id)
{
    size_t conv = 0;
    const meshcore_message_t *msg = meshcore_model_find_message(c->model, id, &conv);
    const meshcore_conversation_t *cv = meshcore_model_conversation(c->model, conv);
    if (msg == NULL || cv == NULL)
        return false; /* erased meanwhile */
    size_t len = strlen(msg->text);
    uint8_t f[MESHCORE_COMPANION_FRAME_MAX];
    size_t n;
    if (cv->type == MESHCORE_CONVERSATION_CHANNEL) {
        if (7U + len > sizeof(f))
            return false;
        uint32_t timestamp = epoch_now(c);
        f[0] = CMD_SEND_CHANNEL_TXT_MSG;
        f[1] = TXT_TYPE_PLAIN;
        f[2] = cv->channel;
        put32(f + 3, timestamp);
        memcpy(f + 7, msg->text, len);
        n = 7U + len;
        track_relays(c, id, cv, timestamp, msg->text);
    } else {
        if (13U + len > sizeof(f))
            return false;
        f[0] = CMD_SEND_TXT_MSG;
        f[1] = TXT_TYPE_PLAIN;
        f[2] = (uint8_t)(msg->attempts > 0 ? msg->attempts - 1U : 0U);
        put32(f + 3, epoch_now(c));
        memcpy(f + 7, cv->key, MESHCORE_MODEL_KEY_PREFIX);
        memcpy(f + 13, msg->text, len);
        n = 13U + len;
    }
    c->message_id = id;
    return send(c, f, n, KIND_MESSAGE);
}

/* At most one command per call, only when none is in flight. */
static void take_action(meshcore_companion_t *c)
{
    meshcore_model_t *m = c->model;
    uint32_t id;
    if (meshcore_model_take_outgoing(m, &id)) {
        if (!send_message(c, id))
            meshcore_model_message_result(m, id, MESHCORE_MESSAGE_FAILED, c->now_ms);
        return;
    }
    if (c->sync_wanted) {
        c->sync_wanted = false;
        send_simple(c, CMD_SYNC_NEXT_MESSAGE, KIND_SYNC);
        return;
    }
    if (c->clock_wanted) {
        c->clock_wanted = false;
        if (c->has_host_epoch) {
            uint8_t f[5];
            f[0] = CMD_SET_DEVICE_TIME;
            put32(f + 1, c->host_epoch + (c->now_ms - c->host_epoch_ms) / 1000U);
            send(c, f, sizeof(f), KIND_CLOCK);
            return;
        }
    }
    meshcore_advert_scope_t scope;
    if (meshcore_model_take_advert(m, &scope)) {
        uint8_t f[2] = {CMD_SEND_SELF_ADVERT, scope == MESHCORE_ADVERT_FLOOD ? 1 : 0};
        if (!send(c, f, 2, KIND_ADVERT))
            meshcore_model_advert_result(m, false, c->now_ms);
        return;
    }
    if (!c->discovery_running && meshcore_model_take_discovery(m, c->now_ms)) {
        /* Zero-hop control request, prefix-only replies, repeaters and
         * sensors (the only firmwares that answer). */
        uint8_t f[7];
        f[0] = CMD_SEND_CONTROL_DATA;
        f[1] = DISCOVER_REQ | 1U;
        f[2] = (uint8_t)((1U << MESHCORE_NODE_REPEATER) | (1U << MESHCORE_NODE_SENSOR));
        c->discovery_tag = random32(c);
        put32(f + 3, c->discovery_tag);
        if (!send(c, f, sizeof(f), KIND_DISCOVERY))
            meshcore_model_end_discovery(m, false, c->now_ms);
        return;
    }
    char name[MESHCORE_MODEL_NAME_SIZE];
    uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET], slot;
    if (meshcore_model_take_channel(m, name, secret, &slot)) {
        uint8_t f[2U + 32U + 16U];
        memset(f, 0, sizeof(f));
        f[0] = CMD_SET_CHANNEL;
        f[1] = slot;
        memcpy(f + 2, name, strnlen(name, 32));
        memcpy(f + 34, secret, 16);
        if (!send(c, f, sizeof(f), KIND_CHANNEL))
            meshcore_model_channel_result(m, false, NULL);
        return;
    }
    uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    meshcore_node_type_t type;
    if (meshcore_model_take_contact(m, name, key, &type)) {
        uint8_t f[1U + PUB_KEY + 3U + PATH_MAX_BYTES + 32U + 4U];
        memset(f, 0, sizeof(f));
        f[0] = CMD_ADD_UPDATE_CONTACT;
        memcpy(f + 1, key, PUB_KEY);
        f[1 + PUB_KEY] = (uint8_t)type;
        f[1 + PUB_KEY + 2] = 0xFF; /* path unknown: flood until one is learnt */
        memcpy(f + 1 + PUB_KEY + 3 + PATH_MAX_BYTES, name, strnlen(name, 32));
        remember_key(c, key);
        if (!send(c, f, sizeof(f), KIND_CONTACT))
            meshcore_model_contact_result(m, false, c->now_ms);
        return;
    }
    if (meshcore_model_take_name(m, name)) {
        uint8_t f[1U + 32U];
        size_t len = strnlen(name, 31);
        f[0] = CMD_SET_ADVERT_NAME;
        memcpy(f + 1, name, len);
        if (!send(c, f, 1U + len, KIND_NAME))
            meshcore_model_name_result(m, false);
        return;
    }
    if (meshcore_model_take_radio(m, &c->radio_request)) {
        uint8_t f[11];
        f[0] = CMD_SET_RADIO_PARAMS;
        put32(f + 1, c->radio_request.frequency_hz / 1000U);
        put32(f + 5, c->radio_request.bandwidth_hz);
        f[9] = c->radio_request.spreading_factor;
        f[10] = c->radio_request.coding_rate;
        if (!send(c, f, sizeof(f), KIND_RADIO))
            meshcore_model_radio_result(m, false);
        return;
    }
    meshcore_autoadd_t autoadd;
    if (meshcore_model_take_autoadd(m, &autoadd)) {
        /* Manual mode first (SET_OTHER_PARAMS keeps the other fields read
         * at start-up), then the types and hop limit. */
        if ((autoadd.manual ? 1U : 0U) != c->manual_add) {
            c->manual_add = autoadd.manual ? 1U : 0U;
            uint8_t f[5] = {CMD_SET_OTHER_PARAMS, c->manual_add, c->telemetry_modes, c->advert_loc_policy,
                            c->multi_acks};
            (void)meshcore_model_set_autoadd(m, &autoadd); /* requeue the types for the next command */
            send(c, f, sizeof(f), KIND_OTHER_PARAMS);
            return;
        }
        uint8_t f[3] = {CMD_SET_AUTOADD_CONFIG, autoadd.config, autoadd.max_hops};
        send(c, f, sizeof(f), KIND_AUTOADD);
        return;
    }
    meshcore_conversation_type_t rtype;
    uint8_t prefix[MESHCORE_MODEL_KEY_PREFIX], channel;
    if (meshcore_model_take_remove(m, &rtype, prefix, &channel)) {
        if (rtype == MESHCORE_CONVERSATION_CHANNEL) {
            uint8_t f[2U + 32U + 16U];
            memset(f, 0, sizeof(f));
            f[0] = CMD_SET_CHANNEL;
            f[1] = channel;
            if (!send(c, f, sizeof(f), KIND_REMOVE))
                meshcore_model_remove_result(m, false);
            return;
        }
        const uint8_t *full = full_key(c, prefix);
        uint8_t f[1 + PUB_KEY];
        f[0] = CMD_REMOVE_CONTACT;
        if (full == NULL) {
            logf_(c, "MeshCore: contact %02X%02X%02X not removed (full key unknown)", prefix[0], prefix[1],
                  prefix[2]);
            meshcore_model_remove_result(m, false);
            return;
        }
        memcpy(f + 1, full, PUB_KEY);
        forget_key(c, prefix);
        if (!send(c, f, sizeof(f), KIND_REMOVE))
            meshcore_model_remove_result(m, false);
        return;
    }
    if (meshcore_model_take_purge(m, c->purge_keys, MESHCORE_MODEL_MAX_NODES, &c->purge_count)) {
        c->purge_next = 0;
        c->purge_failed = false;
        const uint8_t *full = c->purge_count > 0 ? full_key(c, c->purge_keys[0]) : NULL;
        uint8_t f[1 + PUB_KEY];
        f[0] = CMD_REMOVE_CONTACT;
        if (full == NULL) {
            meshcore_model_purge_result(m, false);
            return;
        }
        memcpy(f + 1, full, PUB_KEY);
        if (!send(c, f, sizeof(f), KIND_PURGE))
            meshcore_model_purge_result(m, false);
        return;
    }
    /* Not written yet: refused now rather than left waiting. */
    if (meshcore_model_take_status(m, NULL, NULL)) {
        logf_(c, "MeshCore: status / telemetry requests are not supported yet");
        meshcore_model_status_result(m, NULL, c->now_ms);
        return;
    }
    if (meshcore_model_take_login(m, NULL, NULL)) {
        logf_(c, "MeshCore: room login is not supported yet");
        meshcore_model_login_result(m, false);
        return;
    }
    if (due(c->now_ms, c->keepalive_ms)) {
        c->keepalive_ms = c->now_ms + MESHCORE_COMPANION_KEEPALIVE_MS;
        send_simple(c, CMD_GET_DEVICE_TIME, KIND_KEEPALIVE);
    }
}

/* Without a radio, nothing can be done: actions fail at once. */
static void refuse_actions(meshcore_companion_t *c)
{
    meshcore_model_t *m = c->model;
    uint32_t id;
    while (meshcore_model_take_outgoing(m, &id))
        meshcore_model_message_result(m, id, MESHCORE_MESSAGE_FAILED, c->now_ms);
    if (meshcore_model_take_advert(m, NULL))
        meshcore_model_advert_result(m, false, c->now_ms);
    if (meshcore_model_take_discovery(m, c->now_ms))
        meshcore_model_end_discovery(m, false, c->now_ms);
    if (meshcore_model_take_channel(m, NULL, NULL, NULL))
        meshcore_model_channel_result(m, false, NULL);
    if (meshcore_model_take_contact(m, NULL, NULL, NULL))
        meshcore_model_contact_result(m, false, c->now_ms);
    if (meshcore_model_take_name(m, NULL))
        meshcore_model_name_result(m, false);
    if (meshcore_model_take_radio(m, NULL))
        meshcore_model_radio_result(m, false);
    if (meshcore_model_take_remove(m, NULL, NULL, NULL))
        meshcore_model_remove_result(m, false);
    if (meshcore_model_take_purge(m, NULL, 0, NULL))
        meshcore_model_purge_result(m, false);
    if (meshcore_model_take_status(m, NULL, NULL))
        meshcore_model_status_result(m, NULL, c->now_ms);
    if (meshcore_model_take_login(m, NULL, NULL))
        meshcore_model_login_result(m, false);
    /* The auto-add setting stays queued: it is sent once the radio is back. */
}

void meshcore_companion_tick(meshcore_companion_t *c, uint32_t now_ms)
{
    if (c == NULL)
        return;
    c->now_ms = now_ms;
    meshcore_model_set_time(c->model, now_ms);
    if (c->state == MESHCORE_COMPANION_IDLE)
        return;
    if (c->state == MESHCORE_COMPANION_WAITING) {
        refuse_actions(c);
        if (due(now_ms, c->retry_ms))
            meshcore_companion_start(c, now_ms);
        return;
    }
    if (c->pending != 0 && due(now_ms, c->pending_ms + MESHCORE_COMPANION_REPLY_MS)) {
        if (c->state == MESHCORE_COMPANION_STARTING && c->step == STEP_CHANNELS) {
            ++c->channel_next; /* a slot without answer: go on */
            c->pending = 0;
            next_step(c);
            return;
        }
        lose(c, c->answered == 0 ? "no answer from the radio module"
                                 : c->state == MESHCORE_COMPANION_READY ? "radio module lost"
                                                                        : "radio module stopped answering");
        return;
    }
    if (c->state != MESHCORE_COMPANION_READY)
        return;
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_ACKS; ++i)
        if (c->acks[i].used && due(now_ms, c->acks[i].deadline_ms)) {
            c->acks[i].used = false;
            meshcore_model_message_result(c->model, c->acks[i].message_id, MESHCORE_MESSAGE_FAILED, now_ms);
        }
    if (c->discovery_running && due(now_ms, c->discovery_end_ms)) {
        c->discovery_running = false;
        meshcore_model_end_discovery(c->model, true, now_ms);
    }
    if (c->pending == 0)
        take_action(c);
}

meshcore_companion_state_t meshcore_companion_state(const meshcore_companion_t *c)
{
    return c != NULL ? c->state : MESHCORE_COMPANION_IDLE;
}

const meshcore_companion_info_t *meshcore_companion_info(const meshcore_companion_t *c)
{
    return c != NULL ? &c->info : NULL;
}

unsigned int meshcore_companion_silent_starts(const meshcore_companion_t *c)
{
    return c != NULL ? c->silent_starts : 0;
}
