/* MeshCore companion protocol against a fake radio whose frames follow
 * examples/companion_radio/MyMesh.cpp byte for byte. */
#include "app/meshcore_companion.h"
#include "app/meshcore_model.h"
#include "app/meshcore_packet.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

/* ---- Fake radio ---------------------------------------------------------- */

typedef struct {
    uint8_t key[32];
    uint8_t type;
    const char *name;
    int32_t lat, lon;
    uint32_t lastmod;
    uint8_t flags; /* bit 0: favourite */
    bool path_set; /* route known (else out_path_len 0xFF) */
    uint8_t path_len, path[8];
} contact_t;

typedef struct {
    bool silent;            /* answers nothing */
    bool deaf_after_ready;  /* stops answering once synchronised */
    bool ready_seen;
    uint8_t in[512];        /* bytes written by the companion, not yet parsed */
    size_t in_len;
    uint8_t out[8192];      /* bytes the radio will send */
    size_t out_len;
    uint8_t last_cmd[200];  /* last command frame */
    size_t last_len;
    unsigned int commands[80]; /* count per command code */
    contact_t contacts[4];
    size_t contact_count;
    const char *channels[8];
    uint8_t secrets[8][16];
    int offline;            /* waiting messages left */
    uint32_t time;
    uint32_t next_ack;
    bool time_set;
    bool node_silent;   /* requests to nodes go out, nothing comes back */
    bool login_refused; /* nodes refuse the login */
    uint8_t path_hash_mode;     /* CMD_SET_PATH_HASH_MODE */
    int32_t advert_lat, advert_lon; /* CMD_SET_ADVERT_LATLON */
    uint8_t loc_policy;         /* byte 3 of CMD_SET_OTHER_PARAMS */
    bool old_firmware;          /* refuses the protocol 8+ commands */
    int8_t trace_snr;           /* SNR x4 each hop of a trace reports */
    uint8_t written[148];       /* last ADD_UPDATE_CONTACT record */
    /* 0.9.49: an anonymous request to a node it does not keep makes it a
     * contact until the radio restarts (MyMesh: addContact, not saved). */
    uint8_t transient[4][32];
    size_t transient_count;
    uint32_t next_tag;
    bool anon_silent;           /* nodes do not answer anonymous requests */
    /* 1.2.0: a repeater's console. */
    const char *admin_password; /* this password gives admin rights */
    bool cli_silent;            /* console commands get no answer */
    bool cli_waiting;           /* an answer waits for SYNC_NEXT_MESSAGE */
    uint8_t cli_key[6];
    char cli_answer[160];
    char cli_last[130];         /* last console command received */
} radio_t;

static radio_t radio;
static meshcore_model_t model;
static meshcore_companion_t comp;
static uint32_t clock_ms;
static char logs[64][160];
static size_t log_count;

static void logger(const char *line, void *user)
{
    (void)user;
    if (log_count < 64)
        snprintf(logs[log_count++], sizeof(logs[0]), "%s", line);
}

