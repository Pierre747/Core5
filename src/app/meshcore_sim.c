#include "meshcore_sim.h"
#include "meshcore_channel.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MINUTE 60000UL
#define HOUR (60UL * MINUTE)
#define SIM_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SELF_ADVERT_MS (15UL * MINUTE) /* own advert period while connected */
#define STRANGER 0x7FF0U /* identity of the repeater only Discover finds */

typedef struct {
    uint16_t initial, pool;          /* nodes loaded at start / identities available */
    uint32_t advert_min, advert_max; /* 0: no spontaneous adverts */
    uint32_t message_min, message_max;
    int16_t rssi_base, rssi_spread;  /* dBm */
    int16_t snr_base, snr_spread;    /* tenths of dB */
    uint8_t fail_percent;            /* share of messages sent then timing out */
    bool incomplete, radio, stale_start;
    meshcore_link_state_t link;
} profile_t;

static const profile_t profiles[MESHCORE_SIM_SCENARIO_COUNT] = {
    [MESHCORE_SIM_NORMAL] = {6, 12, 20000, 60000, 45000, 120000, -92, 12, 55, 30, 0, false, true, false,
                             MESHCORE_LINK_CONNECTED},
    [MESHCORE_SIM_EMPTY] = {0, 0, 0, 0, 0, 0, -92, 12, 55, 30, 0, false, true, false, MESHCORE_LINK_CONNECTED},
    [MESHCORE_SIM_BUSY] = {MESHCORE_MODEL_MAX_NODES, MESHCORE_MODEL_MAX_NODES + 16U, 2000, 6000, 5000, 15000, -95, 15,
                           40, 50, 0, false, true, false, MESHCORE_LINK_CONNECTED}, /* full: 500 nodes (0.9.14) */
    [MESHCORE_SIM_DEGRADED] = {6, 12, 20000, 60000, 30000, 90000, -120, 5, -100, 50, 30, false, true, false,
                               MESHCORE_LINK_CONNECTED},
    [MESHCORE_SIM_DISCONNECTED] = {6, 12, 20000, 60000, 45000, 120000, -92, 12, 55, 30, 0, false, true, false,
                                   MESHCORE_LINK_CONNECTED},
    [MESHCORE_SIM_TX_FAILURE] = {6, 12, 20000, 60000, 30000, 30000, -92, 12, 55, 30, 100, false, true, false,
                                 MESHCORE_LINK_CONNECTED},
    [MESHCORE_SIM_INCOMPLETE] = {6, 12, 20000, 60000, 0, 0, -100, 15, 20, 60, 0, true, false, false,
                                 MESHCORE_LINK_CONNECTED},
    [MESHCORE_SIM_RECONNECT] = {6, 12, 20000, 60000, 45000, 120000, -92, 12, 55, 30, 0, false, true, true,
                                MESHCORE_LINK_DISCONNECTED},
};

static const char *const names[MESHCORE_SIM_SCENARIO_COUNT] = {
    "Réseau normal",  "Réseau vide",          "Réseau chargé",      "Dégradation radio",
    "Perte de connexion", "Transmission en échec", "Données incomplètes", "Reconnexion"};

/* Fictional roster. Identities beyond the table reuse it with a number. */
static const struct {
    const char *name;
    meshcore_node_type_t type;
} roster[] = {
    {"Relais Crête", MESHCORE_NODE_REPEATER},   {"Portable Alpha", MESHCORE_NODE_CHAT},
    {"Salon Atelier", MESHCORE_NODE_ROOM},      {"Capteur Rivière", MESHCORE_NODE_SENSOR},
    {"Portable Bravo", MESHCORE_NODE_CHAT},     {"Relais Vallée", MESHCORE_NODE_REPEATER},
    {"Base Atelier", MESHCORE_NODE_CHAT},       {"Relais Pont", MESHCORE_NODE_REPEATER},
    {"Capteur Serre", MESHCORE_NODE_SENSOR},    {"Portable Charlie", MESHCORE_NODE_CHAT},
    {"Salon Club", MESHCORE_NODE_ROOM},         {"Mobile Sud", MESHCORE_NODE_CHAT},
};
#define ROSTER_SIZE (sizeof(roster) / sizeof(roster[0]))
static const uint32_t start_ages[] = {90000, 4 * MINUTE, 12 * MINUTE, 40 * MINUTE, 3 * HOUR, 50 * HOUR};

enum { PHASE_IDLE, PHASE_LOSE, PHASE_CONNECTING, PHASE_CONNECTED };

static uint32_t mix(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352DU;
    x ^= x >> 15;
    x *= 0x846CA68BU;
    return x ^ (x >> 16);
}
static uint32_t next_random(meshcore_sim_t *s)
{
    uint32_t x = s->rng; /* xorshift32, never zero */
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}
static int32_t spread(meshcore_sim_t *s, int32_t base, int32_t amount)
{
    if (amount <= 0)
        return base;
    return base - amount + (int32_t)(next_random(s) % (uint32_t)(2 * amount + 1));
}
static uint32_t interval(meshcore_sim_t *s, uint32_t low, uint32_t high)
{
    return high <= low ? low : low + next_random(s) % (high - low + 1);
}
static bool due(uint32_t clock, uint32_t t) { return (int32_t)(clock - t) >= 0; }
static uint32_t until(uint32_t clock, uint32_t t) { return due(clock, t) ? 0 : t - clock; }
static const profile_t *profile(const meshcore_sim_t *s) { return &profiles[s->scenario]; }

/* Key of an identity, from the seed only (no random draw). */
static void identity_key(const meshcore_sim_t *s, uint16_t identity, uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    uint32_t h = mix(s->seed ^ (identity * 0x9E3779B9U));
    key[0] = 0xC0; /* never all zero */
    key[1] = (uint8_t)identity;
    key[2] = (uint8_t)(identity >> 8);
    key[3] = (uint8_t)h;
    key[4] = (uint8_t)(h >> 8);
    key[5] = (uint8_t)(h >> 16);
}

/* Stable attributes come from the seed and the identity only; the signal of
 * each reception comes from the running generator. */
