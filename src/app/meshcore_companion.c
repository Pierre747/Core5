/* MeshCore companion protocol, see meshcore_companion.h. Codes and frame
 * layouts are those of examples/companion_radio/MyMesh.cpp. Every frame from
 * the radio is external input: lengths are checked before each field is
 * read, texts are cleaned to strict UTF-8 before they reach the model. */
#include "meshcore_companion.h"
#include "meshcore_i18n.h"
#include "meshcore_keys.h"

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
#define CMD_SET_ADVERT_LATLON 14
#define CMD_RESET_PATH 13
#define CMD_REMOVE_CONTACT 15
#define CMD_DEVICE_QUERY 22
#define CMD_GET_BATT_AND_STORAGE 20 /* 0.9.40 */
#define CMD_GET_CONTACT_BY_KEY 30
#define CMD_GET_CHANNEL 31
#define CMD_SEND_LOGIN 26
#define CMD_SEND_STATUS_REQ 27
#define CMD_SET_CHANNEL 32
#define CMD_SEND_TRACE_PATH 36
#define CMD_SET_OTHER_PARAMS 38
#define CMD_SEND_TELEMETRY_REQ 39
#define CMD_SEND_CONTROL_DATA 55
#define CMD_GET_STATS 56
#define STATS_TYPE_RADIO 1
#define CMD_SET_AUTOADD_CONFIG 58
#define CMD_GET_AUTOADD_CONFIG 59
#define CMD_SET_PATH_HASH_MODE 61
#define CMD_GET_ADVERT_PATH 42 /* 0.9.49 */
#define CMD_SEND_BINARY_REQ 50
#define CMD_SEND_ANON_REQ 57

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
#define RESP_BATT_AND_STORAGE 12 /* 0.9.40: millivolts, then storage used/total (KB) */
#define RESP_DEVICE_INFO 13
#define RESP_CONTACT_MSG_V3 16
#define RESP_CHANNEL_MSG_V3 17
#define RESP_CHANNEL_INFO 18
#define RESP_STATS 24
#define RESP_AUTOADD_CONFIG 25
#define PUSH_ADVERT 0x80
#define PUSH_SEND_CONFIRMED 0x82
#define PUSH_MSG_WAITING 0x83
#define PUSH_LOGIN_SUCCESS 0x85
#define PUSH_LOGIN_FAIL 0x86
#define PUSH_STATUS_RESPONSE 0x87
#define PUSH_LOG_RX_DATA 0x88
#define PUSH_TRACE_DATA 0x89
#define PUSH_NEW_ADVERT 0x8A
#define PUSH_TELEMETRY_RESPONSE 0x8B
#define PUSH_CONTROL_DATA 0x8E
#define PUSH_BINARY_RESPONSE 0x8C /* 0.9.49: [code, 0, tag (4), answer] */
#define RESP_ADVERT_PATH 22       /* [code, received (4), path length, path] */
#define REQ_TYPE_GET_STATUS 0x01
#define REQ_TYPE_GET_NEIGHBOURS 0x06
#define REQ_TYPE_GET_OWNER_INFO 0x07
#define ANON_REQ_TYPE_OWNER 0x02
#define ANON_REQ_TYPE_BASIC 0x03

#define PUB_KEY 32U
#define PATH_MAX_BYTES 64U
#define CONTACT_FRAME (1U + PUB_KEY + 3U + PATH_MAX_BYTES + 32U + 16U) /* 148 */
#define TXT_TYPE_PLAIN 0
#define TXT_TYPE_CLI_DATA 1 /* 1.2.0: a console command to a node, and its answer */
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
    KIND_BATTERY,    /* 0.9.40: CMD_GET_BATT_AND_STORAGE */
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
    KIND_CLOCK,
    KIND_PATH_HASH,  /* CMD_SET_PATH_HASH_MODE */
    KIND_LATLON,     /* CMD_SET_ADVERT_LATLON, then KIND_LOC_POLICY */
    KIND_LOC_POLICY, /* CMD_SET_OTHER_PARAMS with the advert location policy */
    KIND_FAV_READ,   /* CMD_GET_CONTACT_BY_KEY, then KIND_FAV_WRITE */
    KIND_FAV_WRITE,  /* CMD_ADD_UPDATE_CONTACT, the record as read, flag changed */
    KIND_STATS,      /* CMD_GET_STATS, radio */
    KIND_LOGIN,  /* CMD_SEND_LOGIN: RESP_SENT, then PUSH_LOGIN_SUCCESS / FAIL */
    KIND_REQUEST, /* CMD_SEND_STATUS_REQ / TELEMETRY_REQ: RESP_SENT, then the answer push */
    KIND_ADMIN,   /* 1.2.0: CMD_SEND_TXT_MSG of type CLI: RESP_SENT, then its answer as a CLI text */
    KIND_RESET_PATH, /* CMD_RESET_PATH before a DM's last send (0.9.14), then KIND_MESSAGE */
    KIND_TRACE_READ, /* CMD_GET_CONTACT_BY_KEY: the route as the radio has it now, then KIND_TRACE */
    KIND_TRACE,      /* CMD_SEND_TRACE_PATH: RESP_SENT, then PUSH_CODE_TRACE_DATA */
    KIND_NAME_READ,  /* CMD_GET_CONTACT_BY_KEY: the record again after an advert (0.9.44, whole since 0.9.49) */
    KIND_INQUIRY     /* 0.9.49: a step of the inquiry after DISCOVER */
};

/* 0.9.49: steps of an inquiry (c->inq.step), and where each one is. */
enum { INQ_NONE, INQ_READ, INQ_PATH, INQ_OWNER, INQ_CLOCK, INQ_LOGIN, INQ_STATUS, INQ_INFO, INQ_NEIGHBOURS, INQ_END };
enum { PH_DUE, PH_SENT, PH_WAIT };

/* Stages of a request to a node (c->req.stage). */
enum { REQ_NONE, REQ_LOGIN_SENT, REQ_LOGIN_WAIT, REQ_STATUS_DUE, REQ_STATUS_SENT, REQ_STATUS_WAIT, REQ_ADMIN_SENT,
       REQ_ADMIN_WAIT };
static void req_end(meshcore_companion_t *c, const meshcore_node_status_t *st, meshcore_status_failure_t why);
static void inq_reset(meshcore_companion_t *c);
static uint32_t random32(meshcore_companion_t *c);
static void record_read(meshcore_companion_t *c, const uint8_t *f);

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
        if (frame[0] != CMD_DEVICE_QUERY) /* 0.9.41: the first word of a start with no port yet: nothing to tell */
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

/* 0.9.44: a node the radio keeps, whose full key is known: its record is
 * read again (take_action) for the name the radio took from its last advert
 * (an advert of a known contact comes as PUSH_CODE_ADVERT, the key alone).
 * So a node found by DISCOVER gets its name, and a node renamed by its
 * owner is renamed here too. Once per key in the queue; a full queue drops
 * the request (the next advert asks again). */
static void want_name(meshcore_companion_t *c, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    const meshcore_node_t *n = meshcore_model_find_node(c->model, key);
    if (n == NULL || n->pending || full_key(c, key) == NULL)
        return;
    for (size_t i = 0; i < c->name_read_count; ++i)
        if (memcmp(c->name_reads[i], key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return;
    if (c->name_read_count >= MESHCORE_COMPANION_MAX_NAME_READS)
        return;
    memcpy(c->name_reads[c->name_read_count++], key, MESHCORE_MODEL_KEY_PREFIX);
}

/* The next key of a purge (or wipe) the radio keeps, from purge_next on.
 * Nodes only heard (not among the radio's contacts) have nothing to remove
 * there: skipped (0.9.21). False when none is left, or on a send failure
 * (purge_failed set). */
static bool purge_send_next(meshcore_companion_t *c)
{
    for (; c->purge_next < c->purge_count; ++c->purge_next) {
        const uint8_t *key = full_key(c, c->purge_keys[c->purge_next]);
        if (key == NULL)
            continue;
        uint8_t r[1 + PUB_KEY];
        r[0] = CMD_REMOVE_CONTACT;
        memcpy(r + 1, key, PUB_KEY);
        if (send(c, r, sizeof(r), KIND_PURGE))
            return true;
        c->purge_failed = true;
        return false;
    }
    return false;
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
    c->name_read_count = 0;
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
            c->battery_ms = c->now_ms + MESHCORE_COMPANION_BATTERY_FIRST_MS;
            meshcore_model_set_link(c->model, MESHCORE_LINK_CONNECTED, c->now_ms);
            logf_(c, "MeshCore: ready, %u contacts on the radio (%u shown), %u channels, %u waiting messages read",
                  c->info.contacts, c->info.contacts_kept, c->info.channels, c->info.messages);
            return;
        }
    }
}

static bool send_message(meshcore_companion_t *c, uint32_t id);
static void send_trace(meshcore_companion_t *c, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
static void trace_frame(meshcore_companion_t *c, const uint8_t *f, size_t n);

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
    case KIND_PATH_HASH: meshcore_model_path_hash_result(m, false); break;
    case KIND_LATLON:
    case KIND_LOC_POLICY: meshcore_model_advert_location_result(m, false); break;
    case KIND_FAV_READ:
    case KIND_FAV_WRITE: meshcore_model_favourite_result(m, false); break;
    case KIND_STATS: meshcore_model_radio_stats_result(m, NULL); break;
    case KIND_RESET_PATH: meshcore_model_message_result(m, c->message_id, MESHCORE_MESSAGE_FAILED, c->now_ms); break;
    default: break;
    }
    if (c->discovery_running || kind == KIND_DISCOVERY) {
        c->discovery_running = false;
        meshcore_model_end_discovery(m, false, c->now_ms);
    }
    if (kind == KIND_TRACE_READ || kind == KIND_TRACE || c->trace_waiting) {
        c->trace_waiting = false;
        meshcore_model_trace_result(m, NULL, MESHCORE_TRACE_FAIL_NO_RADIO, c->now_ms);
    }
    if (c->req.stage != REQ_NONE)
        req_end(c, NULL, MESHCORE_STATUS_FAIL_NO_RADIO);
    inq_reset(c); /* 0.9.49: asked again at the next DISCOVER */
    memset(c->logged, 0, sizeof(c->logged)); /* the radio restarts: its sessions with it */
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
/* Route of a contact record (0.9.14): out_path_len 0xFF unknown (flood);
 * else the low six bits count the hops, the top two give the bytes per hop
 * minus one. */