static bool logged(const char *part)
{
    for (size_t i = 0; i < log_count; ++i)
        if (strstr(logs[i], part) != NULL)
            return true;
    return false;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void reply(const uint8_t *f, size_t n)
{
    CHECK(radio.out_len + n + 3 <= sizeof(radio.out));
    radio.out[radio.out_len++] = '>';
    radio.out[radio.out_len++] = (uint8_t)n;
    radio.out[radio.out_len++] = (uint8_t)(n >> 8);
    memcpy(radio.out + radio.out_len, f, n);
    radio.out_len += n;
}

static void ok(void)
{
    uint8_t f = 0;
    reply(&f, 1);
}

static void err(uint8_t code)
{
    uint8_t f[2] = {1, code};
    reply(f, 2);
}

static size_t contact_bytes(uint8_t code, const contact_t *c, uint8_t *f)
{
    size_t i = 0;
    memset(f, 0, 148);
    f[i++] = code;
    memcpy(f + i, c->key, 32);
    i += 32;
    f[i++] = c->type;
    f[i++] = c->flags;
    f[i++] = c->path_set ? c->path_len : 0xFF; /* out path length */
    if (c->path_set)
        memcpy(f + i, c->path, sizeof(c->path));
    i += 64;
    memcpy(f + i, c->name, strlen(c->name));
    i += 32;
    put32(f + i, c->lastmod - 5); /* last advert, sender clock */
    i += 4;
    put32(f + i, (uint32_t)c->lat);
    i += 4;
    put32(f + i, (uint32_t)c->lon);
    i += 4;
    put32(f + i, c->lastmod);
    i += 4;
    return i;
}

static void channel_message(uint8_t slot, const char *text)
{
    uint8_t f[200];
    size_t i = 0;
    f[i++] = 17; /* CHANNEL_MSG_RECV_V3 */
    f[i++] = (uint8_t)(int8_t)(6 * 4);
    f[i++] = 0;
    f[i++] = 0;
    f[i++] = slot;
    f[i++] = 2; /* path length: 2 hops */
    f[i++] = 0; /* plain */
    put32(f + i, radio.time);
    i += 4;
    memcpy(f + i, text, strlen(text));
    i += strlen(text);
    reply(f, i);
}

static void direct_message(const uint8_t *key, const char *text)
{
    uint8_t f[200];
    size_t i = 0;
    f[i++] = 16; /* CONTACT_MSG_RECV_V3 */
    f[i++] = 20;
    f[i++] = 0;
    f[i++] = 0;
    memcpy(f + i, key, 6);
    i += 6;
    f[i++] = 0xFF; /* direct route */
    f[i++] = 0;
    put32(f + i, radio.time);
    i += 4;
    memcpy(f + i, text, strlen(text));
    i += strlen(text);
    reply(f, i);
}

/* 1.2.0: a console answer, a V3 DM of type CLI (1). */
static void cli_message(const uint8_t *key, const char *text)
{
    uint8_t f[200];
    size_t i = 0;
    f[i++] = 16;
    f[i++] = 20;
    f[i++] = 0;
    f[i++] = 0;
    memcpy(f + i, key, 6);
    i += 6;
    f[i++] = 0xFF;
    f[i++] = 1; /* TXT_TYPE_CLI_DATA */
    put32(f + i, radio.time);
    i += 4;
    memcpy(f + i, text, strlen(text));
    i += strlen(text);
    reply(f, i);
}

static bool known_key(const uint8_t *key)
{
    for (size_t k = 0; k < radio.contact_count; ++k)
        if (memcmp(radio.contacts[k].key, key, 32) == 0)
            return true;
    for (size_t k = 0; k < radio.transient_count; ++k)
        if (memcmp(radio.transient[k], key, 32) == 0)
            return true;
    return false;
}

/* RESP_SENT for a request, then the node's answer as PUSH_CODE_BINARY_RESPONSE. */
static void binary_answer(const uint8_t *data, size_t len)
{
    uint8_t o[10] = {6, 0};
    uint32_t tag = ++radio.next_tag;
    put32(o + 2, tag);
    put32(o + 6, 2500);
    reply(o, 10);
    uint8_t push[200] = {0x8C, 0};
    put32(push + 2, tag);
    memcpy(push + 6, data, len);
    reply(push, 6 + len);
}

static void handle(const uint8_t *f, size_t n)
{
    if (f[0] != 20 && f[0] != 5) { /* 0.9.40: the battery question and the keepalive are no "last command" */
        memcpy(radio.last_cmd, f, n);
        radio.last_len = n;
    }
    if (f[0] < 80)
        ++radio.commands[f[0]];
    if (radio.silent || (radio.deaf_after_ready && radio.ready_seen))
        return;
    uint8_t o[200];
    size_t i = 0;
    switch (f[0]) {
    case 22: /* DEVICE_QUERY */
        CHECK(n >= 2 && f[1] == 3);
        memset(o, 0, sizeof(o));
        o[i++] = 13;
        o[i++] = 9;       /* firmware code */
        o[i++] = 350 / 2; /* max contacts / 2 */
        o[i++] = 8;       /* max channels */
        put32(o + i, 123456);
        i += 4;
        memcpy(o + i, "10-Dec-2026", 11);
        i += 12;
        memcpy(o + i, "M5Stack Unit C6L", 16);
        i += 40;
        memcpy(o + i, "v1.11.0-grove", 13);
        i += 20;
        o[i++] = 0;
        o[i++] = 0;
        reply(o, i);
        return;
    case 1: { /* APP_START */
        CHECK(n >= 8 && memcmp(f + 8, "CORE5", 5) == 0);
        o[i++] = 5;
        o[i++] = 1;  /* chat */
        o[i++] = 22; /* tx power */
        o[i++] = 22; /* max */
        for (int k = 0; k < 32; ++k)
            o[i++] = (uint8_t)(0xA0 + k);
        put32(o + i, 44500000);
        i += 4;
        put32(o + i, 166000);
        i += 4;
        o[i++] = 0; /* multi acks */
        o[i++] = 1; /* loc policy */
        o[i++] = 0; /* telemetry */
        o[i++] = 1; /* manual add */
        /* freq, bw as the firmware computes them from floats */
        float freq = 869618.0f / 1000.0f, bw = 62.5f;
        volatile float pf = freq * 1000, pb = bw * 1000;
        put32(o + i, (uint32_t)pf);
        i += 4;
        put32(o + i, (uint32_t)pb);
        i += 4;
        o[i++] = 8;
        o[i++] = 8;
        memcpy(o + i, "Pierre C6L", 10);
        i += 10;
        reply(o, i);
        return;
    }
    case 6: /* SET_DEVICE_TIME */
        if (get32(f + 1) >= radio.time) {
            radio.time = get32(f + 1);
            radio.time_set = true;
            ok();
        } else {
            err(6);
        }
        return;
    case 5: /* GET_DEVICE_TIME */
        o[0] = 9;
        put32(o + 1, radio.time);
        reply(o, 5);
        return;
    case 59: /* GET_AUTOADD_CONFIG */
        o[0] = 25;
        o[1] = 0x04 | 0x10; /* repeaters and sensors */
        o[2] = 3;
        reply(o, 3);
        return;
    case 4: { /* GET_CONTACTS */
        o[0] = 2;
        put32(o + 1, (uint32_t)radio.contact_count);
        reply(o, 5);
        uint32_t most = 0;
        for (size_t k = 0; k < radio.contact_count; ++k) {
            uint8_t c[148];
            reply(c, contact_bytes(3, &radio.contacts[k], c));
            if (radio.contacts[k].lastmod > most)
                most = radio.contacts[k].lastmod;
        }
        o[0] = 4;
        put32(o + 1, most);
        reply(o, 5);
        return;
    }
    case 31: /* GET_CHANNEL */
        if (f[1] >= 8) {
            err(2);
            return;
        }
        memset(o, 0, sizeof(o));
        o[0] = 18;
        o[1] = f[1];
        if (radio.channels[f[1]] != NULL) {
            memcpy(o + 2, radio.channels[f[1]], strlen(radio.channels[f[1]]));
            memcpy(o + 34, radio.secrets[f[1]], 16);
        }
        reply(o, 50);
        return;
    case 10: /* SYNC_NEXT_MESSAGE */
        if (radio.cli_waiting) {
            radio.cli_waiting = false;
            cli_message(radio.cli_key, radio.cli_answer);
            return;
        }
        if (radio.offline == 3) {
            channel_message(7, "X: nobody listens");
        } else if (radio.offline == 2) {
            channel_message(1, "Bob: salut la compagnie");
        } else if (radio.offline == 1) {
            direct_message(radio.contacts[1].key, "Tu es là ?");
        } else {
            o[0] = 10;
            reply(o, 1);
            radio.ready_seen = true;
        }
        if (radio.offline > 0)
            --radio.offline;
        return;
    case 61: /* SET_PATH_HASH_MODE */
        if (radio.old_firmware || n < 3 || f[1] != 0 || f[2] >= 3) {
            err(radio.old_firmware ? 1 : 6);
            return;
        }
        radio.path_hash_mode = f[2];
        ok();
        return;
    case 14: /* SET_ADVERT_LATLON */
        CHECK(n >= 9);
        radio.advert_lat = (int32_t)get32(f + 1);
        radio.advert_lon = (int32_t)get32(f + 5);
        ok();
        return;
    case 30: { /* GET_CONTACT_BY_KEY */
        for (size_t k = 0; n >= 33 && k < radio.contact_count; ++k)
            if (memcmp(radio.contacts[k].key, f + 1, 32) == 0) {
                uint8_t c[148];
                reply(c, contact_bytes(3, &radio.contacts[k], c));
                return;
            }
        err(2);
        return;
    }
    case 20: /* GET_BATT_AND_STORAGE (0.9.40) */
        if (radio.old_firmware) {
            err(1);
            return;
        }
        o[i++] = 12;
        o[i++] = 3920 & 0xFF, o[i++] = 3920 >> 8; /* 3.92 V */
        put32(o + i, 120);
        i += 4;
        put32(o + i, 1024);
        i += 4;
        reply(o, i);
        return;
    case 56: /* GET_STATS */
        if (radio.old_firmware || n < 2 || f[1] != 1) {
            err(1);
            return;
        }
        o[i++] = 24;
        o[i++] = 1;
        o[i++] = (uint8_t)(-118 & 0xFF), o[i++] = 0xFF; /* noise floor -118 dBm */
        o[i++] = (uint8_t)(int8_t)-97;                 /* last RSSI */
        o[i++] = (uint8_t)(int8_t)(-5 * 4 + 2);        /* last SNR -4.5 dB */
        put32(o + i, 42);
        i += 4;
        put32(o + i, 610);
        i += 4;
        reply(o, i);
        return;
    case 9: /* ADD_UPDATE_CONTACT */
        CHECK(n >= 1 + 32 + 3 + 64 + 32 + 4);
        memcpy(radio.written, f, n < 148 ? n : 148);
        for (size_t k = 0; k < radio.contact_count; ++k)
            if (memcmp(radio.contacts[k].key, f + 1, 32) == 0)
                radio.contacts[k].flags = f[34];
        ok();
        return;
    case 38: /* SET_OTHER_PARAMS */
        if (n >= 4)
            radio.loc_policy = f[3];
        ok();
        return;
    case 7: /* SEND_SELF_ADVERT */
    case 8: /* SET_ADVERT_NAME */
    case 11: /* SET_RADIO_PARAMS */
    case 12: /* SET_RADIO_TX_POWER */
    case 15: /* REMOVE_CONTACT */
    case 32: /* SET_CHANNEL */
    case 55: /* SEND_CONTROL_DATA */
    case 58: /* SET_AUTOADD_CONFIG */
    case 3:  /* SEND_CHANNEL_TXT_MSG */
        ok();
        return;
    case 42: { /* GET_ADVERT_PATH (0.9.49): its advert cache */
        CHECK(n >= 34 && f[1] == 0);
        if (!known_key(f + 2)) {
            err(2);
            return;
        }
        o[i++] = 22;
        put32(o + i, radio.time - 90);
        i += 4;
        o[i++] = 1;
        o[i++] = 0x86;
        reply(o, i);
        return;
    }
    case 57: { /* SEND_ANON_REQ (0.9.49): [key][type][reply path length] */
        CHECK(n == 35 && f[34] == 0);
        if (!known_key(f + 1) && radio.transient_count < 4)
            memcpy(radio.transient[radio.transient_count++], f + 1, 32);
        if (radio.anon_silent) {
            o[0] = 6, o[1] = 0;
            put32(o + 2, ++radio.next_tag);
            put32(o + 6, 2500);
            reply(o, 10);
            return;
        }
        uint8_t d[80];
        size_t m = 0;
        put32(d, radio.time + 7); /* its clock, 7 s ahead */
        m += 4;
        if (f[33] == 2) {
            static const char text[] = "Relais Gaujac\nPierre F4XYZ\nMarmande";
            memcpy(d + m, text, sizeof(text) - 1);
            m += sizeof(text) - 1;
        } else {
            d[m++] = 0x80; /* forwarding off */
        }
        binary_answer(d, m);
        return;
    }
    case 50: { /* SEND_BINARY_REQ (0.9.49) */
        CHECK(n >= 34);
        if (!known_key(f + 1)) {
            err(2);
            return;
        }
        uint8_t d[80];
        size_t m = 0;
        if (f[33] == 7) {
            static const char text[] = "v1.11.0-6d32193\nRelais Gaujac\nPierre F4XYZ";
            memcpy(d, text, sizeof(text) - 1);
            m = sizeof(text) - 1;
        } else {
            CHECK(f[33] == 6 && n == 44 && f[34] == 0 && f[35] == 11 && f[38] == 2 && f[39] == 6);
            d[m++] = 3, d[m++] = 0; /* hears 3 */
            d[m++] = 2, d[m++] = 0; /* 2 listed */
            for (int e = 0; e < 2; ++e) {
                for (int b = 0; b < 6; ++b)
                    d[m++] = (uint8_t)(0xA0 + 0x10 * e + b);
                put32(d + m, 60U * (unsigned)(e + 1));
                m += 4;
                d[m++] = (uint8_t)(int8_t)(e == 0 ? 40 : -12);
            }
        }
        binary_answer(d, m);
        return;
    }
    case 26: /* SEND_LOGIN */
    case 27: /* SEND_STATUS_REQ */
    case 39: { /* SEND_TELEMETRY_REQ */
        const uint8_t *key = f + (f[0] == 39 ? 4 : 1);
        if (n < (f[0] == 39 ? 36U : 33U) || !known_key(key)) {
            err(2); /* ERR_CODE_NOT_FOUND */
            return;
        }
        o[0] = 6;
        o[1] = 0;
        memcpy(o + 2, key, 4);
        put32(o + 6, 2000);
        reply(o, 10);
        if (radio.node_silent)
            return;
        uint8_t push[80];
        size_t m = 0;
        if (f[0] == 26) {
            push[m++] = radio.login_refused ? 0x86 : 0x85;
            push[m++] = radio.admin_password != NULL && n == 33U + strlen(radio.admin_password) &&
                        memcmp(f + 33, radio.admin_password, n - 33U) == 0; /* is_admin */
            memcpy(push + m, key, 6);
            m += 6;
            if (!radio.login_refused) {
                memset(push + m, 0, 6);
                m += 6;
            }
        } else if (f[0] == 27) {
            push[m++] = 0x87;
            push[m++] = 0;
            memcpy(push + m, key, 6);
            m += 6;
            uint8_t st[56] = {0};
            st[0] = 4120 & 0xFF, st[1] = 4120 >> 8;                 /* battery mV */
            st[4] = (uint8_t)(-112 & 0xFF), st[5] = 0xFF;          /* noise floor -112 */
            put32(st + 8, 1234), put32(st + 12, 567), put32(st + 16, 3600), put32(st + 20, 3 * 86400);
            memcpy(push + m, st, sizeof(st));
            m += sizeof(st);
        } else {
            static const uint8_t lpp[] = {1, 116, 0x01, 0x9A, 2, 103, 0x00, 0xE6, 3, 104, 97, 4, 115, 0x27, 0x9C};
            push[m++] = 0x8B;
            push[m++] = 0;
            memcpy(push + m, key, 6);
            m += 6;
            memcpy(push + m, lpp, sizeof(lpp));
            m += sizeof(lpp);
        }
        reply(push, m);
        return;
    }
    case 13: /* RESET_PATH */
        CHECK(n == 33);
        ok();
        return;
    case 36: { /* SEND_TRACE_PATH */
        CHECK(n >= 11);
        uint8_t shift = f[9] & 3U;
        size_t len = n - 10, hops = len >> shift;
        o[0] = 6;
        o[1] = 0;
        memcpy(o + 2, f + 1, 4);
        put32(o + 6, 3000);
        reply(o, 10);
        if (radio.node_silent)
            return;
        uint8_t push[120];
        size_t m = 0;
        push[m++] = 0x89;
        push[m++] = 0;
        push[m++] = (uint8_t)len;
        push[m++] = f[9];
        memcpy(push + m, f + 1, 8); /* tag, auth */
        m += 8;
        memcpy(push + m, f + 10, len);
        m += len;
        for (size_t k = 0; k < hops; ++k)
            push[m++] = (uint8_t)(radio.trace_snr + (int8_t)k);
        push[m++] = (uint8_t)(int8_t)-10; /* -2.5 dB back here */
        reply(push, m);
        return;
    }
    case 2: /* SEND_TXT_MSG */
        o[0] = 6;
        o[1] = 0;
        put32(o + 2, radio.next_ack);
        put32(o + 6, 4000);
        reply(o, 10);
        if (n > 13 && f[1] == 1) { /* console command: its answer comes as a waiting message */
            size_t len = n - 13 < sizeof(radio.cli_last) - 1 ? n - 13 : sizeof(radio.cli_last) - 1;
            memcpy(radio.cli_last, f + 13, len);
            radio.cli_last[len] = '\0';
            if (radio.cli_silent)
                return;
            memcpy(radio.cli_key, f + 7, 6);
            snprintf(radio.cli_answer, sizeof(radio.cli_answer), "%s",
                     strcmp(radio.cli_last, "ver") == 0         ? "v1.11.0-test (Build: 1-Jan-2027)"
                     : strcmp(radio.cli_last, "neighbors") == 0 ? "A0A1A2A3:120:28\r\nB0B1B2B3:3600:-14"
                                                                : "OK");
            radio.cli_waiting = true;
            uint8_t w = 0x83; /* PUSH_MSG_WAITING */
            reply(&w, 1);
        }
        return;
    default:
        err(1);
        return;
    }
}

static size_t radio_write(const uint8_t *data, size_t length, void *user)
{
    (void)user;
    CHECK(radio.in_len + length <= sizeof(radio.in));
    memcpy(radio.in + radio.in_len, data, length);
    radio.in_len += length;
    /* Parse complete '<' frames. */
    for (;;) {
        if (radio.in_len < 3)
            break;
        CHECK(radio.in[0] == '<');
        size_t n = (size_t)radio.in[1] | ((size_t)radio.in[2] << 8);
        CHECK(n > 0 && n <= 176);
        if (radio.in_len < 3 + n)
            break;
        uint8_t f[200];
        memcpy(f, radio.in + 3, n);
        memmove(radio.in, radio.in + 3 + n, radio.in_len - 3 - n);
        radio.in_len -= 3 + n;
        handle(f, n);
    }
    return length;
}

/* Delivers what the radio sent, in pieces of chunk bytes (0: all at once). */
static void deliver(size_t chunk)
{
    while (radio.out_len > 0) {
        uint8_t buf[sizeof(radio.out)];
        size_t n = radio.out_len;
        memcpy(buf, radio.out, n);
        radio.out_len = 0;
        if (chunk == 0) {
            meshcore_companion_feed(&comp, buf, n, clock_ms);
        } else {
            for (size_t i = 0; i < n; i += chunk)
                meshcore_companion_feed(&comp, buf + i, i + chunk <= n ? chunk : n - i, clock_ms);
        }
    }
}

static void run(uint32_t ms, size_t chunk)
{
    for (uint32_t t = 0; t < ms; t += 10) {
        clock_ms += 10;
        meshcore_companion_tick(&comp, clock_ms);
        deliver(chunk);
    }
}

static void setup_radio(void)
{
    memset(&radio, 0, sizeof(radio));
    radio.time = 1797000000U;
    radio.next_ack = 0x11223344U;
    contact_t relay = {{0}, 2, "Relais Meilhan", 44510000, 160000, 1797000000U - 600};
    contact_t bob = {{0}, 1, "Bob", 0, 0, 1797000000U - 3 * 86400};
    contact_t room = {{0}, 3, "Salon \xC3\xA9t\xC3\xA9", 0, 0, 1797000000U - 7200};
    for (int k = 0; k < 32; ++k) {
        relay.key[k] = (uint8_t)(0x10 + k);
        bob.key[k] = (uint8_t)(0x40 + k);
        room.key[k] = (uint8_t)(0x70 + k);
    }
    radio.contacts[0] = relay;
    radio.contacts[1] = bob;
    radio.contacts[2] = room;
    radio.contact_count = 3;
    radio.channels[0] = "Public";
    radio.channels[1] = "#marmande";
    for (int k = 0; k < 16; ++k) {
        radio.secrets[0][k] = (uint8_t)(0x8b + k);
        radio.secrets[1][k] = (uint8_t)(0x21 * k + 1);
    }
    radio.offline = 2;
}

static void start(size_t chunk)
{
    meshcore_model_init(&model);
    CHECK(meshcore_companion_init(&comp, &model, radio_write, NULL));
    log_count = 0;
    meshcore_companion_set_log(&comp, logger, NULL);
    clock_ms = 100000;
    meshcore_companion_set_host_time(&comp, 1797000100U, clock_ms);
    meshcore_companion_start(&comp, clock_ms);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTING);
    deliver(chunk);
    run(500, chunk);
}