static void make_node(meshcore_sim_t *s, uint16_t identity, uint32_t heard_ms, meshcore_node_t *n)
{
    const profile_t *p = profile(s);
    uint32_t h = mix(s->seed ^ (identity * 0x9E3779B9U));
    memset(n, 0, sizeof(*n));
    identity_key(s, identity, n->key);
    size_t base = identity % ROSTER_SIZE;
    n->type = roster[base].type;
    if (identity == STRANGER) {
        n->type = MESHCORE_NODE_REPEATER;
        snprintf(n->name, sizeof(n->name), "Relais Moulin");
    } else if (identity < ROSTER_SIZE)
        snprintf(n->name, sizeof(n->name), "%s", roster[base].name);
    else
        snprintf(n->name, sizeof(n->name), "%s %u", roster[base].name, (unsigned int)identity + 1U);
    n->last_heard_ms = heard_ms;
    n->has_signal = true;
    n->rssi_dbm = (int16_t)spread(s, p->rssi_base, p->rssi_spread);
    n->snr_tenth_db = (int16_t)spread(s, p->snr_base, p->snr_spread);
    if (identity % 3 != 2) {
        /* Fictional coordinates, for the future map only. */
        n->has_location = true;
        n->latitude_e6 = 45000000L + (int32_t)(h % 40000U) - 20000;
        n->longitude_e6 = 5000000L + (int32_t)((h >> 12) % 60000U) - 30000;
    }
    /* Routes (0.9.14), 2 bytes per hop (every key starts with C0): direct,
     * through Relais Crête, through Relais Vallée then Crête, or unknown. */
    static const uint16_t via[3][2] = {{0, 0}, {0, 0}, {5, 0}};
    unsigned int route = identity % 4U;
    if (route < 3U && identity != STRANGER) {
        n->has_path = true;
        n->path_hash_size = 2;
        n->path_hops = (uint8_t)route;
        for (unsigned int i = 0; i < route; ++i) {
            uint8_t k[MESHCORE_MODEL_KEY_PREFIX];
            identity_key(s, via[route][i], k);
            memcpy(n->path + 2U * i, k, 2);
        }
        if ((route >= 1U && identity == via[route][0]) || (route == 2U && identity == via[route][1]))
            n->path_hops = 0; /* not through itself: in direct range */
    }
    if (n->type == MESHCORE_NODE_CHAT || n->type == MESHCORE_NODE_SENSOR) {
        n->has_battery = true;
        n->battery_percent = (uint8_t)(20U + (h >> 24) % 81U);
    }
    if (p->incomplete) {
        if (identity % 2 == 0)
            n->name[0] = '\0';
        if (identity % 3 == 0)
            n->type = MESHCORE_NODE_UNKNOWN;
        n->has_location = false;
        n->has_battery = false;
        n->has_signal = identity % 2 == 1;
        if (!n->has_signal)
            n->rssi_dbm = n->snr_tenth_db = 0;
    }
}

static void hear(meshcore_sim_t *s, uint16_t identity, uint32_t heard_ms)
{
    meshcore_node_t node;
    make_node(s, identity, heard_ms, &node);
    /* A contact stays one; a new or pending node follows auto-add. */
    const meshcore_node_t *known = meshcore_model_find_node(s->model, node.key);
    node.pending = (known == NULL || known->pending) && !meshcore_model_autoadd_allows(s->model, node.type, 0);
    meshcore_model_heard_node(s->model, &node);
    meshcore_model_contact_heard(s->model, node.key, heard_ms); /* its DMs waiting go again */
}

static const uint8_t *random_key(meshcore_sim_t *s)
{
    size_t count = meshcore_model_node_count(s->model);
    if (count == 0)
        return NULL;
    return meshcore_model_node(s->model, next_random(s) % count)->key;
}

static void set_radio(meshcore_sim_t *s)
{
    meshcore_radio_config_t radio = {869618000UL, 62500UL, 8, 8, 14, true, "EU/UK Narrow"};
    meshcore_model_set_radio(s->model, &radio);
    /* As a companion radio reports them (DEVICE_INFO, SELF_INFO). */
    meshcore_model_set_path_hash_mode(s->model, 0);
    meshcore_advert_location_t none = {.share = false};
    meshcore_model_set_advert_location(s->model, &none);
}

static bool connected(const meshcore_sim_t *s) { return meshcore_model_link(s->model) == MESHCORE_LINK_CONNECTED; }

static void advert(meshcore_sim_t *s)
{
    const profile_t *p = profile(s);
    size_t count = meshcore_model_node_count(s->model);
    if (s->burst > 0) {
        /* After reconnection, every known node is heard again in turn. */
        size_t index = count >= s->burst ? count - s->burst : 0;
        --s->burst;
        const meshcore_node_t *n = meshcore_model_node(s->model, index);
        if (n != NULL)
            hear(s, (uint16_t)(n->key[1] | (n->key[2] << 8)), s->clock_ms);
        return;
    }
    bool fresh = s->next_identity < p->pool && (count == 0 || next_random(s) % 5 == 0);
    if (fresh) {
        hear(s, s->next_identity++, s->clock_ms);
    } else if (count != 0) {
        const meshcore_node_t *n = meshcore_model_node(s->model, next_random(s) % count);
        hear(s, (uint16_t)(n->key[1] | (n->key[2] << 8)), s->clock_ms);
    }
}

/* Fictional texts for incoming traffic, chosen without the generator. */
static const char *const chatter[] = {
    "Relais OK de mon côté.",           "Quelqu’un sur la fréquence ?",      "Je passe par le pont dans 10 min.",
    "Batterie à 60 %, tout va bien.",   "Bien reçu, merci.",                 "Signal faible mais lisible.",
    "Point de rendez-vous confirmé.",   "Test de portée, répondez si reçu.",
};
#define CHATTER_SIZE (sizeof(chatter) / sizeof(chatter[0]))