static void contact_route(const uint8_t *f, meshcore_node_t *node)
{
    uint8_t path_len = f[1 + PUB_KEY + 2];
    node->has_path = false;
    node->path_hash_size = node->path_hops = 0;
    if (path_len == 0xFFU)
        return;
    uint8_t size = (uint8_t)((path_len >> 6) + 1U), hops = (uint8_t)(path_len & 0x3FU);
    if (size > 3U || (size_t)size * hops > MESHCORE_MODEL_PATH_BYTES)
        return; /* longer than kept: as unknown */
    node->has_path = true;
    node->path_hash_size = size;
    node->path_hops = hops;
    memcpy(node->path, f + 1 + PUB_KEY + 3, (size_t)size * hops);
}

/* A contact record (RESP_CONTACT, PUSH_NEW_ADVERT) into node: everything
 * it carries (0.9.49: also for a record read again). */
static void parse_contact(meshcore_companion_t *c, const uint8_t *f, meshcore_node_t *node)
{
    size_t i = 1 + PUB_KEY;
    uint8_t type = f[i], flags = f[i + 1];
    i += 3 + PATH_MAX_BYTES;
    memset(node, 0, sizeof(*node));
    memcpy(node->key, f + 1, MESHCORE_MODEL_KEY_PREFIX);
    meshcore_companion_clean_text(f + i, 32, node->name, MESHCORE_MODEL_NAME_SIZE - 1U);
    i += 32;
    i += 4; /* last advert, the sender's own clock */
    int32_t lat = (int32_t)le32(f + i), lon = (int32_t)le32(f + i + 4);
    i += 8;
    uint32_t lastmod = le32(f + i);
    contact_route(f, node);
    node->type = node_type(type);
    node->favourite = (flags & 0x01U) != 0; /* MeshCore's favourite bit */
    node->last_heard_ms = f[0] == PUSH_NEW_ADVERT ? c->now_ms : heard_ms(c, lastmod);
    if ((lat != 0 || lon != 0) && lat >= -90000000L && lat <= 90000000L && lon >= -180000000L &&
        lon <= 180000000L) {
        node->has_location = true;
        node->latitude_e6 = lat;
        node->longitude_e6 = lon;
    }
}

static void contact_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    if (n < CONTACT_FRAME)
        return;
    const uint8_t *key = f + 1;
    uint8_t path_len = f[1 + PUB_KEY + 2];
    meshcore_node_t node;
    parse_contact(c, f, &node);
    remember_key(c, key);
    /* First time heard (PUSH_CODE_NEW_ADVERT): known to nobody yet. The
     * radio sends it both when it adds the node itself and when its auto-add
     * leaves this type out; then it does not keep it (pending, 0.8.2: it
     * came back as new after every start, and could not be added). */
    bool fresh = f[0] == PUSH_NEW_ADVERT && meshcore_model_find_node(c->model, node.key) == NULL;
    if (f[0] == PUSH_NEW_ADVERT) /* heard again, still not kept: still pending */
        node.pending = !meshcore_model_autoadd_allows(c->model, node.type,
                                                       path_len == 0xFFU ? 0U : (unsigned)(path_len & 0x3FU));
    if (meshcore_model_heard_node(c->model, &node) && f[0] == RESP_CONTACT)
        ++c->info.contacts_kept;
    if (fresh) {
        meshcore_model_new_contact(c->model, node.key, c->now_ms);
        /* PUSH_CODE_NEW_ADVERT: the radio does not keep it (auto-add off
         * for its type); after a restart it comes again as new. */
        logf_(c, "MeshCore: node %02X%02X%02X \"%s\" heard, not in the radio's contacts", key[0], key[1], key[2],
              node.name);
    }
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
        snprintf(name, sizeof(name), _("Channel %u"), (unsigned)slot);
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

static uint32_t payload_hash(const uint8_t *p, size_t n);
static void message_packet(meshcore_companion_t *c, uint32_t id, uint32_t hash, const uint8_t *sender_key);

/* 1.2.0: a console answer (a CLI text from a node): cleaned line by line,
 * the line breaks kept; it answers the command waiting for it. */
static void admin_answer(meshcore_companion_t *c, const uint8_t *prefix, const uint8_t *raw, size_t n)
{
    char text[MESHCORE_MODEL_ADMIN_REPLY_SIZE], piece[MESHCORE_MODEL_ADMIN_REPLY_SIZE];
    size_t used = 0, start = 0;
    text[0] = '\0';
    for (size_t k = 0; k <= n; ++k) {
        if (k < n && raw[k] != '\n')
            continue;
        size_t len = k - start;
        if (len > 0 && raw[start + len - 1U] == '\r')
            --len;
        meshcore_companion_clean_text(raw + start, len, piece, sizeof(piece) - 1U);
        if (piece[0] != '\0' && used + strlen(piece) + 2U < sizeof(text))
            used += (size_t)snprintf(text + used, sizeof(text) - used, "%s%s", used > 0 ? "\n" : "", piece);
        start = k + 1U;
    }
    bool awaited = (c->req.stage == REQ_ADMIN_SENT || c->req.stage == REQ_ADMIN_WAIT) &&
                   memcmp(c->req.key, prefix, MESHCORE_MODEL_KEY_PREFIX) == 0;
    if (awaited) {
        c->req.stage = REQ_NONE;
        c->req.admin = false;
    }
    logf_(c, "MeshCore: admin answer from %02X%02X%02X (%u bytes)%s", prefix[0], prefix[1], prefix[2],
          (unsigned)used, awaited ? "" : ", not awaited");
    (void)meshcore_model_admin_reply(c->model, prefix, text, c->now_ms);
}

static void message_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    size_t i = 1;
    bool v3 = f[0] == RESP_CONTACT_MSG_V3 || f[0] == RESP_CHANNEL_MSG_V3;
    bool channel = f[0] == RESP_CHANNEL_MSG || f[0] == RESP_CHANNEL_MSG_V3;
    meshcore_reception_t rx = {0};
    if (v3) {
        rx.has_snr = true; /* 0.9.44 */
        rx.snr_quarter_db = (int8_t)f[1];
        i += 3; /* SNR, two reserved bytes */
    }
    char text[MESHCORE_MODEL_TEXT_SIZE];
    uint32_t id = 0;
    if (channel) {
        if (n < i + 7U)
            return;
        uint8_t slot = f[i];
        int hops = hops_of(f[i + 1]);
        rx.direct_route = f[i + 1] == 0xFF;
        uint8_t txt_type = f[i + 2];
        rx.sent_epoch = le32(f + i + 3);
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
            !meshcore_model_receive_message_with(c->model, conv, sender, text, hops, &rx, c->now_ms, &id)) {
            logf_(c, "MeshCore: message of channel %u dropped", (unsigned)slot);
            return;
        }
        /* 0.9.44: its packet, built again as the sender's radio made it. */
        const meshcore_conversation_t *cv = meshcore_model_conversation(c->model, conv);
        uint8_t payload[MESHCORE_PACKET_MAX_PAYLOAD];
        size_t size = 0;
        if (cv != NULL && cv->has_secret && colon != NULL &&
            meshcore_packet_channel_text(cv->secret, rx.sent_epoch, sender, body, payload, &size))
            message_packet(c, id, payload_hash(payload, size), NULL);
        return;
    }
    if (n < i + 12U)
        return;
    const uint8_t *prefix = f + i;
    int hops = hops_of(f[i + 6]);
    rx.direct_route = f[i + 6] == 0xFF;
    uint8_t txt_type = f[i + 7];
    rx.sent_epoch = le32(f + i + 8);
    i += 12;
    if (txt_type == TXT_TYPE_CLI_DATA) { /* 1.2.0: a console answer, never a conversation */
        admin_answer(c, prefix, f + i, n > i ? n - i : 0U);
        return;
    }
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
        !meshcore_model_receive_message_with(c->model, conv, sender, text, hops, &rx, c->now_ms, &id)) {
        logf_(c, "MeshCore: direct message dropped");
        return;
    }
    message_packet(c, id, 0, prefix); /* 0.9.44: its packet, by sender */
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
    /* 0.9.49: the whole public key (asked so): the radio's record can be
     * read, and the node asked on air after the discovery. */
    bool whole = n >= 4U + 6U + PUB_KEY;
    if (whole)
        remember_key(c, p + 6);
    const meshcore_node_t *known = meshcore_model_find_node(c->model, p + 6);
    bool nameless = known == NULL || known->name[0] == '\0' || !known->has_location;
    if (meshcore_model_discovery_reply(c->model, p + 6, NULL, node_type(p[0] & 0x0FU), snr_tenth, c->now_ms) &&
        nameless && !whole)
        want_name(c, p + 6); /* the inquiry reads the record of the others */
}

/* 0.9.49: a record read again (after an advert, or by an inquiry): all it
 * carries goes to the model, not only the name: the position it
 * advertised, its type, the route, the favourite mark. The node's signal
 * and the time it was last heard stay as they are when newer. */