static size_t channel_conversation(uint8_t slot)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(&model, i);
        if (c->type == MESHCORE_CONVERSATION_CHANNEL && c->channel == slot)
            return i;
    }
    return (size_t)-1;
}

static size_t direct_conversation(const uint8_t *key)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(&model, i);
        if (c->type != MESHCORE_CONVERSATION_CHANNEL && memcmp(c->key, key, 6) == 0)
            return i;
    }
    return (size_t)-1;
}

/* ---- Tests --------------------------------------------------------------- */

static void test_startup(size_t chunk)
{
    setup_radio();
    start(chunk);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED);
    CHECK(strcmp(meshcore_model_self_name(&model), "Pierre C6L") == 0);
    const meshcore_radio_config_t *r = meshcore_model_radio(&model);
    CHECK(r != NULL);
    CHECK(r->frequency_hz == 869618000UL && r->bandwidth_hz == 62500UL);
    CHECK(r->spreading_factor == 8 && r->coding_rate == 8 && r->has_tx_power && r->tx_power_dbm == 22);
    CHECK(meshcore_model_self_key(&model) != NULL && meshcore_model_self_key(&model)[0] == 0xA0);
    /* Clock given to the radio (it was behind). */
    CHECK(radio.time_set && radio.time >= 1797000100U);
    /* Auto-add read from the radio, not overwritten by CORE5's default. */
    CHECK(radio.commands[58] == 0 && radio.commands[38] == 0);
    const meshcore_autoadd_t *a = meshcore_model_autoadd(&model);
    CHECK(a->manual && a->config == (0x04 | 0x10) && a->max_hops == 3);
    /* Contacts. */
    CHECK(meshcore_model_node_count(&model) == 3);
    const meshcore_node_t *relay = meshcore_model_find_node(&model, radio.contacts[0].key);
    CHECK(relay != NULL && strcmp(relay->name, "Relais Meilhan") == 0 && relay->type == MESHCORE_NODE_REPEATER);
    CHECK(relay->has_location && relay->latitude_e6 == 44510000 && relay->longitude_e6 == 160000);
    CHECK(meshcore_model_freshness(relay, clock_ms) == MESHCORE_FRESHNESS_RECENT);
    const meshcore_node_t *bob = meshcore_model_find_node(&model, radio.contacts[1].key);
    CHECK(bob != NULL && bob->type == MESHCORE_NODE_CHAT && !bob->has_location);
    CHECK(meshcore_model_freshness(bob, clock_ms) == MESHCORE_FRESHNESS_STALE);
    const meshcore_node_t *room = meshcore_model_find_node(&model, radio.contacts[2].key);
    CHECK(room != NULL && strcmp(room->name, "Salon \xC3\xA9t\xC3\xA9") == 0);
    CHECK(meshcore_model_freshness(room, clock_ms) == MESHCORE_FRESHNESS_IDLE);
    /* Channels with their keys; empty slots ignored. */
    unsigned int channels = 0;
    CHECK(meshcore_model_channel_count(&model, &channels) && channels == 2);
    size_t pub = channel_conversation(0), local = channel_conversation(1);
    CHECK(pub != (size_t)-1 && local != (size_t)-1);
    const meshcore_conversation_t *lc = meshcore_model_conversation(&model, local);
    CHECK(strcmp(lc->name, "#marmande") == 0 && lc->has_secret && memcmp(lc->secret, radio.secrets[1], 16) == 0);
    CHECK(radio.commands[31] == 8);
    /* Waiting messages. */
    CHECK(lc->count == 1);
    const meshcore_message_t *m = meshcore_model_message(&model, local, 0);
    CHECK(m != NULL && strcmp(m->sender, "Bob") == 0 && strcmp(m->text, "salut la compagnie") == 0);
    CHECK(m->has_hops && m->hops == 2);
    size_t dm = direct_conversation(radio.contacts[1].key);
    CHECK(dm != (size_t)-1);
    m = meshcore_model_message(&model, dm, 0);
    CHECK(m != NULL && strcmp(m->text, "Tu es là ?") == 0 && !m->has_hops);
    const meshcore_companion_info_t *info = meshcore_companion_info(&comp);
    CHECK(info->contacts == 3 && info->contacts_kept == 3 && info->channels == 2 && info->messages == 2);
    CHECK(info->max_channels == 8 && info->max_contacts == 350 && strcmp(info->firmware, "v1.11.0-grove") == 0);
    CHECK(strcmp(info->manufacturer, "M5Stack Unit C6L") == 0 && info->clock_set);
    CHECK(logged("radio found: M5Stack Unit C6L") && logged("869.618 MHz, BW 62.5 kHz, SF8, CR 4/8, 22 dBm"));
    CHECK(logged("ready, 3 contacts"));
}