/* Conversation with this contact, else the public channel; SIZE_MAX if none. */
static size_t conversation_for(const meshcore_sim_t *s, const uint8_t *key)
{
    size_t count = meshcore_model_conversation_count(s->model), public_channel = SIZE_MAX;
    for (size_t i = 0; i < count; ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(s->model, i);
        if (c->type == MESHCORE_CONVERSATION_CHANNEL) {
            if (c->channel == 0)
                public_channel = i;
        } else if (key != NULL && memcmp(c->key, key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return i;
    }
    return public_channel;
}

/* 0.9.44: what the radio says of a received message, as a real one does:
 * its SNR, the sender's clock, and the copies heard in the receive log
 * with the repeaters they came through (2-byte identifiers: every
 * simulated key starts with C0). */
static bool received_with(meshcore_sim_t *s, size_t conversation, const char *sender, const char *text, int hops,
                          uint32_t at_ms)
{
    uint32_t h = mix((uint32_t)hops * 0x9e3779b9U ^ (uint32_t)strlen(text) ^ s->seed);
    meshcore_reception_t rx = {.has_snr = true, .snr_quarter_db = (int8_t)(40 - hops * 9 - (int)(h % 12U)),
                               .sent_epoch = 0};
    uint32_t id = 0;
    if (!meshcore_model_receive_message_with(s->model, conversation, sender, text, hops, &rx, at_ms, &id))
        return false;
    uint8_t path[6];
    uint8_t count = 0;
    for (size_t i = 0; i < meshcore_model_node_count(s->model) && count < (uint8_t)hops && count < 3U; ++i) {
        const meshcore_node_t *n = meshcore_model_node(s->model, (i + h) % meshcore_model_node_count(s->model));
        if (n->type != MESHCORE_NODE_REPEATER)
            continue;
        path[2U * count] = n->key[0];
        path[2U * count + 1U] = n->key[1];
        ++count;
    }
    if (hops > 0 && count == 0)
        return true; /* no repeater known yet: no path to give */
    int8_t rssi = (int8_t)(-62 - hops * 11 - (int)(h % 9U));
    (void)meshcore_model_message_copy(s->model, id, h | 1U, path, 2, count, rx.snr_quarter_db, rssi);
    if (count > 1) /* heard a second time, by a shorter way */
        (void)meshcore_model_message_copy(s->model, id, h | 1U, path + 2, 2, (uint8_t)(count - 1U),
                                          (int8_t)(rx.snr_quarter_db - 6), (int8_t)(rssi - 7));
    return true;
}

/* A message from the node with this key arrives in its conversation. */
static void incoming(meshcore_sim_t *s, const uint8_t *key)
{
    size_t index = conversation_for(s, key);
    const meshcore_node_t *node = meshcore_model_find_node(s->model, key);
    uint32_t h = mix(s->seed ^ s->clock_ms ^ 0x5bd1e995U);
    const char *sender = node != NULL && node->name[0] != '\0' ? node->name : "Nœud inconnu";
    if (index == SIZE_MAX ||
        !received_with(s, index, sender, chatter[h % CHATTER_SIZE], (int)((h >> 8) % 4U), s->clock_ms))
        meshcore_model_push_event(s->model, MESHCORE_EVENT_MESSAGE_RECEIVED, key, s->clock_ms);
}

/* Messages the user sent: taken from the model, resolved after a delay. */
static void take_outgoing(meshcore_sim_t *s)
{
    uint32_t id;
    while (s->outgoing_count < MESHCORE_SIM_MAX_OUTGOING && meshcore_model_take_outgoing(s->model, &id)) {
        s->outgoing[s->outgoing_count].id = id;
        s->outgoing[s->outgoing_count].tx_ms = s->clock_ms + MESHCORE_SIM_TX_MS;
        s->outgoing[s->outgoing_count].due_ms = s->clock_ms + MESHCORE_SIM_ACK_MS;
        s->outgoing[s->outgoing_count].transmitted = false;
        ++s->outgoing_count;
    }
}

/* One step of a taken message; true when it is finished. Transmission:
 * SENT (one tick), final outside DMs; without a radio module, FAILED. Then a
 * DM gets its acknowledgement (DELIVERED, two ticks) or times out (FAILED). */
static bool step_outgoing(meshcore_sim_t *s, uint8_t i)
{
    uint32_t id = s->outgoing[i].id;
    size_t index = 0;
    if (meshcore_model_find_message(s->model, id, &index) == NULL)
        return true; /* dropped from its conversation meanwhile */
    bool direct = meshcore_model_conversation(s->model, index)->type == MESHCORE_CONVERSATION_DIRECT;
    if (!s->outgoing[i].transmitted) {
        if (!due(s->clock_ms, s->outgoing[i].tx_ms))
            return false;
        if (!connected(s)) {
            meshcore_model_message_result(s->model, id, MESHCORE_MESSAGE_FAILED, s->clock_ms);
            return true;
        }
        meshcore_model_message_result(s->model, id, MESHCORE_MESSAGE_SENT, s->clock_ms);
        s->outgoing[i].transmitted = true;
        if (!direct)
            return true; /* channels and rooms have no acknowledgement */
    }
    if (!due(s->clock_ms, s->outgoing[i].due_ms))
        return false;
    uint8_t fail = profile(s)->fail_percent;
    bool lost = s->ack_loss || fail >= 100U || (fail > 0U && mix(s->seed ^ id) % 100U < fail);
    meshcore_model_message_result(s->model, id, lost ? MESHCORE_MESSAGE_FAILED : MESHCORE_MESSAGE_DELIVERED,
                                  s->clock_ms);
    return true;
}

static void process_outgoing(meshcore_sim_t *s)
{
    take_outgoing(s);
    for (uint8_t i = 0; i < s->outgoing_count;) {
        if (step_outgoing(s, i)) {
            memmove(&s->outgoing[i], &s->outgoing[i + 1], (size_t)(s->outgoing_count - i - 1U) * sizeof(s->outgoing[0]));
            --s->outgoing_count;
        } else
            ++i;
    }
}

static void message(meshcore_sim_t *s)
{
    const uint8_t *key = random_key(s);
    if (key == NULL)
        return;
    if (profile(s)->fail_percent > next_random(s) % 100U) {
        meshcore_model_push_event(s->model, MESHCORE_EVENT_MESSAGE_SENT, key, s->clock_ms);
        if (!s->failure_pending) {
            s->failure_pending = true;
            s->failure_due_ms = s->clock_ms + 10000U; /* no acknowledgement in time */
        }
    } else
        incoming(s, key);
}

static void schedule(meshcore_sim_t *s, uint8_t phase, uint32_t delay)
{
    s->phase = phase;
    s->transition_pending = true;
    s->next_transition_ms = s->clock_ms + delay;
}

static void transition(meshcore_sim_t *s)
{
    s->transition_pending = false;
    switch (s->phase) {
    case PHASE_LOSE:
        meshcore_model_set_link(s->model, MESHCORE_LINK_DISCONNECTED, s->clock_ms);
        s->failure_pending = false;
        break;
    case PHASE_CONNECTING:
        meshcore_model_set_link(s->model, MESHCORE_LINK_CONNECTING, s->clock_ms);
        schedule(s, PHASE_CONNECTED, 5000);
        return;
    case PHASE_CONNECTED:
        meshcore_model_set_link(s->model, MESHCORE_LINK_CONNECTED, s->clock_ms);
        /* A node announces itself once its radio link is up. */
        meshcore_model_set_self_advert(s->model, s->clock_ms);
        s->next_self_advert_ms = s->clock_ms + SELF_ADVERT_MS;
        if (profile(s)->radio && meshcore_model_radio(s->model) == NULL)
            set_radio(s);
        s->burst = (uint16_t)meshcore_model_node_count(s->model);
        s->next_advert_ms = s->clock_ms + 500U;
        break;
    default:
        break;
    }
    s->phase = PHASE_IDLE;
}

/* ---- Advert and discovery asked by the user ----------------------------- */

/* 1.2.0: a repeater's console, as the MeshCore repeater firmware answers
 * (CommonCLI): "get x" gives "> value", a setting "OK", "neighbors" one
 * "prefix:seconds:snr×4" line each, "reboot" nothing at all. */
static void sim_admin(meshcore_sim_t *s)
{
    s->admin_pending = false;
    const meshcore_node_t *n = meshcore_model_find_node(s->model, s->admin_key);
    if (s->admin_login) {
        meshcore_admin_failure_t why = !connected(s)                             ? MESHCORE_ADMIN_FAIL_NO_RADIO
                                       : n == NULL                               ? MESHCORE_ADMIN_FAIL_NOT_CONTACT
                                       : strcmp(s->admin_password, "wrong") == 0 ? MESHCORE_ADMIN_FAIL_REFUSED
                                       : strcmp(s->admin_password, "guest") == 0 ? MESHCORE_ADMIN_FAIL_NOT_ADMIN
                                                                                 : MESHCORE_ADMIN_FAIL_NONE;
        memset(s->admin_password, 0, sizeof(s->admin_password));
        if (why == MESHCORE_ADMIN_FAIL_NONE && n != NULL && s->admin_name[0] == '\0')
            snprintf(s->admin_name, sizeof(s->admin_name), "%s", n->name);
        meshcore_model_admin_login_result(s->model, why);
        return;
    }
    if (!connected(s)) {
        meshcore_model_admin_failed(s->model, MESHCORE_ADMIN_FAIL_NO_RADIO);
        return;
    }
    const char *c = s->admin_command;
    char reply[MESHCORE_MODEL_ADMIN_REPLY_SIZE];
    uint32_t epoch = meshcore_model_wall_epoch(s->model, s->clock_ms);
    uint32_t day = (epoch != 0 ? epoch : 1798814400U + s->clock_ms / 1000U) % 86400U; /* no wall clock: 1 Jan. 2027, noon */
    if (strcmp(c, "reboot") == 0) {
        meshcore_model_admin_failed(s->model, MESHCORE_ADMIN_FAIL_NO_ANSWER); /* it restarts, silent */
        return;
    }
    if (strcmp(c, "ver") == 0)
        snprintf(reply, sizeof(reply), "v1.11.0-sim (Build: 1-Jan-2027)");
    else if (strcmp(c, "clock") == 0 || strcmp(c, "clock sync") == 0)
        snprintf(reply, sizeof(reply), "%s%02u:%02u - 1/1/2027 UTC", c[5] != '\0' ? "OK - clock set: " : "",
                 (unsigned)(day / 3600U), (unsigned)(day / 60U % 60U));
    else if (strcmp(c, "get name") == 0)
        snprintf(reply, sizeof(reply), "> %s", s->admin_name);
    else if (strncmp(c, "set name ", 9) == 0) {
        snprintf(s->admin_name, sizeof(s->admin_name), "%s", c + 9);
        snprintf(reply, sizeof(reply), "OK");
    } else if (strcmp(c, "get radio") == 0)
        snprintf(reply, sizeof(reply), "> 869.525,250.0,11,5");
    else if (strcmp(c, "get tx") == 0)
        snprintf(reply, sizeof(reply), "> 22");
    else if (strcmp(c, "get advert.interval") == 0)
        snprintf(reply, sizeof(reply), "> 0");
    else if (strcmp(c, "get flood.advert.interval") == 0)
        snprintf(reply, sizeof(reply), "> 12");
    else if (strncmp(c, "set ", 4) == 0)
        snprintf(reply, sizeof(reply), "OK");
    else if (strcmp(c, "advert") == 0)
        snprintf(reply, sizeof(reply), "OK - Advert sent");
    else if (strcmp(c, "neighbors") == 0) {
        size_t used = 0, shown = 0;
        reply[0] = '\0';
        for (size_t i = 0; i < meshcore_model_node_count(s->model) && shown < 4; ++i) {
            const meshcore_node_t *o = meshcore_model_node(s->model, i);
            if (o == NULL || o == n || o->type != MESHCORE_NODE_REPEATER)
                continue;
            int w = snprintf(reply + used, sizeof(reply) - used, "%s%02X%02X%02X%02X:%u:%d", shown > 0 ? "\n" : "",
                             o->key[0], o->key[1], o->key[2], o->key[3], (unsigned)(60U + 97U * shown),
                             (int)spread(s, 24 - 14 * (int32_t)shown, 10));
            if (w < 0 || (size_t)w >= sizeof(reply) - used)
                break;
            used += (size_t)w;
            ++shown;
        }
        if (shown == 0)
            snprintf(reply, sizeof(reply), "-none-");
    } else
        snprintf(reply, sizeof(reply), "Unknown command");
    meshcore_model_admin_reply(s->model, s->admin_key, reply, s->clock_ms);
}

static void take_actions(meshcore_sim_t *s)
{
    meshcore_advert_scope_t scope;
    /* The radio would store the auto-add setting (CMD_SET_OTHER_PARAMS and
     * CMD_SET_AUTOADD_CONFIG); hear() reads it from the model. */
    (void)meshcore_model_take_autoadd(s->model, NULL);
    if (!s->channel_pending && meshcore_model_take_channel(s->model, NULL, NULL, NULL)) {
        s->channel_pending = true;
        s->channel_due_ms = s->clock_ms + MESHCORE_SIM_CHANNEL_MS;
    }
    if (!s->status_pending && meshcore_model_take_status(s->model, NULL, &s->status_type)) {
        s->status_pending = true;
        s->status_due_ms = s->clock_ms + MESHCORE_SIM_STATUS_MS;
    }
    if (!s->trace_pending && meshcore_model_take_trace(s->model, s->trace_key)) {
        s->trace_pending = true;
        s->trace_due_ms = s->clock_ms + MESHCORE_SIM_TRACE_MS;
    }
    if (!s->login_pending && meshcore_model_take_login(s->model, NULL, NULL)) {
        s->login_pending = true;
        s->login_due_ms = s->clock_ms + MESHCORE_SIM_LOGIN_MS;
    }
    if (!s->admin_pending && meshcore_model_take_admin(s->model, s->admin_key, &s->admin_login, s->admin_password,
                                                       s->admin_command)) {
        s->admin_pending = true;
        s->admin_due_ms = s->clock_ms + MESHCORE_SIM_ADMIN_MS;
    }
    if (!s->remove_pending && meshcore_model_take_remove(s->model, NULL, NULL, NULL)) {
        s->remove_pending = true;
        s->remove_due_ms = s->clock_ms + MESHCORE_SIM_REMOVE_MS;
    }
    if (!s->name_pending && meshcore_model_take_name(s->model, NULL)) {
        s->name_pending = true;
        s->name_due_ms = s->clock_ms + MESHCORE_SIM_NAME_MS;
    }
    if (!s->radio_pending && meshcore_model_take_radio(s->model, NULL)) { /* CMD_SET_RADIO_PARAMS, _TX_POWER */
        s->radio_pending = true;
        s->radio_due_ms = s->clock_ms + MESHCORE_SIM_RADIO_MS;
    }
    /* Stage 2 options: answered at once, as a radio would in a few ms. */
    if (meshcore_model_take_path_hash_mode(s->model, NULL)) /* CMD_SET_PATH_HASH_MODE */
        meshcore_model_path_hash_result(s->model, connected(s));
    if (meshcore_model_take_advert_location(s->model, NULL)) /* CMD_SET_ADVERT_LATLON, _OTHER_PARAMS */
        meshcore_model_advert_location_result(s->model, connected(s));
    if (meshcore_model_take_favourite(s->model, NULL, NULL)) /* CMD_GET_CONTACT_BY_KEY, _ADD_UPDATE_CONTACT */
        meshcore_model_favourite_result(s->model, connected(s));
    if (meshcore_model_take_radio_stats(s->model)) { /* CMD_GET_STATS, radio */
        meshcore_radio_stats_t st = {
            .noise_floor_dbm = (int16_t)(-117 + (int)(next_random(s) % 5U)),
            .last_rssi_dbm = (int8_t)(-92 - (int)(next_random(s) % 12U)),
            .last_snr_quarter_db = (int8_t)(-12 + (int)(next_random(s) % 40U)),
            .tx_air_s = 37U + s->clock_ms / 600000U,
            .rx_air_s = 412U + s->clock_ms / 60000U,
            .time_ms = s->clock_ms,
        };
        meshcore_model_radio_stats_result(s->model, connected(s) ? &st : NULL);
    }
    if (!s->purge_pending && meshcore_model_take_purge(s->model, NULL, 0, NULL)) { /* CMD_REMOVE_CONTACT each */
        s->purge_pending = true;
        s->purge_due_ms = s->clock_ms + MESHCORE_SIM_PURGE_MS;
    }
    if (!s->contact_pending && meshcore_model_take_contact(s->model, NULL, NULL, NULL)) {
        s->contact_pending = true;
        s->contact_due_ms = s->clock_ms + MESHCORE_SIM_CONTACT_MS;
    }
    if (!s->advert_pending && meshcore_model_take_advert(s->model, &scope)) {
        s->advert_pending = true;
        s->advert_due_ms = s->clock_ms + MESHCORE_SIM_ADVERT_MS;
    }
    /* Also while one runs: asked again, it starts over. */
    if (meshcore_model_take_discovery(s->model, s->clock_ms)) {
        s->discovery_running = true;
        s->discovery_replies = 0;
        s->stranger_replied = false;
        s->discovery_next_ms = s->clock_ms + MESHCORE_SIM_REPLY_MS;
        s->discovery_end_ms = s->clock_ms + MESHCORE_SIM_DISCOVERY_MS;
    }
}

/* index-th node able to reply: a repeater or sensor heard with a signal
 * (simple_repeater and simple_sensor answer; companions and rooms do not). */
static const meshcore_node_t *replier(const meshcore_sim_t *s, uint8_t index)
{
    uint8_t found = 0;
    for (size_t i = 0; i < meshcore_model_node_count(s->model); ++i) {
        const meshcore_node_t *n = meshcore_model_node(s->model, i);
        uint16_t identity = (uint16_t)(n->key[1] | (n->key[2] << 8));
        if (n->has_signal && identity != STRANGER &&
            (n->type == MESHCORE_NODE_REPEATER || n->type == MESHCORE_NODE_SENSOR) && found++ == index)
            return n;
    }
    return NULL;
}

/* The unknown repeater answers only in scenarios with a roster. */
static bool stranger_exists(const meshcore_sim_t *s)
{
    return profile(s)->pool > 0 && !profile(s)->incomplete;
}

static void process_actions(meshcore_sim_t *s)
{
    take_actions(s);
    if (s->advert_pending && due(s->clock_ms, s->advert_due_ms)) {
        s->advert_pending = false;
        meshcore_model_advert_result(s->model, connected(s), s->clock_ms);
    }
    if (s->channel_pending && due(s->clock_ms, s->channel_due_ms)) {
        s->channel_pending = false;
        meshcore_model_channel_result(s->model, connected(s), NULL);
    }
    if (s->contact_pending && due(s->clock_ms, s->contact_due_ms)) {
        s->contact_pending = false;
        meshcore_model_contact_result(s->model, connected(s), s->clock_ms);
    }
    if (s->status_pending && due(s->clock_ms, s->status_due_ms)) {
        s->status_pending = false;
        meshcore_node_status_t st;
        memset(&st, 0, sizeof(st));
        st.type = s->status_type;
        if (s->status_type == MESHCORE_NODE_SENSOR) {
            st.has_temperature = st.has_humidity = st.has_voltage = true;
            st.temperature_tenth_c = (int16_t)(112 + (int)(s->clock_ms / 60000U % 40U));
            st.humidity_tenth_percent = 864;
            st.voltage_mv = 3712;
        } else {
            st.battery_mv = 4087;
            st.uptime_s = 3U * 86400U + 7U * 3600U + s->clock_ms / 1000U;
            st.airtime_s = 1260U + s->clock_ms / 20000U;
            st.packets_received = 18342U + s->clock_ms / 900U;
            st.packets_sent = 9411U + s->clock_ms / 1700U;
            st.noise_floor_dbm = -118;
        }
        meshcore_model_status_result(s->model, connected(s) ? &st : NULL, s->clock_ms);
    }
    if (s->trace_pending && due(s->clock_ms, s->trace_due_ms)) {
        s->trace_pending = false;
        uint8_t hashes[MESHCORE_MODEL_TRACE_HOPS][2], size = 1;
        meshcore_trace_failure_t why = MESHCORE_TRACE_FAIL_NO_ROUTE;
        size_t hops =
            meshcore_model_trace_plan(meshcore_model_find_node(s->model, s->trace_key), hashes, &size, &why);
        meshcore_trace_t t;
        memset(&t, 0, sizeof(t));
        t.hash_size = size;
        t.hops = (uint8_t)hops;
        for (size_t i = 0; i < hops; ++i) {
            memcpy(t.hashes[i], hashes[i], size);
            t.snr_quarter_db[i] = (int8_t)spread(s, 24, 16); /* about 6 dB, fictional */
        }
        t.snr_quarter_db[hops] = (int8_t)spread(s, 20, 16);
        meshcore_model_trace_result(s->model, connected(s) && hops > 0 ? &t : NULL,
                                    connected(s) ? why : MESHCORE_TRACE_FAIL_NO_RADIO, s->clock_ms);
    }
    if (s->login_pending && due(s->clock_ms, s->login_due_ms)) {
        s->login_pending = false;
        meshcore_model_login_result(s->model, connected(s));
    }
    if (s->admin_pending && due(s->clock_ms, s->admin_due_ms))
        sim_admin(s);
    if (s->remove_pending && due(s->clock_ms, s->remove_due_ms)) {
        s->remove_pending = false;
        meshcore_model_remove_result(s->model, connected(s));
    }
    if (s->radio_pending && due(s->clock_ms, s->radio_due_ms)) {
        s->radio_pending = false;
        meshcore_model_radio_result(s->model, connected(s));
    }
    if (s->purge_pending && due(s->clock_ms, s->purge_due_ms)) {
        s->purge_pending = false;
        meshcore_model_purge_result(s->model, connected(s));
    }
    if (s->name_pending && due(s->clock_ms, s->name_due_ms)) {
        s->name_pending = false;
        meshcore_model_name_result(s->model, connected(s));
    }
    if (s->stranger_advert && due(s->clock_ms, s->stranger_advert_ms)) {
        s->stranger_advert = false;
        if (connected(s))
            hear(s, STRANGER, s->clock_ms);
    }
    if (!s->discovery_running)
        return;
    if (!connected(s)) { /* nothing can be sent or heard */
        s->discovery_running = false;
        meshcore_model_end_discovery(s->model, false, s->clock_ms);
        return;
    }
    while (due(s->clock_ms, s->discovery_next_ms) && !due(s->clock_ms, s->discovery_end_ms)) {
        const meshcore_node_t *n = replier(s, s->discovery_replies);
        /* SNR as heard here, with a small deterministic spread. */
        int spread = (int)(mix(s->seed ^ s->discovery_replies ^ s->clock_ms) % 21U) - 10;
        if (n == NULL) {
            if (stranger_exists(s) && !s->stranger_replied) {
                /* A reply carries the key and type, never the name. */
                uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
                identity_key(s, STRANGER, key);
                const meshcore_node_t *known = meshcore_model_find_node(s->model, key);
                meshcore_model_discovery_reply(s->model, key, NULL, MESHCORE_NODE_REPEATER, 70 + spread, s->clock_ms);
                s->stranger_replied = true;
                if (known == NULL || known->name[0] == '\0') {
                    s->stranger_advert = true;
                    s->stranger_advert_ms = s->discovery_end_ms + MESHCORE_SIM_STRANGER_ADVERT_MS;
                }
                s->discovery_next_ms += MESHCORE_SIM_REPLY_MS;
                continue;
            }
            s->discovery_next_ms = s->discovery_end_ms; /* everyone answered */
            break;
        }
        meshcore_model_discovery_reply(s->model, n->key, n->name, n->type, n->snr_tenth_db + spread, s->clock_ms);
        ++s->discovery_replies;
        s->discovery_next_ms += MESHCORE_SIM_REPLY_MS;
    }
    if (due(s->clock_ms, s->discovery_end_ms)) {
        s->discovery_running = false;
        meshcore_model_end_discovery(s->model, true, s->clock_ms);
    }
}

static void process(meshcore_sim_t *s)
{
    const profile_t *p = profile(s);
    process_outgoing(s);
    process_actions(s);
    if (s->transition_pending && due(s->clock_ms, s->next_transition_ms))
        transition(s);
    if (s->failure_pending && due(s->clock_ms, s->failure_due_ms)) {
        s->failure_pending = false;
        meshcore_model_push_event(s->model, MESHCORE_EVENT_MESSAGE_FAILED, random_key(s), s->clock_ms);
    }
    if ((p->advert_min != 0 || s->burst != 0) && due(s->clock_ms, s->next_advert_ms)) {
        if (connected(s))
            advert(s);
        s->next_advert_ms = s->clock_ms + (s->burst != 0 ? 500U : interval(s, p->advert_min, p->advert_max));
    }
    if (due(s->clock_ms, s->next_self_advert_ms)) {
        if (connected(s))
            meshcore_model_set_self_advert(s->model, s->clock_ms);
        s->next_self_advert_ms = s->clock_ms + SELF_ADVERT_MS;
    }
    if (p->message_min != 0 && due(s->clock_ms, s->next_message_ms)) {
        if (connected(s))
            message(s);
        s->next_message_ms = s->clock_ms + interval(s, p->message_min, p->message_max);
    }
}

/* Device status derived from the simulated clock only: it never consumes
 * the random generator, so radio events stay identical. */
static void update_device(meshcore_sim_t *s)
{
    meshcore_device_status_t d;
    memset(&d, 0, sizeof(d));
    uint32_t minutes = s->clock_ms / MINUTE;
    if (s->scenario != MESHCORE_SIM_INCOMPLETE) {
        uint32_t now = (s->wall_minutes + minutes) % (24U * 60U);
        d.has_clock = true;
        d.hour = (uint8_t)(now / 60U);
        d.minute = (uint8_t)(now % 60U);
        d.wifi = MESHCORE_WIFI_CONNECTED;
        int32_t base = s->scenario == MESHCORE_SIM_DEGRADED ? -74 : s->scenario == MESHCORE_SIM_BUSY ? -64 : -58;
        d.has_wifi_rssi = true; /* drifts by a few dB every 30 s */
        d.wifi_rssi_dbm = (int8_t)(base + (int32_t)(mix(s->seed ^ (s->clock_ms / 30000U)) % 7U) - 3);
        d.has_battery = true;
        if (s->scenario == MESHCORE_SIM_BUSY) {
            /* Cable plugged: +1 % every 3 min, then full and still plugged. */
            uint32_t level = 64U + minutes / 3U;
            d.battery_percent = (uint8_t)(level > 100U ? 100U : level);
            d.external_power = true;
            d.charging = level < 100U;
        } else {
            uint32_t start = s->scenario == MESHCORE_SIM_DEGRADED ? 18U : 78U;
            uint32_t drained = minutes / 6U; /* -1 % every 6 min */
            d.battery_percent = (uint8_t)(drained >= start ? 1U : start - drained);
        }
    }
    meshcore_model_set_device(s->model, &d);
}

/* Own message already resolved, for the history loaded at start. */
static void seed_own(meshcore_sim_t *s, size_t conversation, const char *text, uint32_t age,
                     meshcore_message_status_t result)
{
    uint32_t id, taken;
    if (!meshcore_model_send_message(s->model, conversation, text, s->clock_ms - age, &id))
        return;
    /* A DM not received is tried again by itself (0.9.14): to the end. */
    while (meshcore_model_take_outgoing(s->model, &taken) && taken == id &&
           meshcore_model_message_result(s->model, id, result, s->clock_ms - age) &&
           meshcore_model_find_message(s->model, id, NULL)->status == MESHCORE_MESSAGE_PENDING) {
    }
}

static void seed_received(meshcore_sim_t *s, size_t conversation, const char *sender, const char *text, int hops,
                          uint32_t age)
{
    (void)received_with(s, conversation, sender, text, hops, s->clock_ms - age);
}

/* Fictional history, already read; same texts as the reference mockup.
 * Conversations first, then messages oldest first, so that the order of
 * activity matches the times. */
static void seed_conversations(meshcore_sim_t *s, bool contacts)
{
    meshcore_model_t *m = s->model;
    size_t pub = SIZE_MAX, team = SIZE_MAX, alpha = SIZE_MAX, base = SIZE_MAX, salon = SIZE_MAX;
    meshcore_model_add_conversation(m, MESHCORE_CONVERSATION_CHANNEL, "Public", NULL, 0, &pub);
    meshcore_model_add_conversation(m, MESHCORE_CONVERSATION_CHANNEL, "Équipe secours", NULL, 1, &team);
    /* Channel keys: the well-known public one, a fictional private one. */
    uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET];
    meshcore_channel_public_secret(secret);
    meshcore_model_set_channel_secret(m, pub, secret);
    for (unsigned int i = 0; i < MESHCORE_MODEL_CHANNEL_SECRET; ++i)
        secret[i] = (uint8_t)mix(s->seed ^ (0x51ED0000U + i));
    secret[0] |= 1U; /* never all zero */
    meshcore_model_set_channel_secret(m, team, secret);
    if (contacts) {
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
        identity_key(s, 1, key);
        meshcore_model_add_conversation(m, MESHCORE_CONVERSATION_DIRECT, "Portable Alpha", key, 0, &alpha);
        identity_key(s, 6, key);
        meshcore_model_add_conversation(m, MESHCORE_CONVERSATION_DIRECT, "Base Atelier", key, 0, &base);
        identity_key(s, 2, key);
        meshcore_model_add_conversation(m, MESHCORE_CONVERSATION_ROOM, "Salon Atelier", key, 0, &salon);
        meshcore_model_set_logged_in(m, salon, true); /* session from an earlier run */
    }
    /* Invalid indices (SIZE_MAX) are refused by the model. */
    seed_received(s, team, "Base Atelier", "Exercice demain 9 h au point de rendez-vous habituel.", 1, 20U * HOUR);
    seed_own(s, team, "Bien noté, je serai là.", 20U * HOUR - 4U * MINUTE, MESHCORE_MESSAGE_SENT);
    seed_received(s, salon, "Base Atelier", "Compte rendu de la sortie de dimanche en ligne.", -1, 332U * MINUTE);
    seed_received(s, salon, "Portable Charlie", "Super, merci pour les photos du relais.", -1, 315U * MINUTE);
    seed_received(s, base, NULL, "Batterie du relais changée ce matin.", 2, 170U * MINUTE);
    seed_own(s, base, "Merci, je vérifie la télémétrie.", 163U * MINUTE, MESHCORE_MESSAGE_FAILED);
    seed_received(s, pub, "Relais Crête", "Test de portée depuis la crête, quelqu’un me reçoit ?", 2, 38U * MINUTE);
    seed_own(s, pub, "Reçu 5 sur 5 depuis la vallée.", 36U * MINUTE, MESHCORE_MESSAGE_SENT);
    seed_received(s, pub, "Portable Bravo", "Ici aussi, signal faible mais lisible.", 3, 25U * MINUTE);
    seed_own(s, alpha, "Tu es toujours sur le relais de la crête ?", 18U * MINUTE, MESHCORE_MESSAGE_DELIVERED);
    meshcore_model_mark_read(m);
}

bool meshcore_sim_start(meshcore_sim_t *s, meshcore_model_t *model, meshcore_sim_scenario_t scenario,
                        uint32_t seed)
{
    if (s == NULL || model == NULL || (unsigned int)scenario >= MESHCORE_SIM_SCENARIO_COUNT ||
        model->notify_depth != 0)
        return false;
    memset(s, 0, sizeof(*s)); /* the caller's struct may be uninitialized */
    s->wall_minutes = (uint16_t)(14U * 60U + 30U);
    s->model = model;
    s->scenario = scenario;
    s->seed = seed;
    s->rng = mix(seed ^ (0xA5A5A5A5U + (uint32_t)scenario * 0x9E3779B9U));
    if (s->rng == 0)
        s->rng = 0x1234567U;
    s->started = true;
    const profile_t *p = profile(s);

    meshcore_model_clear(model);
    meshcore_model_clear_details(model); /* 0.9.49: a new simulated world, nothing learned of it yet */
    meshcore_model_set_time(model, s->clock_ms);
    meshcore_model_set_simulated(model, true);
    meshcore_model_set_self_name(model, p->incomplete ? "" : "T5 Démo");
    if (!p->incomplete) { /* fictional public key, from the seed */
        uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
        for (unsigned int i = 0; i < MESHCORE_MODEL_PUBLIC_KEY_SIZE; ++i)
            key[i] = (uint8_t)mix(seed ^ (0x5E1F0000U + i));
        key[0] |= 1U;
        meshcore_model_set_self_key(model, key);
    }
    if (!p->incomplete)
        meshcore_model_set_channel_count(model, 2); /* public channel + one private */
    if (p->radio && p->link == MESHCORE_LINK_CONNECTED)
        set_radio(s);
    /* Initial roster heard in the past; clock 0 makes ages wrap, on purpose. */
    for (uint16_t i = 0; i < p->initial; ++i) {
        uint32_t age = p->initial > 6 ? 10000U + (i * 677000U) % (6U * HOUR)
                                      : start_ages[i % (sizeof(start_ages) / sizeof(start_ages[0]))];
        if (p->stale_start)
            age += 2U * HOUR;
        hear(s, i, s->clock_ms - age);
    }
    s->next_identity = p->initial;
    if (!p->incomplete)
        seed_conversations(s, p->initial > 0);
    if (p->message_min != 0 && p->fail_percent < 100 && p->initial > 0) {
        /* Two messages arrived before the start and are still unread. The two
         * draws keep the generator sequence of the event-only versions. */
        (void)random_key(s);
        (void)random_key(s);
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
        identity_key(s, 1, key);
        size_t alpha = conversation_for(s, key);
        const meshcore_conversation_t *c = meshcore_model_conversation(model, alpha);
        if (c != NULL && c->type == MESHCORE_CONVERSATION_DIRECT) {
            meshcore_model_receive_message(model, alpha, NULL, "Oui, j’y reste jusqu’à 16 h.", 1,
                                           s->clock_ms - (uint32_t)(5U * MINUTE));
            meshcore_model_receive_message(model, alpha, NULL, "Je te préviens quand je redescends.", 1,
                                           s->clock_ms - (uint32_t)(2U * MINUTE));
        }
    }
    if (p->link == MESHCORE_LINK_CONNECTED && !p->incomplete)
        meshcore_model_set_self_advert(model, s->clock_ms - (uint32_t)(7U * MINUTE));
    s->next_self_advert_ms = s->clock_ms + 8U * MINUTE;
    meshcore_model_set_link(model, p->link, s->clock_ms);
    update_device(s);
    s->next_advert_ms = s->clock_ms + interval(s, p->advert_min, p->advert_max);
    s->next_message_ms = s->clock_ms + interval(s, p->message_min, p->message_max);
    if (scenario == MESHCORE_SIM_DISCONNECTED)
        schedule(s, PHASE_LOSE, 10000);
    else if (scenario == MESHCORE_SIM_RECONNECT)
        schedule(s, PHASE_CONNECTING, 3000);
    return true;
}

bool meshcore_sim_set_wall_clock(meshcore_sim_t *s, uint16_t minutes_of_day)
{
    if (s == NULL || !s->started || minutes_of_day >= 24U * 60U || s->model->notify_depth != 0)
        return false;
    s->wall_minutes = minutes_of_day;
    update_device(s);
    return true;
}

bool meshcore_sim_reset(meshcore_sim_t *s)
{
    if (s == NULL || !s->started)
        return false;
    uint16_t wall = s->wall_minutes;
    bool ack_loss = s->ack_loss;
    if (!meshcore_sim_start(s, s->model, s->scenario, s->seed))
        return false;
    s->ack_loss = ack_loss;
    return meshcore_sim_set_wall_clock(s, wall);
}

void meshcore_sim_set_ack_loss(meshcore_sim_t *s, bool lost)
{
    if (s != NULL)
        s->ack_loss = lost;
}

bool meshcore_sim_ack_loss(const meshcore_sim_t *s) { return s != NULL && s->ack_loss; }

void meshcore_sim_set_paused(meshcore_sim_t *s, bool paused)
{
    if (s != NULL)
        s->paused = paused;
}
bool meshcore_sim_paused(const meshcore_sim_t *s) { return s != NULL && s->paused; }
uint32_t meshcore_sim_clock(const meshcore_sim_t *s) { return s ? s->clock_ms : 0; }
meshcore_sim_scenario_t meshcore_sim_scenario(const meshcore_sim_t *s)
{
    return s ? s->scenario : MESHCORE_SIM_NORMAL;
}
const char *meshcore_sim_scenario_name(meshcore_sim_scenario_t scenario)
{
    return (unsigned int)scenario < MESHCORE_SIM_SCENARIO_COUNT ? names[scenario] : "";
}

void meshcore_sim_advance(meshcore_sim_t *s, uint32_t elapsed)
{
    if (s == NULL || !s->started || s->paused || s->model->notify_depth != 0)
        return;
    const profile_t *p = profile(s);
    while (elapsed > 0) {
        /* Messages sent since the last call leave now, not after the step. */
        take_outgoing(s);
        take_actions(s);
        /* Step to the nearest pending event, so long steps keep the order. */
        uint32_t step = elapsed;
        if (s->transition_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->next_transition_ms));
        if (s->failure_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->failure_due_ms));
        if (p->advert_min != 0 || s->burst != 0)
            step = SIM_MIN(step, until(s->clock_ms, s->next_advert_ms));
        if (p->message_min != 0)
            step = SIM_MIN(step, until(s->clock_ms, s->next_message_ms));
        step = SIM_MIN(step, until(s->clock_ms, s->next_self_advert_ms));
        for (uint8_t i = 0; i < s->outgoing_count; ++i)
            step = SIM_MIN(step, until(s->clock_ms, s->outgoing[i].transmitted ? s->outgoing[i].due_ms
                                                                                : s->outgoing[i].tx_ms));
        if (s->advert_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->advert_due_ms));
        if (s->channel_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->channel_due_ms));
        if (s->contact_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->contact_due_ms));
        if (s->name_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->name_due_ms));
        if (s->radio_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->radio_due_ms));
        if (s->purge_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->purge_due_ms));
        if (s->remove_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->remove_due_ms));
        if (s->status_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->status_due_ms));
        if (s->login_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->login_due_ms));
        if (s->admin_pending)
            step = SIM_MIN(step, until(s->clock_ms, s->admin_due_ms));
        if (s->stranger_advert)
            step = SIM_MIN(step, until(s->clock_ms, s->stranger_advert_ms));
        if (s->discovery_running) {
            step = SIM_MIN(step, until(s->clock_ms, s->discovery_next_ms));
            step = SIM_MIN(step, until(s->clock_ms, s->discovery_end_ms));
        }
        s->clock_ms += step;
        elapsed -= step;
        meshcore_model_set_time(s->model, s->clock_ms); /* before events, so ages never go negative */
        process(s);
        update_device(s);
    }
}