static void record_read(meshcore_companion_t *c, const uint8_t *f)
{
    meshcore_node_t node;
    parse_contact(c, f, &node);
    remember_key(c, f + 1);
    const meshcore_node_t *old = meshcore_model_find_node(c->model, node.key);
    if (old != NULL) {
        meshcore_node_t before = *old;
        node.rssi_dbm = before.rssi_dbm;
        node.snr_tenth_db = before.snr_tenth_db;
        node.has_signal = before.has_signal;
        node.battery_percent = before.battery_percent;
        node.has_battery = before.has_battery;
        if ((int32_t)(before.last_heard_ms - node.last_heard_ms) > 0)
            node.last_heard_ms = before.last_heard_ms;
        if (node.name[0] == '\0')
            memcpy(node.name, before.name, sizeof(node.name)); /* nameless in the radio: keep ours */
        if (node.type == MESHCORE_NODE_UNKNOWN)
            node.type = before.type;
        bool renamed = node.name[0] != '\0' && strcmp(node.name, before.name) != 0;
        bool moved = node.has_location && (!before.has_location || node.latitude_e6 != before.latitude_e6 ||
                                           node.longitude_e6 != before.longitude_e6);
        if (meshcore_model_heard_node(c->model, &node)) {
            if (renamed)
                logf_(c, "MeshCore: node %02X%02X%02X now named \"%s\" (radio's contacts)", f[1], f[2], f[3],
                      node.name);
            if (moved)
                logf_(c, "MeshCore: node %02X%02X%02X placed at %.5f, %.5f (its advert)", f[1], f[2], f[3],
                      node.latitude_e6 / 1e6, node.longitude_e6 / 1e6);
        }
        return;
    }
    if (meshcore_model_heard_node(c->model, &node))
        logf_(c, "MeshCore: node %02X%02X%02X \"%s\" read from the radio's contacts", f[1], f[2], f[3], node.name);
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
    want_name(c, node.key); /* 0.9.44: the name the radio took from this advert */
    meshcore_model_contact_heard(c->model, node.key, c->now_ms); /* DMs waiting for it go again */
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
        if (n >= 82U && f[81] < MESHCORE_PATH_HASH_MODES) /* protocol 10+: repeat (80), path hash mode (81) */
            meshcore_model_set_path_hash_mode(c->model, f[81]);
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
        meshcore_advert_location_t where = {
            .latitude_e6 = (int32_t)le32(f + i + PUB_KEY), .longitude_e6 = (int32_t)le32(f + i + PUB_KEY + 4U)};
        i += PUB_KEY + 8U;
        c->multi_acks = f[i];
        c->advert_loc_policy = f[i + 1];
        where.share = c->advert_loc_policy != 0;
        meshcore_model_set_advert_location(c->model, &where); /* refused if out of range */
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

/* ---- Requests to a node: guest login, then status or telemetry (0.6.12) ---
 * MeshCore repeaters and sensors answer requests only from a client in their
 * access list (simple_repeater: onPeerDataRecv). A login with an empty
 * password adds us as a guest when the node's guest password is empty (its
 * default); the session is remembered so the next request goes straight. A
 * room login is the same exchange with the user's password. */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }

static bool is_logged(const meshcore_companion_t *c, const uint8_t *prefix)
{
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_LOGINS; ++i)
        if (memcmp(c->logged[i], prefix, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return true;
    return false;
}

static void set_logged(meshcore_companion_t *c, const uint8_t *prefix, bool on)
{
    static const uint8_t none[MESHCORE_MODEL_KEY_PREFIX];
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_LOGINS; ++i)
        if (memcmp(c->logged[i], prefix, MESHCORE_MODEL_KEY_PREFIX) == 0) {
            if (!on)
                memset(c->logged[i], 0, MESHCORE_MODEL_KEY_PREFIX);
            return;
        }
    if (!on || memcmp(prefix, none, sizeof(none)) == 0)
        return;
    memcpy(c->logged[c->logged_next], prefix, MESHCORE_MODEL_KEY_PREFIX);
    c->logged_next = (c->logged_next + 1U) % MESHCORE_COMPANION_MAX_LOGINS;
}

static const char *const why_text[] = {"answer received", "no answer in time", "guest login refused",
                                       "not in the radio's contacts", "no radio"};

/* 1.2.0: the end of an admin login or of a console command. */
static void admin_end(meshcore_companion_t *c, meshcore_admin_failure_t why)
{
    bool login = c->req.stage == REQ_LOGIN_SENT || c->req.stage == REQ_LOGIN_WAIT;
    static const char *const text[] = {"done", "no answer in time", "password refused", "guest rights only",
                                       "not in the radio's contacts", "no radio"};
    c->req.stage = REQ_NONE;
    c->req.admin = false;
    logf_(c, "MeshCore: admin %s %02X%02X%02X: %s", login ? "login to" : "command to", c->req.key[0], c->req.key[1],
          c->req.key[2], text[why]);
    if (why == MESHCORE_ADMIN_FAIL_REFUSED || (login && why == MESHCORE_ADMIN_FAIL_NO_ANSWER))
        set_logged(c, c->req.key, false);
    if (login)
        meshcore_model_admin_login_result(c->model, why);
    else if (why != MESHCORE_ADMIN_FAIL_NONE)
        meshcore_model_admin_failed(c->model, why);
}

static meshcore_admin_failure_t admin_why(meshcore_status_failure_t why)
{
    switch (why) {
    case MESHCORE_STATUS_FAIL_NONE: return MESHCORE_ADMIN_FAIL_NONE;
    case MESHCORE_STATUS_FAIL_LOGIN_REFUSED: return MESHCORE_ADMIN_FAIL_REFUSED;
    case MESHCORE_STATUS_FAIL_NOT_CONTACT: return MESHCORE_ADMIN_FAIL_NOT_CONTACT;
    case MESHCORE_STATUS_FAIL_NO_RADIO: return MESHCORE_ADMIN_FAIL_NO_RADIO;
    default: return MESHCORE_ADMIN_FAIL_NO_ANSWER;
    }
}

static void req_end(meshcore_companion_t *c, const meshcore_node_status_t *st, meshcore_status_failure_t why)
{
    if (c->req.admin) {
        admin_end(c, admin_why(why));
        return;
    }
    bool room = c->req.room;
    c->req.stage = REQ_NONE;
    logf_(c, "MeshCore: %s %02X%02X%02X: %s", room ? "room login" : "request to", c->req.key[0], c->req.key[1],
          c->req.key[2], room && why == MESHCORE_STATUS_FAIL_NONE ? "accepted" : why_text[why]);
    if (why == MESHCORE_STATUS_FAIL_NO_ANSWER || why == MESHCORE_STATUS_FAIL_LOGIN_REFUSED)
        set_logged(c, c->req.key, false); /* the session may be gone: log in again next time */
    if (room) {
        meshcore_model_login_result(c->model, why == MESHCORE_STATUS_FAIL_NONE);
        return;
    }
    if (st != NULL)
        meshcore_model_status_result(c->model, st, c->now_ms);
    else
        meshcore_model_status_failed(c->model, why);
}

static bool send_login(meshcore_companion_t *c, const char *password)
{
    uint8_t f[1U + PUB_KEY + MESHCORE_MODEL_PASSWORD_SIZE];
    size_t length = strnlen(password, MESHCORE_MODEL_PASSWORD_SIZE - 1U);
    f[0] = CMD_SEND_LOGIN;
    memcpy(f + 1, c->req.key, PUB_KEY);
    memcpy(f + 1 + PUB_KEY, password, length);
    bool ok = send(c, f, 1U + PUB_KEY + length, KIND_LOGIN);
    meshcore_keys_wipe(f, sizeof(f));
    if (ok)
        c->req.stage = REQ_LOGIN_SENT;
    return ok;
}

/* 1.2.0: a console line, as the MeshCore apps send it (CMD_SEND_TXT_MSG,
 * type CLI, first attempt, the radio's time, the node's key prefix). */