static void test_actions(void)
{
    setup_radio();
    start(0);
    /* Advert, flood. */
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_FLOOD));
    run(50, 0);
    CHECK(radio.commands[7] == 1 && radio.last_cmd[1] == 1);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_IDLE);
    uint32_t when = 0;
    CHECK(meshcore_model_self_advert(&model, &when));

    /* Discovery: request, two replies (one with a stale tag), then the end. */
    CHECK(meshcore_model_request_discovery(&model));
    run(50, 0);
    CHECK(radio.commands[55] == 1 && radio.last_len == 7 && radio.last_cmd[1] == 0x80); /* 0.9.49: whole keys */
    CHECK(radio.last_cmd[2] == ((1 << 2) | (1 << 4)));
    uint32_t tag = get32(radio.last_cmd + 3);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_RUNNING);
    uint8_t push[4 + 6 + 8];
    push[0] = 0x8E;
    push[1] = (uint8_t)(int8_t)(-6 * 4); /* -6 dB */
    push[2] = (uint8_t)(int8_t)-110;
    push[3] = 0;
    push[4] = 0x90 | 2; /* repeater */
    push[5] = 20;
    put32(push + 6, tag);
    for (int k = 0; k < 8; ++k)
        push[10 + k] = (uint8_t)(0xC0 + k);
    reply(push, sizeof(push));
    put32(push + 6, tag ^ 1U); /* someone else's discovery */
    push[10] = 0xD0;
    reply(push, sizeof(push));
    run(100, 0);
    CHECK(meshcore_model_discovered_count(&model) == 1);
    const meshcore_discovered_t *d = meshcore_model_discovered(&model, 0);
    CHECK(d->key[0] == 0xC0 && d->type == MESHCORE_NODE_REPEATER && d->snr_tenth_db == -60);
    run(MESHCORE_COMPANION_DISCOVERY_MS, 0);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_discovery_done(&model, NULL));

    /* Direct message: sent, then acknowledged. */
    size_t dm = direct_conversation(radio.contacts[1].key);
    uint32_t id = 0;
    CHECK(meshcore_model_send_message(&model, dm, "Bonsoir", clock_ms, &id));
    run(50, 0);
    CHECK(radio.commands[2] == 1 && memcmp(radio.last_cmd + 7, radio.contacts[1].key, 6) == 0);
    CHECK(radio.last_len == 13 + 7 && memcmp(radio.last_cmd + 13, "Bonsoir", 7) == 0);
    CHECK(get32(radio.last_cmd + 3) >= 1797000100U); /* timestamp from the radio clock */
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_SENT);
    uint8_t conf[9] = {0x82};
    put32(conf + 1, 0x11223344U);
    put32(conf + 5, 900);
    reply(conf, sizeof(conf));
    run(20, 0);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_DELIVERED);
    /* Another one never acknowledged: failed after the radio's timeout. */
    radio.next_ack = 0x55667788U;
    CHECK(meshcore_model_send_message(&model, dm, "Allô", clock_ms, &id));
    run(50, 0);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_SENT);
    /* 0.9.14: sent again by itself; the last time after the radio forgot
     * the route (CMD_RESET_PATH: flood). */
    const meshcore_message_t *allo = meshcore_model_find_message(&model, id, NULL);
    unsigned int sends = radio.commands[2], resets = radio.commands[13];
    run(4000 + MESHCORE_COMPANION_ACK_MARGIN_MS + 100, 0);
    CHECK(allo->status == MESHCORE_MESSAGE_SENT && allo->attempts == 2 && radio.commands[2] == sends + 1);
    CHECK(radio.commands[13] == resets && radio.last_cmd[2] == 1);
    run(4000 + MESHCORE_COMPANION_ACK_MARGIN_MS + 100, 0);
    CHECK(allo->status == MESHCORE_MESSAGE_SENT && allo->attempts == 3 && radio.commands[2] == sends + 2);
    CHECK(radio.commands[13] == resets + 1 && radio.last_cmd[0] == 2 && radio.last_cmd[2] == 2);
    run(4000 + MESHCORE_COMPANION_ACK_MARGIN_MS + 100, 0);
    CHECK(allo->status == MESHCORE_MESSAGE_FAILED && allo->awaiting && radio.commands[2] == sends + 2);
    /* Bob's advert: the message goes again (a full set of tries). */
    uint8_t advert[1 + 32] = {0x80};
    memcpy(advert + 1, radio.contacts[1].key, 32);
    reply(advert, sizeof(advert));
    run(50, 0);
    CHECK(allo->status == MESHCORE_MESSAGE_SENT && allo->attempts == 1 && !allo->awaiting);
    put32(conf + 1, 0x55667788U);
    reply(conf, sizeof(conf));
    run(20, 0);
    CHECK(allo->status == MESHCORE_MESSAGE_DELIVERED);

    /* Channel message: one tick. */
    size_t local = channel_conversation(1);
    CHECK(meshcore_model_send_message(&model, local, "Salut Marmande", clock_ms, &id));
    run(50, 0);
    CHECK(radio.commands[3] == 1 && radio.last_cmd[2] == 1 && memcmp(radio.last_cmd + 7, "Salut Marmande", 14) == 0);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_SENT);

    /* A new node heard (push), then a message waiting (push -> sync). */
    contact_t eve = {{0}, 1, "Eve", 0, 0, radio.time};
    for (int k = 0; k < 32; ++k)
        eve.key[k] = (uint8_t)(0xE0 + k);
    uint8_t cf[148];
    reply(cf, contact_bytes(0x8A, &eve, cf));
    radio.offline = 1;
    uint8_t waiting = 0x83;
    reply(&waiting, 1);
    run(100, 0);
    CHECK(meshcore_model_find_node(&model, eve.key) != NULL);
    CHECK(meshcore_model_freshness(meshcore_model_find_node(&model, eve.key), clock_ms) == MESHCORE_FRESHNESS_RECENT);
    CHECK(meshcore_model_conversation(&model, dm)->count == 4); /* received, 2 sent, received */

    /* Radio settings: parameters then power. */
    meshcore_radio_config_t want = *meshcore_model_radio(&model);
    want.spreading_factor = 9;
    want.tx_power_dbm = 14;
    unsigned int before = radio.commands[12];
    CHECK(meshcore_model_request_radio(&model, &want));
    run(100, 0);
    CHECK(radio.commands[11] == 1 && radio.commands[12] == before + 1 && radio.last_cmd[1] == 14);
    CHECK(meshcore_model_radio_state(&model) == MESHCORE_ACTION_IDLE);

    /* Name. */
    CHECK(meshcore_model_request_name(&model, "Pierrot"));
    run(50, 0);
    CHECK(radio.commands[8] == 1 && radio.last_len == 8 && memcmp(radio.last_cmd + 1, "Pierrot", 7) == 0);
    CHECK(meshcore_model_name_state(&model) == MESHCORE_ACTION_IDLE);

    /* Network time (Wi-Fi): sent at once while ready; the radio refuses to
     * go back in time; nothing to send without a host time. */
    unsigned int clocks = radio.commands[6];
    uint32_t later = radio.time + 3600U;
    meshcore_companion_set_host_time(&comp, later, clock_ms);
    CHECK(meshcore_companion_request_clock(&comp));
    run(50, 0);
    CHECK(radio.commands[6] == clocks + 1 && radio.time >= later && meshcore_companion_info(&comp)->clock_set);
    CHECK(logged("radio clock set from the Tab5 (network time)"));
    meshcore_companion_set_host_time(&comp, later - 7200U, clock_ms);
    CHECK(meshcore_companion_request_clock(&comp));
    run(50, 0);
    CHECK(radio.commands[6] == clocks + 2 && radio.time >= later && !meshcore_companion_info(&comp)->clock_set);
    meshcore_companion_set_host_time(&comp, 0, clock_ms);
    CHECK(!meshcore_companion_request_clock(&comp));
    meshcore_companion_set_host_time(&comp, radio.time, clock_ms);

    /* Auto-add changed by the user: manual mode then types. */
    meshcore_autoadd_t aa = {.manual = false, .config = 0x1F, .max_hops = 0};
    CHECK(meshcore_model_set_autoadd(&model, &aa));
    run(100, 0);
    CHECK(radio.commands[38] == 1 && radio.commands[58] == 1);

    /* Removing the room's conversation removes the contact with its full key. */
    size_t room_conv = 0;
    const meshcore_node_t *room = meshcore_model_find_node(&model, radio.contacts[2].key);
    CHECK(meshcore_model_contact_conversation(&model, room, &room_conv));
    CHECK(meshcore_model_request_remove(&model, room_conv));
    run(50, 0);
    CHECK(radio.commands[15] == 1 && memcmp(radio.last_cmd + 1, radio.contacts[2].key, 32) == 0);
    CHECK(meshcore_model_remove_state(&model) == MESHCORE_ACTION_IDLE);

    /* Status of a repeater: answered since 0.6.12 (details in test_node_requests). */
    const meshcore_node_t *relay = meshcore_model_find_node(&model, radio.contacts[0].key);
    CHECK(meshcore_model_request_status(&model, relay->key));
    run(200, 0);
    CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_IDLE);
}

static void test_no_radio(void)
{
    setup_radio();
    radio.silent = true;
    start(0);
    run(MESHCORE_COMPANION_REPLY_MS, 0);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_WAITING);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED);
    CHECK(meshcore_companion_silent_starts(&comp) == 1);
    CHECK(logged("no answer from the radio module"));
    CHECK(meshcore_companion_answered(&comp) == 0); /* 0.9.51: nothing heard: maybe no companion */
    /* Actions fail at once instead of waiting. */
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_ZERO_HOP));
    run(20, 0);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_FAILED);
    /* It keeps trying; the radio comes back. */
    run(MESHCORE_COMPANION_RETRY_MS + MESHCORE_COMPANION_REPLY_MS + 100, 0);
    CHECK(meshcore_companion_silent_starts(&comp) == 2);
    radio.silent = false;
    run(MESHCORE_COMPANION_RETRY_MS + 1000, 0);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED);
}

/* 0.9.40: the companion's battery, 2 s after the start-up, then each minute. */
static void test_battery(void)
{
    setup_radio();
    start(0);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
    CHECK(!meshcore_companion_info(&comp)->has_battery);
    run(MESHCORE_COMPANION_BATTERY_FIRST_MS + 500, 0);
    CHECK(meshcore_companion_info(&comp)->has_battery && meshcore_companion_info(&comp)->battery_mv == 3920);
    CHECK(logged("radio battery 3920 mV") && radio.commands[20] == 1);
    run(MESHCORE_COMPANION_BATTERY_MS, 0);
    CHECK(radio.commands[20] == 2 && meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
    /* An old firmware: refused, not asked again for an hour; the link stays. */
    setup_radio();
    radio.old_firmware = true;
    start(0);
    run(MESHCORE_COMPANION_BATTERY_FIRST_MS + MESHCORE_COMPANION_BATTERY_MS + 500, 0);
    CHECK(radio.commands[20] == 1 && !meshcore_companion_info(&comp)->has_battery);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
}

static void test_lost_after_ready(void)
{
    setup_radio();
    radio.deaf_after_ready = true;
    start(0);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
    CHECK(meshcore_model_radio(&model) != NULL);
    /* 0.9.40: the first question after the start-up is the battery's (2 s). */
    run(MESHCORE_COMPANION_BATTERY_FIRST_MS + MESHCORE_COMPANION_REPLY_MS + 100, 0);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED);
    CHECK(logged("radio module lost"));
    CHECK(meshcore_model_radio(&model) == NULL);       /* no stale settings */
    CHECK(meshcore_model_node_count(&model) == 3);     /* contacts kept, they age */
    CHECK(meshcore_companion_silent_starts(&comp) == 0);
    /* 0.9.51 (issue #2): it answered before going deaf: a companion, whatever
     * happens next. */
    CHECK(meshcore_companion_answered(&comp) > 0);
    CHECK(meshcore_companion_answered(NULL) == 0);
}

static void test_garbage(void)
{
    setup_radio();
    start(0);
    size_t nodes = meshcore_model_node_count(&model);
    /* Noise, an impossible length, then truncated and hostile frames. */
    uint8_t noise[300];
    for (size_t i = 0; i < sizeof(noise); ++i)
        noise[i] = (uint8_t)(i * 37U + 11U);
    meshcore_companion_feed(&comp, noise, sizeof(noise), clock_ms);
    uint8_t huge[3] = {'>', 0xFF, 0xFF};
    meshcore_companion_feed(&comp, huge, sizeof(huge), clock_ms);
    uint8_t short_contact[40] = {0x8A};
    reply(short_contact, sizeof(short_contact));
    uint8_t short_msg[5] = {17, 0, 0, 0, 1};
    reply(short_msg, sizeof(short_msg));
    uint8_t short_ctrl[6] = {0x8E, 1, 2, 3, 0x92, 0};
    reply(short_ctrl, sizeof(short_ctrl));
    /* A contact whose name is invalid UTF-8 with control characters. */
    contact_t bad = {{0}, 9, "", 99999999, 0, 0};
    for (int k = 0; k < 32; ++k)
        bad.key[k] = (uint8_t)(0x30 + k);
    uint8_t cf[148];
    contact_bytes(0x8A, &bad, cf);
    memcpy(cf + 1 + 32 + 3 + 64, "Ab\xC3\x28\tz\xF0\x9F\x98", 9);
    reply(cf, 148);
    /* A channel message for a slot that does not exist (offline queue). */
    radio.offline = 3;
    uint8_t waiting = 0x83;
    reply(&waiting, 1);
    deliver(0);
    run(50, 0);
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
    CHECK(meshcore_model_node_count(&model) == nodes + 1);
    const meshcore_node_t *n = meshcore_model_find_node(&model, bad.key);
    CHECK(n != NULL && meshcore_model_name_valid(n->name) && strcmp(n->name, "Ab?( z???") == 0);
    CHECK(n->type == MESHCORE_NODE_UNKNOWN && !n->has_location);
    CHECK(logged("message of channel 7 dropped"));
}