bool meshcore_sim_inject(meshcore_sim_t *s, meshcore_sim_injection_t injection)
{
    if (s == NULL || !s->started || s->model->notify_depth != 0)
        return false;
    switch (injection) {
    case MESHCORE_SIM_INJECT_ADVERT: {
        if (!connected(s))
            return false;
        size_t count = meshcore_model_node_count(s->model);
        if (count == 0) {
            hear(s, s->next_identity++, s->clock_ms);
        } else {
            const meshcore_node_t *n = meshcore_model_node(s->model, next_random(s) % count);
            hear(s, (uint16_t)(n->key[1] | (n->key[2] << 8)), s->clock_ms);
        }
        return true;
    }
    case MESHCORE_SIM_INJECT_MESSAGE:
        if (!connected(s))
            return false;
        incoming(s, random_key(s));
        return true;
    case MESHCORE_SIM_INJECT_TX_FAILURE:
        return meshcore_model_push_event(s->model, MESHCORE_EVENT_MESSAGE_FAILED, random_key(s), s->clock_ms);
    case MESHCORE_SIM_INJECT_LINK_LOSS:
        s->transition_pending = false;
        s->failure_pending = false;
        s->burst = 0;
        return meshcore_model_set_link(s->model, MESHCORE_LINK_DISCONNECTED, s->clock_ms);
    case MESHCORE_SIM_INJECT_LINK_RESTORE:
        if (meshcore_model_link(s->model) == MESHCORE_LINK_CONNECTED)
            return false;
        meshcore_model_set_link(s->model, MESHCORE_LINK_CONNECTING, s->clock_ms);
        schedule(s, PHASE_CONNECTED, 2000);
        return true;
    }
    return false;
}