static bool send_admin(meshcore_companion_t *c, const char *command)
{
    size_t len = strnlen(command, MESHCORE_MODEL_ADMIN_COMMAND_SIZE - 1U);
    uint8_t f[13U + MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
    if (len == 0 || 13U + len > MESHCORE_COMPANION_FRAME_MAX)
        return false;
    f[0] = CMD_SEND_TXT_MSG;
    f[1] = TXT_TYPE_CLI_DATA;
    f[2] = 0;
    put32(f + 3, epoch_now(c));
    memcpy(f + 7, c->req.key, MESHCORE_MODEL_KEY_PREFIX);
    memcpy(f + 13, command, len);
    if (!send(c, f, 13U + len, KIND_ADMIN))
        return false;
    c->req.stage = REQ_ADMIN_SENT;
    return true;
}

static bool send_request(meshcore_companion_t *c)
{
    uint8_t f[4U + PUB_KEY];
    size_t n;
    if (c->req.type == MESHCORE_NODE_SENSOR) {
        f[0] = CMD_SEND_TELEMETRY_REQ;
        f[1] = f[2] = f[3] = 0; /* reserved */
        memcpy(f + 4, c->req.key, PUB_KEY);
        n = 4U + PUB_KEY;
    } else {
        f[0] = CMD_SEND_STATUS_REQ;
        memcpy(f + 1, c->req.key, PUB_KEY);
        n = 1U + PUB_KEY;
    }
    if (!send(c, f, n, KIND_REQUEST))
        return false;
    c->req.stage = REQ_STATUS_SENT;
    return true;
}


/* ---- 0.9.49: inquiry after DISCOVER ----------------------------------------
 * Each node found (whole key in its reply) is asked all it gives, one step
 * at a time, each step only once the link is free and spaced on air:
 *   READ       the radio's record: name, advertised position, route
 *   PATH       the radio's advert cache: when its last advert came, how far
 *   OWNER      anonymous, zero hop: its name and its owner's text
 *   CLOCK      anonymous: its clock, bridge, forwarding off
 *   LOGIN      guest login (empty password), needed for the rest
 *   STATUS     battery, noise floor, packets, airtime, uptime... (repeaters)
 *   INFO       firmware version
 *   NEIGHBOURS the nodes it hears best, with their SNR (repeaters)
 * An anonymous request to a node the radio does not keep makes it a
 * contact there until the radio restarts (not saved): its next advert then
 * gives its position here too. Nothing is ever changed on the node. */
static const char *const inq_step_text[] = {"", "record", "advert path", "owner", "clock", "guest login",
                                            "status", "firmware", "neighbours", ""};

static meshcore_node_details_t *inq_details(meshcore_companion_t *c)
{
    meshcore_node_details_t *e = meshcore_model_details_edit(c->model, c->inq.key, true);
    if (e != NULL) {
        memcpy(e->full_key, c->inq.key, PUB_KEY);
        e->has_full_key = true;
        const meshcore_node_t *n = meshcore_model_find_node(c->model, c->inq.key);
        if (n != NULL && n->type != MESHCORE_NODE_UNKNOWN)
            e->type = n->type;
        uint32_t now = meshcore_model_wall_epoch(c->model, c->now_ms);
        if (now != 0)
            e->learned_epoch = now;
    }
    return e;
}

static void inq_learned(meshcore_companion_t *c)
{
    c->inq.any = true;
    meshcore_model_details_changed(c->model, c->inq.key);
}

static bool inq_recent(const meshcore_companion_t *c, const uint8_t *key)
{
    for (size_t i = 0; i < MESHCORE_COMPANION_MAX_INQUIRIES; ++i)
        if (c->inq.recent[i].at_ms != 0 && memcmp(c->inq.recent[i].prefix, key, MESHCORE_MODEL_KEY_PREFIX) == 0 &&
            !due(c->now_ms, c->inq.recent[i].at_ms + MESHCORE_COMPANION_INQUIRY_AGAIN_MS))
            return true;
    return false;
}

/* The discovery is over: every node found with its whole key, in order. */
static void inq_queue_discovered(meshcore_companion_t *c)
{
    for (size_t i = 0; i < meshcore_model_discovered_count(c->model); ++i) {
        const meshcore_discovered_t *d = meshcore_model_discovered(c->model, i);
        const uint8_t *key = d != NULL ? full_key(c, d->key) : NULL;
        if (key == NULL || inq_recent(c, key) || c->inq.count >= MESHCORE_COMPANION_MAX_INQUIRIES)
            continue;
        bool queued = memcmp(c->inq.key, key, PUB_KEY) == 0 && c->inq.step != INQ_NONE;
        for (size_t k = 0; k < c->inq.count && !queued; ++k)
            queued = memcmp(c->inq.queue[k], key, PUB_KEY) == 0;
        if (queued)
            continue;
        memcpy(c->inq.queue[c->inq.count++], key, PUB_KEY);
        ++c->inq.total;
    }
    if (c->inq.total != 0) {
        logf_(c, "MeshCore: inquiry: %u node(s) found to ask", (unsigned)c->inq.total);
        meshcore_model_set_inquiry(c->model, c->inq.done, c->inq.total);
    }
}

static void inq_reset(meshcore_companion_t *c)
{
    c->inq.count = c->inq.total = c->inq.done = 0;
    c->inq.step = INQ_NONE;
    c->inq.phase = PH_DUE;
    meshcore_model_set_inquiry(c->model, 0, 0);
}

static bool inq_logged(const meshcore_companion_t *c) { return is_logged(c, c->inq.key); }

static bool inq_repeater(const meshcore_companion_t *c)
{
    const meshcore_node_t *n = meshcore_model_find_node(c->model, c->inq.key);
    return n == NULL || n->type == MESHCORE_NODE_REPEATER || n->type == MESHCORE_NODE_UNKNOWN;
}

/* To the next step that applies; after the last, the next node. */
static void inq_advance(meshcore_companion_t *c, uint8_t to, bool on_air)
{
    c->inq.step = to;
    c->inq.phase = PH_DUE;
    if (on_air)
        c->inq.next_ms = c->now_ms + MESHCORE_COMPANION_INQUIRY_GAP_MS;
    if (c->inq.step == INQ_LOGIN && inq_logged(c)) {
        c->inq.step = INQ_STATUS; /* a session already open (Tab5, 18/12: "guest not tried" though it was in) */
        meshcore_node_details_t *e = inq_details(c);
        if (e != NULL && e->guest != MESHCORE_GUEST_ACCEPTED) {
            e->guest = MESHCORE_GUEST_ACCEPTED;
            inq_learned(c);
        }
    }
    if (c->inq.step == INQ_STATUS && !inq_repeater(c))
        c->inq.step = INQ_INFO;
    if (c->inq.step == INQ_NEIGHBOURS && !inq_repeater(c))
        c->inq.step = INQ_END;
    if (c->inq.step < INQ_END)
        return;
    const meshcore_node_details_t *e = meshcore_model_details(c->model, c->inq.key);
    logf_(c, "MeshCore: inquiry %02X%02X%02X done (%u/%u): %s%s, guest %s, %u neighbour(s) listed", c->inq.key[0],
          c->inq.key[1], c->inq.key[2], (unsigned)(c->inq.done + 1U), (unsigned)c->inq.total,
          c->inq.kept ? "in the radio's contacts" : "not in the radio's contacts",
          e != NULL && e->has_location ? ", position known" : ", no position advertised yet",
          e == NULL || e->guest == MESHCORE_GUEST_UNTRIED ? "not tried"
          : e->guest == MESHCORE_GUEST_ACCEPTED         ? "accepted"
                                                        : "refused",
          e != NULL ? (unsigned)e->neighbour_count : 0U);
    meshcore_node_details_t *w = meshcore_model_details_edit(c->model, c->inq.key, false);
    if (w != NULL) {
        uint32_t now = meshcore_model_wall_epoch(c->model, c->now_ms);
        w->inquired_epoch = now != 0 ? now : 1U;
        w->kept = c->inq.kept;
    }
    memcpy(c->inq.recent[c->inq.recent_next].prefix, c->inq.key, MESHCORE_MODEL_KEY_PREFIX);
    c->inq.recent[c->inq.recent_next].at_ms = c->now_ms != 0 ? c->now_ms : 1U;
    c->inq.recent_next = (c->inq.recent_next + 1U) % MESHCORE_COMPANION_MAX_INQUIRIES;
    ++c->inq.done;
    c->inq.step = INQ_NONE;
    meshcore_model_details_changed(c->model, c->inq.key);
    if (c->inq.count == 0) {
        logf_(c, "MeshCore: inquiry over: %u node(s) asked", (unsigned)c->inq.total);
        c->inq.total = c->inq.done = 0;
        meshcore_model_set_inquiry(c->model, 0, 0);
    } else {
        meshcore_model_set_inquiry(c->model, c->inq.done, c->inq.total);
    }
}

/* take_action: the next step of the inquiry, when it may go. */
static bool inq_take(meshcore_companion_t *c)
{
    if (c->req.stage != REQ_NONE || c->trace_waiting || c->discovery_running)
        return false;
    if (c->inq.step == INQ_NONE) {
        if (c->inq.count == 0)
            return false;
        memcpy(c->inq.key, c->inq.queue[0], PUB_KEY);
        memmove(c->inq.queue[0], c->inq.queue[1], (c->inq.count - 1U) * PUB_KEY);
        --c->inq.count;
        c->inq.kept = c->inq.any = false;
        c->inq.step = INQ_READ;
        c->inq.phase = PH_DUE;
        (void)inq_details(c); /* its whole key kept from now on */
    }
    if (c->inq.phase != PH_DUE || !due(c->now_ms, c->inq.next_ms))
        return false;
    uint8_t f[1U + PUB_KEY + 12U];
    size_t n = 1U + PUB_KEY;
    memcpy(f + 1, c->inq.key, PUB_KEY);
    switch (c->inq.step) {
    case INQ_READ: f[0] = CMD_GET_CONTACT_BY_KEY; break;
    case INQ_PATH:
        f[0] = CMD_GET_ADVERT_PATH;
        f[1] = 0; /* reserved */
        memcpy(f + 2, c->inq.key, PUB_KEY);
        n = 2U + PUB_KEY;
        break;
    case INQ_OWNER:
    case INQ_CLOCK:
        f[0] = CMD_SEND_ANON_REQ;
        f[n++] = c->inq.step == INQ_OWNER ? ANON_REQ_TYPE_OWNER : ANON_REQ_TYPE_BASIC;
        f[n++] = 0; /* reply path: none, zero hop */
        break;
    case INQ_LOGIN: f[0] = CMD_SEND_LOGIN; break; /* empty password: guest */
    case INQ_STATUS: f[0] = CMD_SEND_STATUS_REQ; break;
    case INQ_INFO:
        f[0] = CMD_SEND_BINARY_REQ;
        f[n++] = REQ_TYPE_GET_OWNER_INFO;
        break;
    default: /* INQ_NEIGHBOURS: version 0, as many as fit, from 0, strongest first, 6-byte prefixes */
        f[0] = CMD_SEND_BINARY_REQ;
        f[n++] = REQ_TYPE_GET_NEIGHBOURS;
        f[n++] = 0;
        f[n++] = (uint8_t)MESHCORE_MODEL_MAX_NEIGHBOURS;
        f[n++] = 0;
        f[n++] = 0;
        f[n++] = 2;
        f[n++] = (uint8_t)MESHCORE_MODEL_KEY_PREFIX;
        put32(f + n, random32(c));
        n += 4;
        break;
    }
    if (!send(c, f, n, KIND_INQUIRY)) {
        inq_advance(c, INQ_END, false);
        return true;
    }
    c->inq.phase = PH_SENT;
    return true;
}

/* The radio's reply to a step (its record, its cache, or RESP_SENT). */
static void inq_reply(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    uint8_t code = f[0], step = c->inq.step;
    if (step == INQ_READ) {
        c->inq.kept = code == RESP_CONTACT && n >= CONTACT_FRAME;
        if (c->inq.kept) {
            record_read(c, f);
            inq_learned(c);
        }
        inq_advance(c, INQ_PATH, false);
        return;
    }
    if (step == INQ_PATH) {
        if (code == RESP_ADVERT_PATH && n >= 6) {
            meshcore_node_details_t *e = inq_details(c);
            if (e != NULL) {
                e->has_advert_path = true;
                e->advert_epoch = le32(f + 1);
                e->advert_path_len = f[5];
                inq_learned(c);
            }
        }
        inq_advance(c, INQ_OWNER, false);
        return;
    }
    if (code != RESP_SENT || n < 10) { /* refused by the radio: this step is skipped */
        logf_(c, "MeshCore: inquiry %02X%02X%02X: %s refused by the radio (code %u)", c->inq.key[0], c->inq.key[1],
              c->inq.key[2], inq_step_text[step], (unsigned)code);
        inq_advance(c, step == INQ_LOGIN ? INQ_END : (uint8_t)(step + 1U), false);
        return;
    }
    uint32_t wait = le32(f + 6);
    if (wait < MESHCORE_COMPANION_REQ_MIN_MS)
        wait = MESHCORE_COMPANION_REQ_MIN_MS;
    if (wait > MESHCORE_COMPANION_REQ_MAX_MS)
        wait = MESHCORE_COMPANION_REQ_MAX_MS;
    c->inq.tag = le32(f + 2);
    c->inq.deadline_ms = c->now_ms + wait + MESHCORE_COMPANION_ACK_MARGIN_MS;
    c->inq.phase = PH_WAIT;
}

/* Line `line` (from 0) of a node's text answer ("a\nb\nc"), cleaned; with
 * all, that line and every one after it, joined by " / ". */
static void answer_line(const uint8_t *d, size_t len, unsigned int line, bool all, char *out, size_t size)
{
    size_t i = 0, o = 0;
    for (unsigned int k = 0; k < line && i < len; ++i)
        if (d[i] == '\n')
            ++k;
    out[0] = '\0';
    while (i < len && d[i] != 0) {
        size_t end = i;
        while (end < len && d[end] != '\n' && d[end] != 0)
            ++end;
        char part[MESHCORE_COMPANION_FRAME_MAX + 1];
        meshcore_companion_clean_text(d + i, end - i, part, sizeof(part) - 1U);
        size_t p = strlen(part);
        if (p != 0) {
            if (o != 0 && o + 3U < size) {
                memcpy(out + o, " / ", 3);
                o += 3;
            }
            if (o + p >= size)
                p = size - 1U - o; /* cut: whole characters are not guaranteed past here, the end is dropped */
            while (p > 0 && ((unsigned char)part[p] & 0xC0U) == 0x80U)
                --p; /* never in the middle of a character */
            memcpy(out + o, part, p);
            o += p;
            out[o] = '\0';
        }
        if (!all || end >= len || d[end] == 0)
            break;
        i = end + 1U;
    }
}

/* Pushes of the node asked; false: not for the inquiry. */
static bool inq_push(meshcore_companion_t *c, uint8_t code, const uint8_t *f, size_t n)
{
    if (c->inq.step == INQ_NONE || c->inq.phase != PH_WAIT)
        return false;
    uint8_t step = c->inq.step;
    if (code == PUSH_BINARY_RESPONSE) {
        if (n < 6 || le32(f + 2) != c->inq.tag ||
            (step != INQ_OWNER && step != INQ_CLOCK && step != INQ_INFO && step != INQ_NEIGHBOURS))
            return false;
        const uint8_t *d = f + 6;
        size_t len = n - 6;
        meshcore_node_details_t *e = inq_details(c);
        char text[MESHCORE_MODEL_NAME_SIZE];
        if (e != NULL && (step == INQ_OWNER || step == INQ_CLOCK) && len >= 4) {
            uint32_t now = epoch_now(c), clock = le32(d);
            if (now != 0 && clock > 1600000000U) {
                e->has_clock = true;
                e->clock_offset_s = (int32_t)(clock - now);
            }
            if (step == INQ_CLOCK && len >= 5) {
                e->features = d[4];
                logf_(c, "MeshCore: inquiry %02X%02X%02X: clock %s%ld s from ours%s", c->inq.key[0], c->inq.key[1],
                      c->inq.key[2], e->clock_offset_s >= 0 ? "+" : "", (long)e->clock_offset_s,
                      (e->features & 0x80U) != 0 ? ", forwarding off" : "");
            }
            if (step == INQ_OWNER) { /* "name\nowner" (the owner's text may hold more lines) */
                answer_line(d + 4, len - 4, 0, false, text, sizeof(text));
                if (text[0] != '\0' && meshcore_model_name_valid(text))
                    memcpy(e->name, text, strlen(text) + 1U);
                answer_line(d + 4, len - 4, 1, true, e->owner, sizeof(e->owner));
                logf_(c, "MeshCore: inquiry %02X%02X%02X: owner answers \"%s\"%s%s", c->inq.key[0], c->inq.key[1],
                      c->inq.key[2], e->name, e->owner[0] != '\0' ? ", " : "", e->owner);
            }
        } else if (e != NULL && step == INQ_INFO) { /* "firmware\nname\nowner" */
            answer_line(d, len, 0, false, e->firmware, sizeof(e->firmware));
            if (e->owner[0] == '\0') /* an owner answer lost: its text again */
                answer_line(d, len, 2, true, e->owner, sizeof(e->owner));
            logf_(c, "MeshCore: inquiry %02X%02X%02X: firmware %s", c->inq.key[0], c->inq.key[1], c->inq.key[2],
                  e->firmware);
        } else if (e != NULL && step == INQ_NEIGHBOURS && len >= 4) {
            e->has_neighbours = true;
            e->neighbour_total = le16(d);
            size_t count = le16(d + 2), i = 4, k = 0;
            const size_t entry = MESHCORE_MODEL_KEY_PREFIX + 5U;
            for (; k < count && k < MESHCORE_MODEL_MAX_NEIGHBOURS && i + entry <= len; ++k, i += entry) {
                memcpy(e->neighbours[k].prefix, d + i, MESHCORE_MODEL_KEY_PREFIX);
                e->neighbours[k].heard_s_ago = le32(d + i + MESHCORE_MODEL_KEY_PREFIX);
                e->neighbours[k].snr_quarter_db = (int8_t)d[i + MESHCORE_MODEL_KEY_PREFIX + 4U];
            }
            e->neighbour_count = (uint8_t)k;
            logf_(c, "MeshCore: inquiry %02X%02X%02X: hears %u node(s), %u listed", c->inq.key[0], c->inq.key[1],
                  c->inq.key[2], (unsigned)e->neighbour_total, (unsigned)k);
        }
        if (e != NULL)
            inq_learned(c);
        inq_advance(c, (uint8_t)(step + 1U), true);
        return true;
    }
    if (n < 8 || memcmp(f + 2, c->inq.key, MESHCORE_MODEL_KEY_PREFIX) != 0)
        return false;
    if ((code == PUSH_LOGIN_SUCCESS || code == PUSH_LOGIN_FAIL) && step == INQ_LOGIN) {
        meshcore_node_details_t *e = inq_details(c);
        bool in = code == PUSH_LOGIN_SUCCESS;
        if (e != NULL) {
            e->guest = in ? MESHCORE_GUEST_ACCEPTED : MESHCORE_GUEST_REFUSED;
            inq_learned(c);
        }
        if (in)
            set_logged(c, c->inq.key, true);
        logf_(c, "MeshCore: inquiry %02X%02X%02X: guest login %s", c->inq.key[0], c->inq.key[1], c->inq.key[2],
              in ? "accepted" : "refused");
        inq_advance(c, in ? INQ_STATUS : INQ_END, true);
        return true;
    }
    if (code == PUSH_STATUS_RESPONSE && step == INQ_STATUS) {
        const uint8_t *d = f + 8;
        size_t len = n - 8;
        meshcore_node_details_t *e = inq_details(c);
        if (e != NULL && len >= 24) { /* RepeaterStats, packed, in its declaration order */
            meshcore_repeater_stats_t *s = &e->stats;
            memset(s, 0, sizeof(*s));
            s->battery_mv = le16(d);
            s->tx_queue = le16(d + 2);
            s->noise_floor_dbm = (int16_t)le16(d + 4);
            s->last_rssi_dbm = (int16_t)le16(d + 6);
            s->received = le32(d + 8);
            s->sent = le32(d + 12);
            s->airtime_s = le32(d + 16);
            s->uptime_s = le32(d + 20);
            if (len >= 56) {
                s->has_extended = true;
                s->sent_flood = le32(d + 24);
                s->sent_direct = le32(d + 28);
                s->received_flood = le32(d + 32);
                s->received_direct = le32(d + 36);
                s->errors = le16(d + 40);
                s->last_snr_quarter_db = (int16_t)le16(d + 42);
                s->direct_dups = le16(d + 44);
                s->flood_dups = le16(d + 46);
                s->rx_airtime_s = le32(d + 48);
                s->receive_errors = le32(d + 52);
            }
            e->has_stats = true;
            e->stats_epoch = meshcore_model_wall_epoch(c->model, c->now_ms);
            logf_(c, "MeshCore: inquiry %02X%02X%02X: status %u mV, up %u h, noise %d dBm", c->inq.key[0],
                  c->inq.key[1], c->inq.key[2], (unsigned)s->battery_mv, (unsigned)(s->uptime_s / 3600U),
                  (int)s->noise_floor_dbm);
            inq_learned(c);
        }
        inq_advance(c, INQ_INFO, true);
        return true;
    }
    return false;
}

/* tick: a node that does not answer a step in time. */
static void inq_tick(meshcore_companion_t *c)
{
    if (c->inq.step == INQ_NONE || c->inq.phase != PH_WAIT || !due(c->now_ms, c->inq.deadline_ms))
        return;
    uint8_t step = c->inq.step;
    logf_(c, "MeshCore: inquiry %02X%02X%02X: no answer to the %s", c->inq.key[0], c->inq.key[1], c->inq.key[2],
          inq_step_text[step]);
    if (step == INQ_LOGIN) /* no session: nothing more to ask */
        set_logged(c, c->inq.key, false);
    inq_advance(c, step == INQ_LOGIN ? INQ_END : (uint8_t)(step + 1U), true);
}

/* RESP_SENT of a login or a request: the node's answer comes later. */
static void req_sent(meshcore_companion_t *c, const uint8_t *f, size_t n, bool login)
{
    if (f[0] != RESP_SENT || n < 10) {
        bool unknown = f[0] == RESP_ERR && n >= 2 && f[1] == 2; /* ERR_CODE_NOT_FOUND */
        req_end(c, NULL, unknown ? MESHCORE_STATUS_FAIL_NOT_CONTACT : MESHCORE_STATUS_FAIL_NO_ANSWER);
        return;
    }
    uint32_t wait = le32(f + 6);
    if (wait < MESHCORE_COMPANION_REQ_MIN_MS)
        wait = MESHCORE_COMPANION_REQ_MIN_MS;
    if (wait > MESHCORE_COMPANION_REQ_MAX_MS)
        wait = MESHCORE_COMPANION_REQ_MAX_MS;
    c->req.deadline_ms = c->now_ms + wait + MESHCORE_COMPANION_ACK_MARGIN_MS;
    c->req.stage = login ? REQ_LOGIN_WAIT : c->req.admin ? REQ_ADMIN_WAIT : REQ_STATUS_WAIT;
    logf_(c, "MeshCore: %s %02X%02X%02X sent (%s), answer awaited within %u s",
          login ? (c->req.admin ? "admin login to" : c->req.room ? "room login to" : "guest login to")
                : c->req.admin ? "admin command to" : "request to",
          c->req.key[0], c->req.key[1],
          c->req.key[2], f[1] ? "flood" : "direct", (unsigned)((wait + MESHCORE_COMPANION_ACK_MARGIN_MS) / 1000U));
}

static bool req_from(const meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    return n >= 8 && memcmp(f + 2, c->req.key, MESHCORE_MODEL_KEY_PREFIX) == 0;
}

static void login_push(meshcore_companion_t *c, const uint8_t *f, size_t n, bool success)
{
    if ((c->req.stage != REQ_LOGIN_SENT && c->req.stage != REQ_LOGIN_WAIT) || !req_from(c, f, n))
        return;
    if (!success) {
        req_end(c, NULL, MESHCORE_STATUS_FAIL_LOGIN_REFUSED);
        return;
    }
    set_logged(c, c->req.key, true);
    if (c->req.admin) { /* byte 1: the rights are an admin's (MyMesh: is_admin) */
        admin_end(c, n >= 2 && f[1] != 0 ? MESHCORE_ADMIN_FAIL_NONE : MESHCORE_ADMIN_FAIL_NOT_ADMIN);
        return;
    }
    if (c->req.room)
        req_end(c, NULL, MESHCORE_STATUS_FAIL_NONE);
    else
        c->req.stage = REQ_STATUS_DUE; /* sent by take_action once the link is free */
}

/* Cayenne LPP (big-endian): the values CORE5 shows; stops at an unknown type. */
static void lpp_decode(const uint8_t *d, size_t n, meshcore_node_status_t *st)
{
    size_t i = 0;
    while (i + 2U <= n) {
        uint8_t type = d[i + 1];
        const uint8_t *v = d + i + 2;
        size_t size;
        switch (type) {
        case 0: case 1: case 102: case 104: case 120: case 142: size = 1; break;
        case 2: case 3: case 101: case 103: case 115: case 116: case 117: case 121: case 125: case 128: case 132:
            size = 2;
            break;
        case 135: size = 3; break;
        case 100: case 118: case 130: case 131: case 133: size = 4; break;
        case 113: case 134: size = 6; break;
        case 136: size = 9; break;
        default: return;
        }
        if (i + 2U + size > n)
            return;
        uint16_t u = size >= 2 ? (uint16_t)((uint16_t)v[0] << 8 | v[1]) : v[0];
        if (type == 103 && !st->has_temperature) {
            st->has_temperature = true;
            st->temperature_tenth_c = (int16_t)u;
        } else if (type == 104 && !st->has_humidity) {
            st->has_humidity = true;
            st->humidity_tenth_percent = (uint16_t)(v[0] * 5U); /* 0.5 % steps */
        } else if (type == 115 && !st->has_pressure) {
            st->has_pressure = true;
            st->pressure_tenth_hpa = u;
        } else if (type == 116 && !st->has_voltage) {
            st->has_voltage = true;
            st->voltage_mv = (uint16_t)(u * 10U); /* 0.01 V steps */
        }
        i += 2U + size;
    }
}

/* PUSH_CODE_STATUS_RESPONSE / TELEMETRY_RESPONSE: [code, 0, key prefix (6), data]. */
static void answer_push(meshcore_companion_t *c, const uint8_t *f, size_t n, bool telemetry)
{
    if ((c->req.stage != REQ_STATUS_SENT && c->req.stage != REQ_STATUS_WAIT) || !req_from(c, f, n))
        return;
    meshcore_node_status_t st;
    memset(&st, 0, sizeof(st));
    const uint8_t *d = f + 8;
    size_t len = n - 8;
    if (telemetry) {
        st.type = MESHCORE_NODE_SENSOR;
        lpp_decode(d, len, &st);
    } else {
        if (len < 24) { /* RepeaterStats: at least up to total_up_time_secs */
            req_end(c, NULL, MESHCORE_STATUS_FAIL_NO_ANSWER);
            return;
        }
        st.type = MESHCORE_NODE_REPEATER;
        st.battery_mv = le16(d);
        st.noise_floor_dbm = (int16_t)le16(d + 4);
        st.packets_received = le32(d + 8);
        st.packets_sent = le32(d + 12);
        st.airtime_s = le32(d + 16);
        st.uptime_s = le32(d + 20);
    }
    req_end(c, &st, MESHCORE_STATUS_FAIL_NONE);
}

static void action_reply(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    uint8_t code = f[0];
    bool ok = code == RESP_OK;
    meshcore_model_t *m = c->model;
    unsigned int kind = c->pending_kind;
    c->pending = 0;
    switch (kind) {
    case KIND_BATTERY:
        if (code == RESP_BATT_AND_STORAGE && n >= 3) {
            uint16_t mv = (uint16_t)le16(f + 1);
            if (mv == 0 && !c->battery_none_told) /* 0.9.41: said once, not each minute */
                logf_(c, "MeshCore: the radio reports no battery (0 mV)");
            else if (mv != 0 && (!c->info.has_battery || mv / 50U != c->info.battery_mv / 50U))
                logf_(c, "MeshCore: radio battery %u mV", (unsigned)mv); /* again only when it moves 50 mV */
            c->battery_none_told = mv == 0;
            c->info.battery_mv = mv;
            c->info.has_battery = mv > 0;
            c->keepalive_ms = c->now_ms + MESHCORE_COMPANION_KEEPALIVE_MS; /* it answered */
        } else {
            c->battery_ms = c->now_ms + 3600000U; /* an old firmware: asked again in an hour */
        }
        break;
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
        logf_(c, "MeshCore: \"%s\" %s", m->contact_name,
              ok ? "added to the radio's contacts" : "not added: the radio refused (contact list full?)");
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
    case KIND_PATH_HASH:
        if (!ok)
            logf_(c, "MeshCore: path identifier size refused by the radio (firmware before 1.14?)");
        meshcore_model_path_hash_result(m, ok);
        break;
    case KIND_LATLON:
        if (ok) { /* then the policy: the position goes in adverts, or not */
            c->advert_loc_policy = c->location_request.share ? 1U : 0U;
            uint8_t p[5] = {CMD_SET_OTHER_PARAMS, c->manual_add, c->telemetry_modes, c->advert_loc_policy,
                            c->multi_acks};
            if (send(c, p, sizeof(p), KIND_LOC_POLICY))
                return;
        }
        logf_(c, "MeshCore: advert position refused by the radio");
        meshcore_model_advert_location_result(m, false);
        break;
    case KIND_LOC_POLICY:
        meshcore_model_advert_location_result(m, ok);
        break;
    case KIND_FAV_READ:
        /* RESP_CONTACT and CMD_ADD_UPDATE_CONTACT share the record layout:
         * written back as read (path, position, last advert, lastmod), only
         * the favourite bit changed. */
        if (code == RESP_CONTACT && n >= CONTACT_FRAME) {
            uint8_t w[CONTACT_FRAME];
            memcpy(w, f, CONTACT_FRAME);
            w[0] = CMD_ADD_UPDATE_CONTACT;
            if (c->favourite_on)
                w[1 + PUB_KEY + 1] |= 0x01U;
            else
                w[1 + PUB_KEY + 1] &= (uint8_t)~0x01U;
            if (send(c, w, sizeof(w), KIND_FAV_WRITE))
                return;
        }
        meshcore_model_favourite_result(m, false);
        break;
    case KIND_FAV_WRITE:
        meshcore_model_favourite_result(m, ok);
        break;
    case KIND_RESET_PATH: /* the route forgotten or not: the message goes now */
        if (!send_message(c, c->message_id))
            meshcore_model_message_result(m, c->message_id, MESHCORE_MESSAGE_FAILED, c->now_ms);
        break;
    case KIND_NAME_READ:
        if (code == RESP_CONTACT && n >= CONTACT_FRAME)
            record_read(c, f);
        break; /* not kept by the radio: the next advert asks again */
    case KIND_INQUIRY:
        inq_reply(c, f, n);
        break;
    case KIND_TRACE_READ:
        if (code == RESP_CONTACT && n >= CONTACT_FRAME) { /* the fresh route into the model */
            meshcore_node_t route;
            memset(&route, 0, sizeof(route));
            memcpy(route.key, f + 1, MESHCORE_MODEL_KEY_PREFIX);
            contact_route(f, &route);
            meshcore_model_set_node_route(m, &route);
        }
        send_trace(c, m->trace_key);
        break;
    case KIND_TRACE:
        if (code == RESP_SENT && n >= 10) {
            uint32_t timeout = le32(f + 6);
            if (timeout > 60000U)
                timeout = 60000U;
            c->trace_waiting = true;
            c->trace_deadline_ms = c->now_ms + timeout + MESHCORE_COMPANION_ACK_MARGIN_MS;
        } else {
            logf_(c, "MeshCore: trace-route refused by the radio (code %u)", (unsigned)code);
            meshcore_model_trace_result(m, NULL, MESHCORE_TRACE_FAIL_NO_ANSWER, c->now_ms);
        }
        break;
    case KIND_STATS:
        if (code == RESP_STATS && n >= 14 && f[1] == STATS_TYPE_RADIO) {
            meshcore_radio_stats_t st = {
                .noise_floor_dbm = (int16_t)((uint16_t)f[2] | ((uint16_t)f[3] << 8)),
                .last_rssi_dbm = (int8_t)f[4],
                .last_snr_quarter_db = (int8_t)f[5],
                .tx_air_s = le32(f + 6),
                .rx_air_s = le32(f + 10),
                .time_ms = c->now_ms,
            };
            meshcore_model_radio_stats_result(m, &st);
        } else {
            meshcore_model_radio_stats_result(m, NULL);
        }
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
    case KIND_LOGIN:
    case KIND_REQUEST:
    case KIND_ADMIN:
        req_sent(c, f, n, kind == KIND_LOGIN);
        break;
    case KIND_PURGE:
        c->purge_failed = c->purge_failed || !ok;
        if (ok)
            forget_key(c, c->purge_keys[c->purge_next]);
        ++c->purge_next;
        if (purge_send_next(c))
            return;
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
    case PUSH_TRACE_DATA:
        trace_frame(c, f, n);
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
    case PUSH_LOGIN_SUCCESS:
    case PUSH_LOGIN_FAIL:
        if (!inq_push(c, code, f, n)) /* 0.9.49 */
            login_push(c, f, n, code == PUSH_LOGIN_SUCCESS);
        return;
    case PUSH_STATUS_RESPONSE:
    case PUSH_TELEMETRY_RESPONSE:
        if (!inq_push(c, code, f, n))
            answer_push(c, f, n, code == PUSH_TELEMETRY_RESPONSE);
        return;
    case PUSH_BINARY_RESPONSE:
        (void)inq_push(c, code, f, n);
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

/* 0.9.44: FNV-1a of a packet's payload (never 0): its copies share it. */
static uint32_t payload_hash(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261U;
    for (size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 16777619U;
    return h != 0 ? h : 1U;
}

/* A copy of a received message's packet: counted on the message. */
static void copy_heard(meshcore_companion_t *c, uint32_t id, uint32_t hash, const uint8_t *path, uint8_t hash_size,
                       uint8_t hash_count, int8_t snr, int8_t rssi)
{
    (void)meshcore_model_message_copy(c->model, id, hash, path, hash_size, hash_count, snr, rssi);
}

/* A text packet (channel or direct) of the receive log: a later copy of a
 * message already received, or kept for the message about to come. */
static void text_packet_heard(meshcore_companion_t *c, const meshcore_packet_t *p, int8_t snr, int8_t rssi)
{
    if (p->type == MESHCORE_PACKET_TYPE_TXT_MSG && p->payload_size < 4U)
        return; /* destination, source, MAC: then the text */
    uint32_t hash = payload_hash(p->payload, p->payload_size);
    uint8_t kept = (uint8_t)(p->hash_count * p->hash_size <= MESHCORE_MODEL_RELAY_PATH_BYTES
                                 ? p->hash_count
                                 : MESHCORE_MODEL_RELAY_PATH_BYTES / p->hash_size);
    for (size_t k = 0; k < MESHCORE_COMPANION_RECEIVED; ++k)
        if (c->received[k].used && c->now_ms - c->received[k].at_ms <= MESHCORE_COMPANION_COPIES_MS &&
            c->received[k].hash == hash) {
            copy_heard(c, c->received[k].message_id, hash, p->path, p->hash_size, kept, snr, rssi);
            return;
        }
    size_t at = c->heard_next;
    c->heard_next = (c->heard_next + 1U) % MESHCORE_COMPANION_HEARD;
    c->heard[at].used = true;
    c->heard[at].hash = hash;
    c->heard[at].at_ms = c->now_ms;
    c->heard[at].type = p->type;
    c->heard[at].dst = p->type == MESHCORE_PACKET_TYPE_TXT_MSG ? p->payload[0] : 0U;
    c->heard[at].src = p->type == MESHCORE_PACKET_TYPE_TXT_MSG ? p->payload[1] : 0U;
    c->heard[at].hash_size = p->hash_size;
    c->heard[at].hash_count = kept;
    memcpy(c->heard[at].path, p->path, (size_t)kept * p->hash_size);
    c->heard[at].snr = snr;
    c->heard[at].rssi = rssi;
}

/* A message just received: its packet among those heard (hash, or for a
 * direct one 0 and its sender's first key byte), every copy counted; then
 * kept so that the copies still to come are counted too. */
static void message_packet(meshcore_companion_t *c, uint32_t id, uint32_t hash, const uint8_t *sender_key)
{
    const uint8_t *self = meshcore_model_self_key(c->model);
    if (hash == 0) { /* direct: the latest packet from that sender to this radio */
        uint32_t best_age = UINT32_MAX;
        for (size_t k = 0; k < MESHCORE_COMPANION_HEARD; ++k) {
            uint32_t age = c->now_ms - c->heard[k].at_ms;
            if (c->heard[k].used && c->heard[k].type == MESHCORE_PACKET_TYPE_TXT_MSG && sender_key != NULL &&
                c->heard[k].src == sender_key[0] && (self == NULL || c->heard[k].dst == self[0]) &&
                age <= MESHCORE_COMPANION_HEARD_MS && age < best_age) {
                best_age = age;
                hash = c->heard[k].hash;
            }
        }
        if (hash == 0)
            return;
    }
    bool found = false;
    for (size_t k = 0; k < MESHCORE_COMPANION_HEARD; ++k)
        if (c->heard[k].used && c->heard[k].hash == hash &&
            c->now_ms - c->heard[k].at_ms <= MESHCORE_COMPANION_HEARD_MS) {
            copy_heard(c, id, hash, c->heard[k].path, c->heard[k].hash_size, c->heard[k].hash_count,
                       c->heard[k].snr, c->heard[k].rssi);
            c->heard[k].used = false;
            found = true;
        }
    if (found)
        ++c->paths_found;
    size_t at = c->received_next;
    c->received_next = (c->received_next + 1U) % MESHCORE_COMPANION_RECEIVED;
    c->received[at].used = true;
    c->received[at].hash = hash;
    c->received[at].message_id = id;
    c->received[at].at_ms = c->now_ms;
}

/* PUSH_CODE_LOG_RX_DATA: SNR x 4, RSSI, the raw packet. A relay of a
 * channel message sent here has exactly its payload. */
static void rx_log_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    ++c->rx_log_frames;
    meshcore_packet_t p;
    if (n < 4 || !meshcore_packet_parse(f + 3, n - 3, &p))
        return;
    if (p.type == MESHCORE_PACKET_TYPE_TXT_MSG) {
        text_packet_heard(c, &p, (int8_t)f[1], (int8_t)f[2]);
        return;
    }
    if (p.type != MESHCORE_PACKET_TYPE_GRP_TXT)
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
    text_packet_heard(c, &p, (int8_t)f[1], (int8_t)f[2]); /* 0.9.44: someone else's */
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

/* ---- Trace-route (0.9.14) ------------------------------------------------------------------ */

/* CMD_SEND_TRACE_PATH along meshcore_model_trace_plan(). */
static void send_trace(meshcore_companion_t *c, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    meshcore_model_t *m = c->model;
    uint8_t hashes[MESHCORE_MODEL_TRACE_HOPS][2], size = 1;
    meshcore_trace_failure_t why = MESHCORE_TRACE_FAIL_NO_ROUTE;
    size_t hops = meshcore_model_trace_plan(meshcore_model_find_node(m, key), hashes, &size, &why);
    if (hops == 0) {
        logf_(c, "MeshCore: trace-route to %02X%02X%02X not sent: %s", key[0], key[1], key[2],
              why == MESHCORE_TRACE_FAIL_DIRECT ? "in direct range, no repeater" : "no route known yet");
        meshcore_model_trace_result(m, NULL, why, c->now_ms);
        return;
    }
    uint8_t f[10U + MESHCORE_MODEL_TRACE_HOPS * 2U];
    size_t len = 10;
    f[0] = CMD_SEND_TRACE_PATH;
    c->trace_tag = random32(c);
    put32(f + 1, c->trace_tag);
    put32(f + 5, 0); /* auth: none */
    f[9] = size == 2U ? 1U : 0U; /* bytes per hop: 1 << flags */
    for (size_t i = 0; i < hops; ++i, len += size)
        memcpy(f + len, hashes[i], size);
    logf_(c, "MeshCore: trace-route to %02X%02X%02X, %u hops", key[0], key[1], key[2], (unsigned)hops);
    if (!send(c, f, len, KIND_TRACE))
        meshcore_model_trace_result(m, NULL, MESHCORE_TRACE_FAIL_NO_RADIO, c->now_ms);
}

/* PUSH_CODE_TRACE_DATA: reserved, path_len, flags, tag, auth, the hops'
 * hashes, the SNR each hop heard (x4), then this radio's SNR (x4). */
static void trace_frame(meshcore_companion_t *c, const uint8_t *f, size_t n)
{
    if (!c->trace_waiting || n < 13)
        return;
    uint8_t path_len = f[2], shift = f[3] & 0x03U;
    if (le32(f + 4) != c->trace_tag || shift > 2U)
        return; /* someone else's trace */
    size_t hops = (size_t)path_len >> shift;
    if (n < 12U + path_len + hops + 1U || hops > MESHCORE_MODEL_TRACE_HOPS || (path_len & ((1U << shift) - 1U)) != 0)
        return;
    meshcore_trace_t t;
    memset(&t, 0, sizeof(t));
    t.hash_size = (uint8_t)(1U << shift);
    t.hops = (uint8_t)hops;
    for (size_t i = 0; i < hops; ++i) {
        memcpy(t.hashes[i], f + 12 + i * t.hash_size, t.hash_size);
        t.snr_quarter_db[i] = (int8_t)f[12 + path_len + i];
    }
    t.snr_quarter_db[hops] = (int8_t)f[12 + path_len + hops];
    c->trace_waiting = false;
    int back = t.snr_quarter_db[hops] * 25; /* hundredths of dB */
    logf_(c, "MeshCore: trace-route back, %u hops, SNR back here %s%d.%02d dB", (unsigned)hops, back < 0 ? "-" : "",
          (back < 0 ? -back : back) / 100, (back < 0 ? -back : back) % 100);
    meshcore_model_trace_result(c->model, &t, MESHCORE_TRACE_FAIL_NONE, c->now_ms);
}

/* At most one command per call, only when none is in flight. */
static void take_action(meshcore_companion_t *c)
{
    meshcore_model_t *m = c->model;
    uint32_t id;
    if (meshcore_model_take_outgoing(m, &id)) {
        /* 0.9.14: the last try of a DM goes without the stored route (it may
         * be stale): the radio forgets it and floods, as the MeshCore app. */
        size_t conv = 0;
        const meshcore_message_t *msg = meshcore_model_find_message(m, id, &conv);
        const meshcore_conversation_t *cv = meshcore_model_conversation(m, conv);
        const uint8_t *key = cv != NULL && cv->type == MESHCORE_CONVERSATION_DIRECT ? full_key(c, cv->key) : NULL;
        if (msg != NULL && key != NULL && msg->attempts == MESHCORE_MODEL_DM_ATTEMPTS) {
            uint8_t f[1U + PUB_KEY];
            f[0] = CMD_RESET_PATH;
            memcpy(f + 1, key, PUB_KEY);
            c->message_id = id;
            if (send(c, f, sizeof(f), KIND_RESET_PATH))
                return;
        }
        if (!send_message(c, id))
            meshcore_model_message_result(m, id, MESHCORE_MESSAGE_FAILED, c->now_ms);
        return;
    }
    uint8_t trace_key[MESHCORE_MODEL_KEY_PREFIX];
    if (!c->trace_waiting && meshcore_model_take_trace(m, trace_key)) {
        /* The route as the radio has it now (it changes as messages come
         * and go); without the full key, the one read at start. */
        const uint8_t *key = full_key(c, trace_key);
        if (key != NULL) {
            uint8_t f[1U + PUB_KEY];
            f[0] = CMD_GET_CONTACT_BY_KEY;
            memcpy(f + 1, key, PUB_KEY);
            if (send(c, f, sizeof(f), KIND_TRACE_READ))
                return;
        }
        send_trace(c, trace_key);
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
        /* Zero-hop control request, repeaters and sensors (the only
         * firmwares that answer); 0.9.49: whole keys in the replies (the
         * low bit asked for 8-byte prefixes). */
        uint8_t f[7];
        f[0] = CMD_SEND_CONTROL_DATA;
        f[1] = DISCOVER_REQ;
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
        if (meshcore_model_contact_adopting(m)) { /* a pending node: its full key from its advert */
            const uint8_t *full = full_key(c, key);
            if (full == NULL) {
                logf_(c, "MeshCore: %02X%02X%02X not added: its key is no longer known, wait for its next advert",
                      key[0], key[1], key[2]);
                meshcore_model_contact_result(m, false, c->now_ms);
                return;
            }
            memcpy(key, full, PUB_KEY);
        }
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
    uint8_t mode;
    if (meshcore_model_take_path_hash_mode(m, &mode)) {
        uint8_t f[3] = {CMD_SET_PATH_HASH_MODE, 0, mode};
        if (!send(c, f, sizeof(f), KIND_PATH_HASH))
            meshcore_model_path_hash_result(m, false);
        return;
    }
    if (meshcore_model_take_advert_location(m, &c->location_request)) {
        uint8_t f[9];
        f[0] = CMD_SET_ADVERT_LATLON;
        put32(f + 1, (uint32_t)c->location_request.latitude_e6);
        put32(f + 5, (uint32_t)c->location_request.longitude_e6);
        if (!send(c, f, sizeof(f), KIND_LATLON))
            meshcore_model_advert_location_result(m, false);
        return;
    }
    uint8_t fav_key[MESHCORE_MODEL_KEY_PREFIX];
    if (meshcore_model_take_favourite(m, fav_key, &c->favourite_on)) {
        const uint8_t *full = full_key(c, fav_key);
        uint8_t f[1 + PUB_KEY];
        f[0] = CMD_GET_CONTACT_BY_KEY;
        bool sent = false;
        if (full != NULL) { /* the record as the radio has it, first */
            memcpy(f + 1, full, PUB_KEY);
            sent = send(c, f, sizeof(f), KIND_FAV_READ);
        }
        if (!sent)
            meshcore_model_favourite_result(m, false);
        return;
    }
    if (meshcore_model_take_radio_stats(m)) {
        uint8_t f[2] = {CMD_GET_STATS, STATS_TYPE_RADIO};
        if (!send(c, f, sizeof(f), KIND_STATS))
            meshcore_model_radio_stats_result(m, NULL);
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
        if (!purge_send_next(c)) /* none of them on the radio: nothing to remove there */
            meshcore_model_purge_result(m, !c->purge_failed);
        return;
    }
    if (c->req.stage == REQ_STATUS_DUE) { /* logged in: the request itself */
        if (!send_request(c))
            req_end(c, NULL, MESHCORE_STATUS_FAIL_NO_ANSWER);
        return;
    }
    if (c->req.stage == REQ_NONE && c->inq.phase != PH_WAIT) { /* one request to a node at a time */
        uint8_t prefix[MESHCORE_MODEL_KEY_PREFIX];
        meshcore_node_type_t type = MESHCORE_NODE_UNKNOWN;
        if (meshcore_model_take_status(m, prefix, &type)) {
            const uint8_t *full = full_key(c, prefix);
            c->req.room = false;
            c->req.type = type;
            if (full == NULL) { /* heard, but not one of the radio's contacts */
                memcpy(c->req.key, prefix, MESHCORE_MODEL_KEY_PREFIX);
                req_end(c, NULL, MESHCORE_STATUS_FAIL_NOT_CONTACT);
                return;
            }
            memcpy(c->req.key, full, PUB_KEY);
            if (!(is_logged(c, prefix) ? send_request(c) : send_login(c, "")))
                req_end(c, NULL, MESHCORE_STATUS_FAIL_NO_ANSWER);
            return;
        }
        char password[MESHCORE_MODEL_PASSWORD_SIZE];
        if (meshcore_model_take_login(m, prefix, password)) {
            const uint8_t *full = full_key(c, prefix);
            c->req.room = true;
            c->req.type = MESHCORE_NODE_ROOM;
            memcpy(c->req.key, full != NULL ? full : prefix, full != NULL ? PUB_KEY : MESHCORE_MODEL_KEY_PREFIX);
            if (full == NULL)
                req_end(c, NULL, MESHCORE_STATUS_FAIL_NOT_CONTACT);
            else if (!send_login(c, password))
                req_end(c, NULL, MESHCORE_STATUS_FAIL_NO_ANSWER);
            meshcore_keys_wipe(password, sizeof(password));
            return;
        }
        char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
        bool login = false;
        if (meshcore_model_take_admin(m, prefix, &login, password, command)) { /* 1.2.0 */
            const uint8_t *full = full_key(c, prefix);
            c->req.room = false;
            c->req.admin = true;
            c->req.type = MESHCORE_NODE_REPEATER;
            memcpy(c->req.key, full != NULL ? full : prefix, full != NULL ? PUB_KEY : MESHCORE_MODEL_KEY_PREFIX);
            c->req.stage = login ? REQ_LOGIN_SENT : REQ_ADMIN_SENT;
            if (full == NULL)
                admin_end(c, MESHCORE_ADMIN_FAIL_NOT_CONTACT);
            else if (login ? !send_login(c, password) : !send_admin(c, command))
                admin_end(c, MESHCORE_ADMIN_FAIL_NO_ANSWER);
            meshcore_keys_wipe(password, sizeof(password));
            return;
        }
    }
    while (c->name_read_count > 0) { /* 0.9.44: after the user's actions */
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
        memcpy(key, c->name_reads[0], sizeof(key));
        memmove(c->name_reads[0], c->name_reads[1], (c->name_read_count - 1U) * MESHCORE_MODEL_KEY_PREFIX);
        --c->name_read_count;
        const meshcore_node_t *node = meshcore_model_find_node(m, key);
        const uint8_t *full = full_key(c, key);
        if (node == NULL || full == NULL)
            continue; /* gone meanwhile */
        uint8_t f[1U + PUB_KEY];
        f[0] = CMD_GET_CONTACT_BY_KEY;
        memcpy(f + 1, full, PUB_KEY);
        if (send(c, f, sizeof(f), KIND_NAME_READ))
            return;
        break;
    }
    if (inq_take(c)) /* 0.9.49: after the user's actions */
        return;
    if (due(c->now_ms, c->battery_ms)) { /* 0.9.40: the companion's battery */
        c->battery_ms = c->now_ms + MESHCORE_COMPANION_BATTERY_MS;
        if (send_simple(c, CMD_GET_BATT_AND_STORAGE, KIND_BATTERY))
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
        meshcore_model_status_failed(m, MESHCORE_STATUS_FAIL_NO_RADIO);
    if (meshcore_model_take_login(m, NULL, NULL))
        meshcore_model_login_result(m, false);
    bool admin_login = false;
    if (meshcore_model_take_admin(m, NULL, &admin_login, NULL, NULL)) { /* 1.2.0 */
        if (admin_login)
            meshcore_model_admin_login_result(m, MESHCORE_ADMIN_FAIL_NO_RADIO);
        else
            meshcore_model_admin_failed(m, MESHCORE_ADMIN_FAIL_NO_RADIO);
    }
    if (meshcore_model_take_trace(m, NULL))
        meshcore_model_trace_result(m, NULL, MESHCORE_TRACE_FAIL_NO_RADIO, c->now_ms);
    /* The auto-add setting stays queued: it is sent once the radio is back. */
}

void meshcore_companion_tick(meshcore_companion_t *c, uint32_t now_ms)
{
    if (c == NULL)
        return;
    c->now_ms = now_ms;
    meshcore_model_set_time(c->model, now_ms);
    uint32_t wall = epoch_now(c);
    if (wall != 0) /* 0.9.49: the dates of what is learned of the nodes */
        meshcore_model_set_wall_clock(c->model, wall, now_ms);
    if (c->state == MESHCORE_COMPANION_IDLE)
        return;
    if (c->state == MESHCORE_COMPANION_WAITING) {
        refuse_actions(c);
        if (due(now_ms, c->retry_ms))
            meshcore_companion_start(c, now_ms);
        return;
    }
    if (c->state == MESHCORE_COMPANION_READY &&
        (c->req.stage == REQ_LOGIN_WAIT || c->req.stage == REQ_STATUS_WAIT || c->req.stage == REQ_ADMIN_WAIT) &&
        due(now_ms, c->req.deadline_ms))
        req_end(c, NULL, MESHCORE_STATUS_FAIL_NO_ANSWER); /* the node never answered */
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
        inq_queue_discovered(c); /* 0.9.49: then each node found is asked all it gives */
    }
    inq_tick(c);
    if (c->trace_waiting && due(now_ms, c->trace_deadline_ms)) { /* not back in time */
        c->trace_waiting = false;
        logf_(c, "MeshCore: trace-route not back in time");
        meshcore_model_trace_result(c->model, NULL, MESHCORE_TRACE_FAIL_NO_ANSWER, now_ms);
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

unsigned int meshcore_companion_answered(const meshcore_companion_t *c)
{
    return c != NULL ? c->answered : 0;
}

unsigned int meshcore_companion_silent_starts(const meshcore_companion_t *c)
{
    return c != NULL ? c->silent_starts : 0;
}