static void test_clean_text(void)
{
    char out[16];
    meshcore_companion_clean_text((const uint8_t *)"caf\xC3\xA9\n ok  ", 11, out, 15);
    CHECK(strcmp(out, "caf\xC3\xA9  ok") == 0);
    /* Never cut a character: 4 bytes allowed, "é" would end at byte 5. */
    meshcore_companion_clean_text((const uint8_t *)"abc\xC3\xA9", 5, out, 4);
    CHECK(strcmp(out, "abc") == 0);
    /* Overlong and surrogate encodings are refused. */
    meshcore_companion_clean_text((const uint8_t *)"\xC0\xAF\xED\xA0\x80", 5, out, 15);
    CHECK(strcmp(out, "?????") == 0);
    meshcore_companion_clean_text(NULL, 0, out, 15);
    CHECK(out[0] == '\0');
    uint8_t enc[8];
    CHECK(meshcore_companion_encode((const uint8_t *)"\x16\x03", 2, enc, sizeof(enc)) == 5);
    CHECK(enc[0] == '<' && enc[1] == 2 && enc[2] == 0 && enc[3] == 0x16);
    CHECK(meshcore_companion_encode((const uint8_t *)"x", 1, enc, 3) == 0);
}

/* 0.6.12: status of a repeater, telemetry of a sensor, room login: a guest
 * login first (repeaters answer only clients in their access list). */
/* 0.9.14: routes from the contacts, trace-route. */
static void test_trace(void)
{
    setup_radio();
    radio.contacts[0].path_set = true; /* the relay: direct */
    radio.contacts[0].path_len = 0;
    radio.contacts[1].path_set = true; /* Bob: through the relay, 2 bytes a hop */
    radio.contacts[1].path_len = 0x41;
    radio.contacts[1].path[0] = 0x10;
    radio.contacts[1].path[1] = 0x11;
    radio.trace_snr = 22;
    start(0);
    const meshcore_node_t *relay = meshcore_model_find_node(&model, radio.contacts[0].key);
    const meshcore_node_t *bob = meshcore_model_find_node(&model, radio.contacts[1].key);
    const meshcore_node_t *room = meshcore_model_find_node(&model, radio.contacts[2].key);
    CHECK(relay && relay->has_path && relay->path_hops == 0 && relay->path_hash_size == 1);
    CHECK(bob && bob->has_path && bob->path_hops == 1 && bob->path_hash_size == 2 && bob->path[0] == 0x10 &&
          bob->path[1] == 0x11);
    CHECK(room && !room->has_path);

    /* Bob, a client: there through the relay; the route is read again first. */
    unsigned int reads = radio.commands[30];
    CHECK(meshcore_model_request_trace(&model, bob->key));
    CHECK(!meshcore_model_request_trace(&model, relay->key)); /* one at a time */
    run(100, 0);
    CHECK(radio.commands[30] == reads + 1 && radio.commands[36] == 1);
    CHECK(radio.last_len == 12 && radio.last_cmd[9] == 1 && radio.last_cmd[10] == 0x10 && radio.last_cmd[11] == 0x11);
    CHECK(meshcore_model_trace_state(&model) == MESHCORE_ACTION_IDLE);
    const meshcore_trace_t *t = meshcore_model_node_trace(&model, bob->key);
    CHECK(t && t->hops == 1 && t->hash_size == 2 && t->hashes[0][0] == 0x10 && t->hashes[0][1] == 0x11);
    CHECK(t->snr_quarter_db[0] == 22 && t->snr_quarter_db[1] == -10);
    CHECK(logged("trace-route to 404142, 1 hops") && logged("trace-route back, 1 hops, SNR back here -2.50 dB"));
    CHECK(meshcore_model_node_trace(&model, relay->key) == NULL);

    /* The relay, a repeater in direct range: itself and back. */
    CHECK(meshcore_model_request_trace(&model, relay->key));
    run(100, 0);
    CHECK(radio.commands[36] == 2 && radio.last_len == 11 && radio.last_cmd[9] == 0 && radio.last_cmd[10] == 0x10);
    t = meshcore_model_node_trace(&model, relay->key);
    CHECK(t && t->hops == 1 && t->hash_size == 1 && t->hashes[0][0] == 0x10);

    /* The room: no route known, nothing sent. */
    CHECK(meshcore_model_request_trace(&model, room->key));
    run(100, 0);
    CHECK(radio.commands[36] == 2 && meshcore_model_trace_state(&model) == MESHCORE_ACTION_FAILED &&
          meshcore_model_trace_failure(&model) == MESHCORE_TRACE_FAIL_NO_ROUTE);
    CHECK(logged("trace-route to 707172 not sent: no route known yet"));

    /* Not back: failure after the radio's estimate plus margin. */
    radio.node_silent = true;
    CHECK(meshcore_model_request_trace(&model, relay->key));
    run(1000, 0);
    CHECK(meshcore_model_trace_state(&model) == MESHCORE_ACTION_RUNNING);
    run(2000 + MESHCORE_COMPANION_ACK_MARGIN_MS + 100, 0);
    CHECK(meshcore_model_trace_state(&model) == MESHCORE_ACTION_FAILED &&
          meshcore_model_trace_failure(&model) == MESHCORE_TRACE_FAIL_NO_ANSWER);
    CHECK(logged("trace-route not back in time"));
    /* Someone else's trace (another tag) is ignored. */
    radio.node_silent = false;
    uint8_t foreign[16] = {0x89, 0, 1, 0, 0xEE, 0xEE, 0xEE, 0xEE, 0, 0, 0, 0, 0x10, 5, 5, 0};
    reply(foreign, 15);
    run(50, 0);
    CHECK(meshcore_model_trace_state(&model) == MESHCORE_ACTION_FAILED);
    /* Route changed in the radio: the trace reads it first. */
    radio.contacts[1].path_len = 0x42; /* two hops now */
    radio.contacts[1].path[2] = 0x70;
    radio.contacts[1].path[3] = 0x71;
    CHECK(meshcore_model_request_trace(&model, bob->key));
    run(100, 0);
    CHECK(bob->path_hops == 2 && radio.last_len == 10 + 2 * 3);
    t = meshcore_model_node_trace(&model, bob->key);
    CHECK(t && t->hops == 3 && t->hashes[2][0] == 0x10 && t->snr_quarter_db[2] == 24);
}

static void test_node_requests(void)
{
    setup_radio();
    contact_t sensor = {{0}, 4, "Capteur Serre", 0, 0, 1797000000U - 300};
    for (int k = 0; k < 32; ++k)
        sensor.key[k] = (uint8_t)(0xA0 + k);
    radio.contacts[3] = sensor;
    radio.contact_count = 4;
    start(0);
    const uint8_t *relay = radio.contacts[0].key;
    CHECK(meshcore_model_find_node(&model, relay) != NULL);
    /* First request: guest login (empty password), then the status. */
    CHECK(meshcore_model_request_status(&model, relay));
    run(200, 0);
    CHECK(radio.commands[26] == 1 && radio.commands[27] == 1);
    CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_IDLE);
    const meshcore_node_status_t *st = meshcore_model_node_status(&model, relay);
    CHECK(st != NULL && st->battery_mv == 4120 && st->noise_floor_dbm == -112 && st->packets_received == 1234 &&
          st->packets_sent == 567 && st->airtime_s == 3600 && st->uptime_s == 3 * 86400);
    /* Second: the session is kept, straight to the status. */
    CHECK(meshcore_model_request_status(&model, relay));
    run(200, 0);
    CHECK(radio.commands[26] == 1 && radio.commands[27] == 2 &&
          meshcore_model_status_state(&model) == MESHCORE_ACTION_IDLE);
    /* The node does not answer: failure after its estimate plus margin, not at once. */
    radio.node_silent = true;
    CHECK(meshcore_model_request_status(&model, relay));
    run(1000, 0);
    CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_RUNNING);
    run(MESHCORE_COMPANION_REQ_MIN_MS + MESHCORE_COMPANION_ACK_MARGIN_MS, 0);
    CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_FAILED &&
          meshcore_model_status_failure(&model) == MESHCORE_STATUS_FAIL_NO_ANSWER);
    /* No answer forgets the session: next time a login again, here refused. */
    radio.node_silent = false;
    radio.login_refused = true;
    CHECK(meshcore_model_request_status(&model, relay));
    run(200, 0);
    CHECK(radio.commands[26] == 2 && radio.commands[27] == 3);
    CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_FAILED &&
          meshcore_model_status_failure(&model) == MESHCORE_STATUS_FAIL_LOGIN_REFUSED);
    radio.login_refused = false;
    /* Sensor: login, telemetry (Cayenne LPP). */
    const uint8_t *serre = radio.contacts[3].key;
    CHECK(meshcore_model_request_status(&model, serre));
    run(200, 0);
    CHECK(radio.commands[39] == 1 && radio.last_len == 36);
    st = meshcore_model_node_status(&model, serre);
    CHECK(st != NULL && st->has_voltage && st->voltage_mv == 4100 && st->has_temperature &&
          st->temperature_tenth_c == 230 && st->has_humidity && st->humidity_tenth_percent == 485 &&
          st->has_pressure && st->pressure_tenth_hpa == 10140);
    /* Heard but not in the radio's contacts: said so, nothing sent. */
    meshcore_node_t stranger;
    memset(&stranger, 0, sizeof(stranger));
    stranger.key[0] = 0xEE;
    stranger.type = MESHCORE_NODE_REPEATER;
    snprintf(stranger.name, sizeof(stranger.name), "Relais inconnu");
    stranger.last_heard_ms = clock_ms;
    CHECK(meshcore_model_heard_node(&model, &stranger));
    unsigned int logins = radio.commands[26];
    CHECK(meshcore_model_request_status(&model, stranger.key));
    run(100, 0);
    CHECK(radio.commands[26] == logins && meshcore_model_status_state(&model) == MESHCORE_ACTION_FAILED &&
          meshcore_model_status_failure(&model) == MESHCORE_STATUS_FAIL_NOT_CONTACT);
    /* Room: login with the user's password, the conversation is logged in. */
    size_t room = 0;
    const meshcore_node_t *salon = meshcore_model_find_node(&model, radio.contacts[2].key);
    CHECK(salon != NULL && meshcore_model_contact_conversation(&model, salon, &room));
    CHECK(meshcore_model_request_login(&model, room, "secret"));
    run(200, 0);
    CHECK(radio.commands[26] == logins + 1 && radio.last_len == 33 + 6 && memcmp(radio.last_cmd + 33, "secret", 6) == 0);
    CHECK(meshcore_model_login_state(&model) == MESHCORE_ACTION_IDLE && meshcore_model_conversation(&model, room)->logged_in);
    CHECK(logged("request to 101112: answer received"));
}

