#include "meshcore_sim.h"
#include <stdio.h>
#include <string.h>

#define MINUTE 60000UL
#define HOUR (60UL * MINUTE)
#define SIM_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SELF_ADVERT_MS (15UL * MINUTE) /* own advert period while connected */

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
    [MESHCORE_SIM_BUSY] = {32, 48, 2000, 6000, 5000, 15000, -95, 15, 40, 50, 0, false, true, false,
                           MESHCORE_LINK_CONNECTED},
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

/* Stable attributes come from the seed and the identity only; the signal of
 * each reception comes from the running generator. */
static void make_node(meshcore_sim_t *s, uint16_t identity, uint32_t heard_ms, meshcore_node_t *n)
{
    const profile_t *p = profile(s);
    uint32_t h = mix(s->seed ^ (identity * 0x9E3779B9U));
    memset(n, 0, sizeof(*n));
    n->key[0] = 0xC0; /* never all zero */
    n->key[1] = (uint8_t)identity;
    n->key[2] = (uint8_t)(identity >> 8);
    n->key[3] = (uint8_t)h;
    n->key[4] = (uint8_t)(h >> 8);
    n->key[5] = (uint8_t)(h >> 16);
    size_t base = identity % ROSTER_SIZE;
    n->type = roster[base].type;
    if (identity < ROSTER_SIZE)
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
    meshcore_model_heard_node(s->model, &node);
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
        meshcore_model_push_event(s->model, MESHCORE_EVENT_MESSAGE_RECEIVED, key, s->clock_ms);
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

static void process(meshcore_sim_t *s)
{
    const profile_t *p = profile(s);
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
    meshcore_model_set_time(model, s->clock_ms);
    meshcore_model_set_simulated(model, true);
    meshcore_model_set_self_name(model, p->incomplete ? "" : "T5 Démo");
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
    if (p->message_min != 0 && p->fail_percent < 100 && p->initial > 0) {
        /* Two messages arrived before the start and are still unread. */
        meshcore_model_push_event(model, MESHCORE_EVENT_MESSAGE_RECEIVED, random_key(s), s->clock_ms - (uint32_t)(5U * MINUTE));
        meshcore_model_push_event(model, MESHCORE_EVENT_MESSAGE_RECEIVED, random_key(s), s->clock_ms - (uint32_t)(2U * MINUTE));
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
    if (!meshcore_sim_start(s, s->model, s->scenario, s->seed))
        return false;
    return meshcore_sim_set_wall_clock(s, wall);
}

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
        return connected(s) && meshcore_model_push_event(s->model, MESHCORE_EVENT_MESSAGE_RECEIVED,
                                                         random_key(s), s->clock_ms);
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