/* 1.2.0: remote administration of a repeater: admin login (rights read
 * from the login answer), console commands and their answers, silence,
 * a reboot that never answers, refusals and the radio's loss. */
static void test_admin(void)
{
    setup_radio();
    radio.admin_password = "root42";
    start(0);
    const uint8_t *relay = radio.contacts[0].key;
    meshcore_admin_t const *a = meshcore_model_admin(&model);
    CHECK(!meshcore_model_admin_command(&model, "ver")); /* not logged in */
    /* The guest password: logged in, but no admin rights. */
    CHECK(meshcore_model_admin_login(&model, relay, "hello"));
    run(200, 0);
    CHECK(radio.commands[26] == 1 && a->state == MESHCORE_ACTION_FAILED && !a->logged_in &&
          a->failure == MESHCORE_ADMIN_FAIL_NOT_ADMIN);
    /* Refused. */
    radio.login_refused = true;
    CHECK(meshcore_model_admin_login(&model, relay, "nope"));
    run(200, 0);
    CHECK(a->state == MESHCORE_ACTION_FAILED && a->failure == MESHCORE_ADMIN_FAIL_REFUSED);
    radio.login_refused = false;
    /* The admin password: the password never stays in the model. */
    CHECK(meshcore_model_admin_login(&model, relay, "root42"));
    run(200, 0);
    CHECK(radio.commands[26] == 3 && memcmp(radio.last_cmd + 33, "root42", 6) == 0);
    CHECK(a->state == MESHCORE_ACTION_IDLE && a->logged_in && a->failure == MESHCORE_ADMIN_FAIL_NONE);
    CHECK(a->password[0] == '\0');
    /* A command, blanks trimmed: sent as a CLI text to the node, its answer shown. */
    unsigned int sends = radio.commands[2];
    CHECK(meshcore_model_admin_command(&model, "  ver "));
    run(300, 0);
    CHECK(radio.commands[2] == sends + 1 && radio.last_cmd[1] == 1 && memcmp(radio.last_cmd + 7, relay, 6) == 0 &&
          strcmp(radio.cli_last, "ver") == 0);
    CHECK(a->state == MESHCORE_ACTION_IDLE && a->line_count == 1 && a->lines[0].answered &&
          strcmp(a->lines[0].command, "ver") == 0 && strcmp(a->lines[0].reply, "v1.11.0-test (Build: 1-Jan-2027)") == 0);
    /* Several lines: line breaks kept, CR dropped. Nothing lands in the conversations. */
    size_t convs = meshcore_model_conversation_count(&model);
    CHECK(meshcore_model_admin_command(&model, "neighbors"));
    run(300, 0);
    CHECK(a->line_count == 2 && strcmp(a->lines[1].reply, "A0A1A2A3:120:28\nB0B1B2B3:3600:-14") == 0);
    CHECK(meshcore_model_conversation_count(&model) == convs);
    /* Empty, too long or multi-line commands are refused. */
    char big[200];
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    CHECK(!meshcore_model_admin_command(&model, "   ") && !meshcore_model_admin_command(&model, big) &&
          !meshcore_model_admin_command(&model, "a\nb"));
    /* No answer: failed after the wait, the session kept. */
    radio.cli_silent = true;
    CHECK(meshcore_model_admin_command(&model, "get tx"));
    run(1000, 0);
    CHECK(a->state == MESHCORE_ACTION_RUNNING);
    run(MESHCORE_COMPANION_REQ_MIN_MS + MESHCORE_COMPANION_ACK_MARGIN_MS, 0);
    CHECK(a->state == MESHCORE_ACTION_FAILED && a->failure == MESHCORE_ADMIN_FAIL_NO_ANSWER && a->logged_in &&
          a->lines[2].failed);
    /* Reboot never answers: done, the session gone. */
    CHECK(meshcore_model_admin_command(&model, "reboot"));
    run(MESHCORE_COMPANION_REQ_MAX_MS + MESHCORE_COMPANION_ACK_MARGIN_MS + 1000U, 0);
    CHECK(a->state == MESHCORE_ACTION_IDLE && !a->logged_in && a->lines[3].answered && !a->lines[3].failed);
    radio.cli_silent = false;
    /* The ring keeps the last 16 lines. */
    CHECK(meshcore_model_admin_login(&model, relay, "root42"));
    run(200, 0);
    for (int k = 0; k < 20; ++k) {
        char cmd[16];
        snprintf(cmd, sizeof(cmd), "set x %d", k);
        CHECK(meshcore_model_admin_command(&model, cmd));
        run(300, 0);
    }
    CHECK(a->line_count == MESHCORE_MODEL_ADMIN_LINES && strcmp(a->lines[15].command, "set x 19") == 0 &&
          strcmp(a->lines[15].reply, "OK") == 0);
    /* Another node: a new console. */
    CHECK(!meshcore_model_admin_login(&model, radio.contacts[1].key, "root42")); /* a companion: no console */
    CHECK(meshcore_model_admin_login(&model, radio.contacts[2].key, "root42")); /* a room server has one */
    CHECK(a->line_count == 0 && !a->logged_in);
    run(200, 0);
    /* The radio lost while a command waits: failed, logged out. */
    CHECK(meshcore_model_admin_login(&model, relay, "root42"));
    run(200, 0);
    radio.silent = true;
    CHECK(meshcore_model_admin_command(&model, "clock"));
    run(MESHCORE_COMPANION_REPLY_MS + 500U, 0);
    CHECK(a->state == MESHCORE_ACTION_FAILED && a->failure == MESHCORE_ADMIN_FAIL_NO_RADIO && !a->logged_in);
    CHECK(logged("admin login to 101112: done"));
}

/* Stage 2 options (0.8.0): path identifiers, advert position, favourites,
 * radio survey, first-heard nodes. */
static void test_stage2(void)
{
    setup_radio();
    radio.contacts[0].flags = 0x01; /* the relay is a favourite already */
    start(0);
    /* Read at start-up: path mode (DEVICE_INFO), position and policy (SELF_INFO). */
    uint8_t mode = 9;
    CHECK(meshcore_model_path_hash_mode(&model, &mode) && mode == 0);
    const meshcore_advert_location_t *loc = meshcore_model_advert_location(&model);
    CHECK(loc != NULL && loc->share && loc->latitude_e6 == 44500000 && loc->longitude_e6 == 166000);
    const meshcore_node_t *relay = meshcore_model_find_node(&model, radio.contacts[0].key);
    const meshcore_node_t *bob = meshcore_model_find_node(&model, radio.contacts[1].key);
    CHECK(relay != NULL && relay->favourite && bob != NULL && !bob->favourite);

    /* Path identifiers on 3 bytes; a bad mode refused before sending. */
    CHECK(!meshcore_model_request_path_hash_mode(&model, 3));
    CHECK(meshcore_model_request_path_hash_mode(&model, 2));
    run(100, 0);
    CHECK(radio.path_hash_mode == 2 && meshcore_model_path_hash_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_path_hash_mode(&model, &mode) && mode == 2);

    /* Position in adverts: the coordinates, then the policy. */
    meshcore_advert_location_t want = {.share = true, .latitude_e6 = 44500000, .longitude_e6 = 170000};
    CHECK(meshcore_model_request_advert_location(&model, &want));
    run(100, 0);
    CHECK(radio.advert_lat == 44500000 && radio.advert_lon == 170000 && radio.loc_policy == 1);
    CHECK(radio.last_cmd[0] == 38 && radio.last_cmd[1] == 1 /* manual add kept */);
    CHECK(meshcore_model_advert_location_state(&model) == MESHCORE_ACTION_IDLE &&
          meshcore_model_advert_location(&model)->longitude_e6 == 170000);
    /* None: the radio forgets the coordinates too. */
    want.share = false;
    CHECK(meshcore_model_request_advert_location(&model, &want));
    run(100, 0);
    CHECK(radio.advert_lat == 0 && radio.advert_lon == 0 && radio.loc_policy == 0);
    CHECK(!meshcore_model_advert_location(&model)->share);
    meshcore_advert_location_t bad = {.share = true, .latitude_e6 = 91000000, .longitude_e6 = 0};
    CHECK(!meshcore_model_request_advert_location(&model, &bad));

    /* Favourite: the record read back, written with only the flag changed. */
    CHECK(meshcore_model_request_favourite(&model, radio.contacts[1].key, true));
    run(100, 0);
    CHECK(radio.commands[30] == 1 && radio.contacts[1].flags == 0x01);
    CHECK(radio.written[35] == 0xFF && get32(radio.written + 1 + 32 + 3 + 64 + 32 + 12) == radio.contacts[1].lastmod);
    CHECK(meshcore_model_favourite_state(&model) == MESHCORE_ACTION_IDLE &&
          meshcore_model_find_node(&model, radio.contacts[1].key)->favourite);
    /* The clean-up of inactive contacts spares favourites: the relay (a
     * favourite, no conversation) counts once it is no longer one. */
    size_t spared = meshcore_model_purge_count(&model, 1000U, clock_ms);
    CHECK(meshcore_model_request_favourite(&model, radio.contacts[0].key, false));
    run(100, 0);
    CHECK(radio.contacts[0].flags == 0 && !meshcore_model_find_node(&model, radio.contacts[0].key)->favourite);
    CHECK(meshcore_model_purge_count(&model, 1000U, clock_ms) == spared + 1);
    /* Unknown to the radio: failed, nothing written. */
    uint8_t stranger[6] = {0xEE, 1, 2, 3, 4, 5};
    CHECK(!meshcore_model_request_favourite(&model, stranger, true));

    /* Radio survey. */
    CHECK(meshcore_model_radio_stats(&model) == NULL && meshcore_model_request_radio_stats(&model));
    run(100, 0);
    const meshcore_radio_stats_t *st = meshcore_model_radio_stats(&model);
    CHECK(st != NULL && st->noise_floor_dbm == -118 && st->last_rssi_dbm == -97 && st->last_snr_quarter_db == -18 &&
          st->tx_air_s == 42 && st->rx_air_s == 610);

    /* A node heard for the first time: counted once. Auto-add of repeaters
     * off: the radio does not keep it (pending). */
    meshcore_autoadd_t manual = {true, MESHCORE_AUTOADD_CHAT, 0};
    CHECK(meshcore_model_set_autoadd(&model, &manual));
    run(100, 0);
    CHECK(meshcore_model_new_contact_count(&model) == 0);
    contact_t newcomer = {{0}, 2, "Relais Escassefort", 44550000, 300000, radio.time, 0};
    for (int k = 0; k < 32; ++k)
        newcomer.key[k] = (uint8_t)(0xC0 + k);
    uint8_t push[148];
    reply(push, contact_bytes(0x8A, &newcomer, push));
    run(50, 0);
    CHECK(meshcore_model_new_contact_count(&model) == 1 &&
          memcmp(meshcore_model_last_new_contact(&model), newcomer.key, 6) == 0);
    reply(push, contact_bytes(0x8A, &newcomer, push)); /* heard again: not new */
    run(50, 0);
    CHECK(meshcore_model_new_contact_count(&model) == 1);
    CHECK(logged("heard, not in the radio's contacts"));
    /* AJOUTER AUX CONTACTS (0.8.2): the full key from its advert, sent with
     * CMD_ADD_UPDATE_CONTACT; then a contact, kept by the radio. */
    const meshcore_node_t *nc = meshcore_model_find_node(&model, newcomer.key);
    CHECK(nc != NULL && nc->pending);
    CHECK(!meshcore_model_request_adopt(&model, stranger) && !meshcore_model_request_adopt(&model, radio.contacts[1].key));
    CHECK(meshcore_model_request_adopt(&model, newcomer.key) && meshcore_model_contact_adopting(&model));
    CHECK(!meshcore_model_request_adopt(&model, newcomer.key)); /* one at a time */
    run(100, 0);
    CHECK(radio.written[0] == 9 && memcmp(radio.written + 1, newcomer.key, 32) == 0 && radio.written[33] == 2);
    CHECK(memcmp(radio.written + 1 + 32 + 3 + 64, "Relais Escassefort", 18) == 0);
    nc = meshcore_model_find_node(&model, newcomer.key);
    CHECK(nc != NULL && !nc->pending && strcmp(nc->name, "Relais Escassefort") == 0);
    CHECK(meshcore_model_contact_state(&model) == MESHCORE_ACTION_IDLE && !meshcore_model_contact_adopting(&model));
    CHECK(logged("\"Relais Escassefort\" added to the radio's contacts"));
    CHECK(!meshcore_model_request_adopt(&model, newcomer.key)); /* a contact now */

    /* Emergency wipe (0.9.21): every node, favourites and conversations
     * included, removed from the radio one by one, then from the model. */
    size_t nodes = meshcore_model_node_count(&model);
    unsigned int removes = radio.commands[15];
    CHECK(nodes >= 4);
    CHECK(meshcore_model_request_wipe(&model) && !meshcore_model_request_wipe(&model)); /* one at a time */
    run(400, 0);
    CHECK(meshcore_model_purge_state(&model) == MESHCORE_ACTION_IDLE && meshcore_model_node_count(&model) == 0);
    CHECK(radio.commands[15] >= removes + 4);
    CHECK(!meshcore_model_request_wipe(&model)); /* nothing left */

    /* Older firmware: refused, said so, the rest goes on. */
    radio.old_firmware = true;
    CHECK(meshcore_model_request_path_hash_mode(&model, 1) && meshcore_model_request_radio_stats(&model));
    run(200, 0);
    CHECK(meshcore_model_path_hash_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(meshcore_model_radio_stats_state(&model) == MESHCORE_ACTION_FAILED && meshcore_model_radio_stats(&model) != NULL);
    CHECK(logged("path identifier size refused"));

}

/* 0.9.44: a received message's packet found in the receive log: its
 * repeaters, SNR, RSSI and its other copies. */
static void rx_log(uint8_t type, const uint8_t *path, uint8_t count, const uint8_t *payload, size_t size, int8_t snr4,
                   int8_t rssi)
{
    uint8_t f[300];
    size_t i = 0;
    f[i++] = 0x88;
    f[i++] = (uint8_t)snr4;
    f[i++] = (uint8_t)rssi;
    f[i++] = (uint8_t)((type << 2) | 1U); /* flood */
    f[i++] = count;                       /* 1-byte identifiers */
    memcpy(f + i, path, count);
    i += count;
    memcpy(f + i, payload, size);
    i += size;
    reply(f, i);
}

static const meshcore_message_t *last_message(size_t conv)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(&model, conv);
    return c != NULL && c->count > 0 ? meshcore_model_message(&model, conv, c->count - 1U) : NULL;
}

static void test_message_paths(void)
{
    setup_radio();
    start(0); /* the same two messages came at start-up: these are others */
    radio.time += 61;
    /* The channel message the radio is about to hand over, heard first
     * through two repeaters, then a packet of someone else. */
    uint8_t payload[MESHCORE_PACKET_MAX_PAYLOAD];
    size_t size = 0;
    CHECK(meshcore_packet_channel_text(radio.secrets[1], radio.time, "Bob", "salut la compagnie", payload, &size));
    static const uint8_t two[2] = {0x10, 0x20}, one[1] = {0x30};
    rx_log(MESHCORE_PACKET_TYPE_GRP_TXT, two, 2, payload, size, (int8_t)(5 * 4), -84);
    uint8_t other[40];
    memcpy(other, payload, sizeof(other));
    other[5] ^= 0x55;
    rx_log(MESHCORE_PACKET_TYPE_GRP_TXT, one, 1, other, sizeof(other), 0, -100);
    /* The direct message too: to this radio (A0), from Bob, one repeater. */
    uint8_t dm_packet[20] = {0xA0, radio.contacts[1].key[0], 0x12, 0x34};
    rx_log(MESHCORE_PACKET_TYPE_TXT_MSG, one, 1, dm_packet, sizeof(dm_packet), (int8_t)(-2 * 4), -97);
    run(20, 0);
    radio.offline = 2;
    uint8_t waiting = 0x83;
    reply(&waiting, 1);
    run(200, 0);
    const meshcore_message_t *m = last_message(channel_conversation(1));
    CHECK(m != NULL && strcmp(m->text, "salut la compagnie") == 0 && m->status == MESHCORE_MESSAGE_RECEIVED);
    CHECK(m->has_snr && m->snr_quarter_db == 6 * 4 && m->sent_epoch == radio.time && !m->direct_route);
    CHECK(m->relays == 1 && m->relay_paths == 1 && m->paths[0].hash_count == 2 && m->paths[0].hash_size == 1);
    CHECK(memcmp(m->paths[0].hashes, two, 2) == 0 && m->paths[0].snr_quarter_db == 5 * 4);
    CHECK(m->has_rssi && m->rssi == -84 && m->packet_hash != 0);
    uint32_t channel_id = m->id;
    const meshcore_message_t *d = last_message(direct_conversation(radio.contacts[1].key));
    CHECK(d != NULL && strcmp(d->text, "Tu es là ?") == 0 && d->direct_route && d->has_snr);
    CHECK(d->relays == 1 && d->relay_paths == 1 && d->paths[0].hashes[0] == 0x30 && d->rssi == -97);
    /* Later copies: another way (kept), the same way again (only counted). */
    rx_log(MESHCORE_PACKET_TYPE_GRP_TXT, one, 1, payload, size, 0, -90);
    rx_log(MESHCORE_PACKET_TYPE_GRP_TXT, two, 2, payload, size, 0, -90);
    run(50, 0);
    m = meshcore_model_find_message(&model, channel_id, NULL);
    CHECK(m->relays == 3 && m->relay_paths == 2 && m->paths[1].hashes[0] == 0x30 && m->rssi == -84);
    /* Too late: not counted any more. */
    run(MESHCORE_COMPANION_COPIES_MS + 1000U, 0);
    rx_log(MESHCORE_PACKET_TYPE_GRP_TXT, one, 1, payload, size, 0, -90);
    run(50, 0);
    CHECK(meshcore_model_find_message(&model, channel_id, NULL)->relays == 3);
    CHECK(comp.paths_found == 2);
    /* A direct message whose packet was not heard: no path, no harm. */
    radio.offline = 1;
    reply(&waiting, 1);
    run(200, 0);
    d = last_message(direct_conversation(radio.contacts[1].key));
    CHECK(d != NULL && d->relays == 0 && d->relay_paths == 0 && !d->has_rssi);
}

/* 0.9.44: names come from the radio's records. An advert of a known
 * contact is only its key (PUSH_CODE_ADVERT): the record is read again, so
 * a node renamed by its owner is renamed here, and a node shown without a
 * name (kept nameless, then found by DISCOVER) gets it. */
static void discovery_reply(uint32_t tag, const uint8_t *key8)
{
    uint8_t push[4 + 6 + 8] = {0x8E, (uint8_t)(int8_t)(-4 * 4), (uint8_t)(int8_t)-100, 0, 0x90 | 2, 20};
    put32(push + 6, tag);
    memcpy(push + 10, key8, 8);
    reply(push, sizeof(push));
}

static void test_names(void)
{
    setup_radio();
    contact_t gaujac = {{0}, 2, "", 0, 0, 1797000000U - 60};
    for (int k = 0; k < 32; ++k)
        gaujac.key[k] = (uint8_t)(0x86 + k);
    gaujac.flags = 1; /* a favourite, kept without its name */
    radio.contacts[3] = gaujac;
    radio.contact_count = 4;
    start(0);
    const meshcore_node_t *relay = meshcore_model_find_node(&model, radio.contacts[0].key);
    const meshcore_node_t *g = meshcore_model_find_node(&model, radio.contacts[3].key);
    CHECK(relay && strcmp(relay->name, "Relais Meilhan") == 0);
    CHECK(g && g->name[0] == '\0' && g->favourite && !g->pending);

    /* The relay's owner renames it: its next advert renames it here. */
    radio.contacts[0].name = "Relais Gaujac";
    unsigned int reads = radio.commands[30];
    uint8_t advert[1 + 32] = {0x80};
    memcpy(advert + 1, radio.contacts[0].key, 32);
    reply(advert, sizeof(advert));
    run(100, 0);
    CHECK(radio.commands[30] == reads + 1 && strcmp(relay->name, "Relais Gaujac") == 0);
    CHECK(logged("node 101112 now named \"Relais Gaujac\""));
    /* The same advert again: read, nothing changes, nothing logged. */
    log_count = 0;
    reply(advert, sizeof(advert));
    run(100, 0);
    CHECK(radio.commands[30] == reads + 2 && strcmp(relay->name, "Relais Gaujac") == 0 && !logged("now named"));

    /* DISCOVER finds the nameless favourite: its record is read; still
     * nameless in the radio, so still nameless here. */
    CHECK(meshcore_model_request_discovery(&model));
    run(50, 0);
    uint32_t tag = get32(radio.last_cmd + 3);
    reads = radio.commands[30];
    discovery_reply(tag, radio.contacts[3].key);
    run(100, 0);
    CHECK(radio.commands[30] == reads + 1 && g->name[0] == '\0' && g->favourite);
    /* Its advert reaches the radio, which keeps the name: here too, and in
     * the DISCOVER list. */
    radio.contacts[3].name = "Repeater Gaujac \xF0\x9F\x93\xB6";
    memcpy(advert + 1, radio.contacts[3].key, 32);
    reply(advert, sizeof(advert));
    run(100, 0);
    CHECK(strcmp(g->name, "Repeater Gaujac \xF0\x9F\x93\xB6") == 0 && g->favourite);
    const meshcore_discovered_t *d = meshcore_model_find_discovered(&model, g->key);
    CHECK(d && strcmp(d->name, "Repeater Gaujac \xF0\x9F\x93\xB6") == 0);
    /* A named node found again: no read. */
    reads = radio.commands[30];
    discovery_reply(tag, radio.contacts[0].key);
    run(100, 0);
    CHECK(radio.commands[30] == reads);
    /* A node the radio does not keep (full key unknown): nothing asked. */
    uint8_t stranger[8] = {0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7};
    discovery_reply(tag, stranger);
    run(100, 0);
    CHECK(radio.commands[30] == reads && meshcore_model_find_node(&model, stranger) != NULL);
    run(MESHCORE_COMPANION_DISCOVERY_MS, 0);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_IDLE);

    /* Several adverts at once: each record read once, none lost. */
    radio.contacts[0].name = "Relais 3";
    radio.contacts[1].name = "Bob B.";
    reads = radio.commands[30];
    for (int k = 0; k < 2; ++k)
        for (size_t c = 0; c < 2; ++c) {
            memcpy(advert + 1, radio.contacts[c].key, 32);
            reply(advert, sizeof(advert));
        }
    run(200, 0);
    const meshcore_node_t *bob = meshcore_model_find_node(&model, radio.contacts[1].key);
    CHECK(radio.commands[30] == reads + 2 && strcmp(relay->name, "Relais 3") == 0 && bob &&
          strcmp(bob->name, "Bob B.") == 0);
    /* A record gone from the radio: refused, the name stays. */
    radio.contact_count = 1;
    memcpy(advert + 1, radio.contacts[1].key, 32);
    reply(advert, sizeof(advert));
    run(100, 0);
    CHECK(strcmp(bob->name, "Bob B.") == 0);
}

/* 0.9.49: DISCOVER with whole keys, then every node found asked all it
 * gives; a record read again after an advert brings its position. */
static void discovery_reply32(uint32_t tag, const uint8_t *key32, uint8_t type)
{
    uint8_t push[4 + 6 + 32] = {0x8E, (uint8_t)(int8_t)(5 * 4), (uint8_t)(int8_t)-90, 0, (uint8_t)(0x90 | type), 24};
    put32(push + 6, tag);
    memcpy(push + 10, key32, 32);
    reply(push, sizeof(push));
}

static void test_inquiry(void)
{
    setup_radio();
    start(0);
    const meshcore_node_t *relay = meshcore_model_find_node(&model, radio.contacts[0].key);
    CHECK(relay && relay->has_location && relay->latitude_e6 == 44510000);
    uint8_t stranger[32];
    for (int k = 0; k < 32; ++k)
        stranger[k] = (uint8_t)(0xC0 + k);
    CHECK(meshcore_model_request_discovery(&model));
    run(50, 0);
    CHECK(radio.last_cmd[0] == 55 && radio.last_cmd[1] == 0x80);
    uint32_t tag = get32(radio.last_cmd + 3);
    discovery_reply32(tag, radio.contacts[0].key, 2);
    discovery_reply32(tag, stranger, 2);
    run(200, 0);
    CHECK(meshcore_model_discovered_count(&model) == 2 && !meshcore_model_inquiry(&model, NULL, NULL));
    run(MESHCORE_COMPANION_DISCOVERY_MS, 0); /* over: the inquiry starts */
    size_t done = 9, total = 0;
    CHECK(meshcore_model_inquiry(&model, &done, &total) && total == 2 && done == 0);
    run(40000, 0);
    CHECK(!meshcore_model_inquiry(&model, NULL, NULL) && logged("inquiry over: 2 node(s) asked"));
    CHECK(radio.commands[42] == 2 && radio.commands[57] == 4 && radio.commands[50] == 4);
    /* The relay the radio keeps: everything. */
    const meshcore_node_details_t *d = meshcore_model_details(&model, radio.contacts[0].key);
    CHECK(d && d->kept && d->has_full_key && memcmp(d->full_key, radio.contacts[0].key, 32) == 0);
    CHECK(d->has_location && d->latitude_e6 == 44510000 && d->type == MESHCORE_NODE_REPEATER);
    CHECK(strcmp(d->owner, "Pierre F4XYZ / Marmande") == 0 && strcmp(d->firmware, "v1.11.0-6d32193") == 0);
    CHECK(d->has_clock && d->clock_offset_s >= 0 && d->clock_offset_s <= 10 && d->features == 0x80);
    CHECK(d->has_advert_path && d->advert_path_len == 1 && d->advert_epoch == radio.time - 90);
    CHECK(d->guest == MESHCORE_GUEST_ACCEPTED && d->has_stats && d->stats.battery_mv == 4120 && d->stats.has_extended);
    CHECK(d->stats.noise_floor_dbm == -112 && d->stats.uptime_s == 3 * 86400U && d->stats.received == 1234);
    CHECK(d->has_neighbours && d->neighbour_total == 3 && d->neighbour_count == 2);
    CHECK(d->neighbours[0].prefix[0] == 0xA0 && d->neighbours[0].heard_s_ago == 60 && d->neighbours[0].snr_quarter_db == 40);
    CHECK(d->neighbours[1].snr_quarter_db == -12 && d->inquired_epoch != 0);
    /* The stranger: not kept, but it answered: its name here, and the radio
     * keeps it for now (an anonymous request), so the guest login works. */
    const meshcore_node_details_t *s = meshcore_model_details(&model, stranger);
    const meshcore_node_t *sn = meshcore_model_find_node(&model, stranger);
    CHECK(s && !s->kept && strcmp(s->name, "Relais Gaujac") == 0 && s->guest == MESHCORE_GUEST_ACCEPTED);
    CHECK(sn && strcmp(sn->name, "Relais Gaujac") == 0 && !sn->has_location);
    CHECK(strcmp(meshcore_model_find_discovered(&model, stranger)->name, "Relais Gaujac") == 0);
    CHECK(logged("inquiry C0C1C2 done (2/2): not in the radio's contacts, no position advertised yet"));
    CHECK(logged("inquiry 101112: clock +") && logged(" s from ours, forwarding off"));
    /* Asked again at once: not on air again (2 min). */
    unsigned int anon = radio.commands[57];
    CHECK(meshcore_model_request_discovery(&model));
    run(50, 0);
    tag = get32(radio.last_cmd + 3);
    discovery_reply32(tag, stranger, 2);
    run(MESHCORE_COMPANION_DISCOVERY_MS + 5000, 0);
    CHECK(radio.commands[57] == anon && !meshcore_model_inquiry(&model, NULL, NULL));
    /* Its advert reaches the radio (kept for now): the record read again
     * gives its position here; the same for the relay when it moves. */
    contact_t g = {{0}, 2, "Relais Gaujac", 44489500, 102500, radio.time};
    memcpy(g.key, stranger, 32);
    radio.contacts[3] = g;
    radio.contact_count = 4;
    uint8_t advert[1 + 32] = {0x80};
    memcpy(advert + 1, stranger, 32);
    reply(advert, sizeof(advert));
    run(100, 0);
    CHECK(sn->has_location && sn->latitude_e6 == 44489500 && logged("node C0C1C2 placed at 44.48950, 0.10250"));
    CHECK(s->has_location && s->latitude_e6 == 44489500); /* kept across restarts with it */
    radio.contacts[0].lat = 44600000;
    memcpy(advert + 1, radio.contacts[0].key, 32);
    reply(advert, sizeof(advert));
    run(100, 0);
    CHECK(relay->latitude_e6 == 44600000 && d->latitude_e6 == 44600000);
    /* The model cleared (another radio): the details stay, a node found
     * again takes its name and position from them. */
    meshcore_model_clear(&model);
    CHECK(meshcore_model_details(&model, stranger) != NULL);
    meshcore_node_t again;
    memset(&again, 0, sizeof(again));
    memcpy(again.key, stranger, 6);
    again.type = MESHCORE_NODE_REPEATER;
    CHECK(meshcore_model_heard_node(&model, &again));
    sn = meshcore_model_find_node(&model, stranger);
    CHECK(sn && strcmp(sn->name, "Relais Gaujac") == 0 && sn->has_location && sn->latitude_e6 == 44489500);

    /* A session already open (the user asked its status just before): no
     * login sent, and the guest login counts as accepted. */
    setup_radio();
    start(0);
    uint8_t prefix6[6];
    memcpy(prefix6, radio.contacts[0].key, 6);
    CHECK(meshcore_model_request_status(&model, prefix6));
    run(3000, 0);
    unsigned int logins = radio.commands[26];
    CHECK(logins == 1 && meshcore_model_request_discovery(&model));
    run(50, 0);
    tag = get32(radio.last_cmd + 3);
    discovery_reply32(tag, radio.contacts[0].key, 2);
    run(MESHCORE_COMPANION_DISCOVERY_MS + 20000, 0);
    d = meshcore_model_details(&model, radio.contacts[0].key);
    CHECK(radio.commands[26] == logins && d && d->guest == MESHCORE_GUEST_ACCEPTED && d->has_stats);
    CHECK(logged("done (1/1): in the radio's contacts, position known, guest accepted"));

    /* A node that refuses the guest login: nothing more asked of it. */
    setup_radio();
    radio.login_refused = true;
    start(0);
    CHECK(meshcore_model_request_discovery(&model));
    run(50, 0);
    tag = get32(radio.last_cmd + 3);
    stranger[0] = 0xD0;
    discovery_reply32(tag, stranger, 2);
    run(MESHCORE_COMPANION_DISCOVERY_MS + 20000, 0);
    s = meshcore_model_details(&model, stranger);
    CHECK(s && s->guest == MESHCORE_GUEST_REFUSED && !s->has_stats && radio.commands[27] == 0 && radio.commands[50] == 0);
    CHECK(logged("guest login refused") && logged("inquiry over: 1 node(s) asked"));
    /* No answer at all to the anonymous requests: each step gives up in time. */
    setup_radio();
    radio.anon_silent = true;
    radio.node_silent = true;
    start(0);
    CHECK(meshcore_model_request_discovery(&model));
    run(50, 0);
    tag = get32(radio.last_cmd + 3);
    stranger[0] = 0xE0;
    discovery_reply32(tag, stranger, 2);
    run(MESHCORE_COMPANION_DISCOVERY_MS + 60000, 0);
    CHECK(logged("no answer to the owner") && logged("no answer to the guest login") && logged("inquiry over"));
    CHECK(meshcore_companion_state(&comp) == MESHCORE_COMPANION_READY);
}

int main(void)
{
    test_clean_text();
    test_startup(0);
    test_startup(1); /* every frame split byte by byte */
    test_startup(7);
    test_actions();
    test_message_paths();
    test_node_requests();
    test_admin();
    test_trace();
    test_names();
    test_inquiry(); /* 0.9.49 */
    test_stage2();
    test_no_radio();
    test_battery();
    test_lost_after_ready();
    test_garbage();
    puts("meshcore_companion: ok");
    return 0;
}
