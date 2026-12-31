/* Data model and deterministic simulation: plain C, no LVGL. */
#include "app/meshcore_channel.h"
#include "app/meshcore_model.h"
#include "app/meshcore_random.h"
#include "app/meshcore_sha256.h"
#include "app/meshcore_sim.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static meshcore_model_t model, other;

static meshcore_radio_config_t eu_radio(void)
{
    meshcore_radio_config_t r = {869618000UL, 62500UL, 8, 8, 14, true, "EU/UK Narrow"};
    return r;
}
static meshcore_node_t node(uint16_t id, uint32_t heard)
{
    meshcore_node_t n;
    memset(&n, 0, sizeof(n));
    n.key[0] = 0x10;
    n.key[1] = (uint8_t)id;
    n.key[2] = (uint8_t)(id >> 8);
    snprintf(n.name, sizeof(n.name), "Nœud %u", (unsigned int)id);
    n.type = MESHCORE_NODE_CHAT;
    n.last_heard_ms = heard;
    n.has_signal = true;
    n.rssi_dbm = -90;
    n.snr_tenth_db = 50;
    return n;
}

static uint32_t fnv(uint32_t h, const void *data, size_t size)
{
    const unsigned char *p = data;
    for (size_t i = 0; i < size; ++i)
        h = (h ^ p[i]) * 16777619U;
    return h;
}
/* Field by field: no struct padding in the hash. */
static uint32_t model_hash(const meshcore_model_t *m)
{
    uint32_t h = 2166136261U;
    meshcore_link_state_t link = meshcore_model_link(m);
    h = fnv(h, &link, sizeof(link));
    h = fnv(h, meshcore_model_self_name(m), strlen(meshcore_model_self_name(m)));
    const meshcore_device_status_t *d = meshcore_model_device(m);
    uint8_t device[6] = {d->hour, d->minute, (uint8_t)d->wifi, (uint8_t)d->wifi_rssi_dbm, d->battery_percent,
                         (uint8_t)(d->has_clock | d->has_wifi_rssi << 1 | d->has_battery << 2 | d->charging << 3 |
                                   d->external_power << 4)};
    h = fnv(h, device, sizeof(device));
    for (size_t i = 0; i < meshcore_model_node_count(m); ++i) {
        const meshcore_node_t *n = meshcore_model_node(m, i);
        h = fnv(h, n->key, sizeof(n->key));
        h = fnv(h, n->name, strlen(n->name));
        h = fnv(h, &n->last_heard_ms, sizeof(n->last_heard_ms));
        h = fnv(h, &n->rssi_dbm, sizeof(n->rssi_dbm));
        h = fnv(h, &n->snr_tenth_db, sizeof(n->snr_tenth_db));
    }
    for (size_t i = 0; i < meshcore_model_event_count(m); ++i) {
        meshcore_event_t e;
        CHECK(meshcore_model_event(m, i, &e));
        h = fnv(h, &e.time_ms, sizeof(e.time_ms));
        h = fnv(h, &e.type, sizeof(e.type));
        h = fnv(h, e.key, sizeof(e.key));
    }
    return h;
}

static unsigned int notified;
static bool nested_refused;
static void count_listener(const meshcore_model_t *m, void *user_data)
{
    (void)m;
    ++*(unsigned int *)user_data;
}
static void writing_listener(const meshcore_model_t *m, void *user_data)
{
    (void)m;
    (void)user_data;
    meshcore_sim_t sim;
    nested_refused = !meshcore_model_set_link(&model, MESHCORE_LINK_ERROR, 0) &&
                     !meshcore_model_set_self_name(&model, "x") && !meshcore_sim_start(&sim, &model, 0, 1);
}
static void leaving_listener(const meshcore_model_t *m, void *user_data)
{
    (void)user_data;
    CHECK(meshcore_model_unsubscribe((meshcore_model_t *)m, leaving_listener, NULL));
    ++notified;
}

static void test_validation(void)
{
    meshcore_model_init(&model);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED && meshcore_model_radio(&model) == NULL);
    CHECK(meshcore_model_revision(&model) == 0 && strcmp(meshcore_model_self_name(&model), "") == 0);
    CHECK(!meshcore_model_is_simulated(&model) && meshcore_model_node_count(&model) == 0);

    meshcore_radio_config_t r = eu_radio();
    CHECK(meshcore_model_set_radio(&model, &r));
    CHECK(meshcore_model_radio(&model)->bandwidth_hz == 62500 && meshcore_model_revision(&model) == 1);
    meshcore_radio_config_t bad[7];
    for (size_t i = 0; i < 7; ++i)
        bad[i] = eu_radio();
    bad[0].frequency_hz = 2400000000UL;
    bad[1].bandwidth_hz = 100000;
    bad[2].spreading_factor = 13;
    bad[3].coding_rate = 4;
    bad[4].tx_power_dbm = 30;
    memset(bad[5].preset, 'A', sizeof(bad[5].preset)); /* unterminated */
    bad[6].preset[0] = '\x01';
    for (size_t i = 0; i < 7; ++i)
        CHECK(!meshcore_model_set_radio(&model, &bad[i]));
    bad[4].has_tx_power = false; /* power ignored when absent */
    CHECK(meshcore_model_radio_valid(&bad[4]));
    CHECK(meshcore_model_revision(&model) == 1 && meshcore_model_radio(&model)->coding_rate == 8);
    CHECK(!meshcore_model_set_radio(&model, NULL) && meshcore_model_clear_radio(&model));
    CHECK(meshcore_model_radio(&model) == NULL);

    CHECK(meshcore_model_name_valid("") && meshcore_model_name_valid("Relais Crête"));
    char name[40];
    memset(name, 'n', sizeof(name));
    name[32] = '\0';
    CHECK(meshcore_model_name_valid(name));
    name[32] = 'n';
    name[33] = '\0';
    CHECK(!meshcore_model_name_valid(name));
    static const char *const invalid[] = {"\xC3", "\xC0\xAF", "\xED\xA0\x80", "\xF4\x90\x80\x80", "a\x01",
                                          "\x7F", "\xE2\x82"};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        CHECK(!meshcore_model_name_valid(invalid[i]));
    CHECK(!meshcore_model_name_valid(NULL) && !meshcore_model_set_self_name(&model, "\xC3"));
    CHECK(meshcore_model_set_self_name(&model, "T5 Démo") && strcmp(meshcore_model_self_name(&model), "T5 Démo") == 0);
}

static void test_nodes_and_events(void)
{
    meshcore_model_init(&model);
    meshcore_node_t n = node(1, 1000);
    meshcore_node_t wrong = n;
    memset(wrong.key, 0, sizeof(wrong.key));
    CHECK(!meshcore_model_heard_node(&model, &wrong));
    wrong = n;
    wrong.type = (meshcore_node_type_t)9;
    CHECK(!meshcore_model_heard_node(&model, &wrong));
    wrong = n;
    wrong.has_battery = true;
    wrong.battery_percent = 101;
    CHECK(!meshcore_model_heard_node(&model, &wrong));
    wrong = n;
    wrong.has_location = true;
    wrong.latitude_e6 = 91000000L;
    CHECK(!meshcore_model_heard_node(&model, &wrong));
    wrong = n;
    wrong.rssi_dbm = -300;
    CHECK(!meshcore_model_heard_node(&model, &wrong));
    wrong = n;
    wrong.name[0] = '\xFF';
    CHECK(!meshcore_model_heard_node(&model, &wrong));
    CHECK(meshcore_model_node_count(&model) == 0 && meshcore_model_event_count(&model) == 0);

    CHECK(meshcore_model_heard_node(&model, &n));
    n.last_heard_ms = 2000;
    n.rssi_dbm = -100;
    CHECK(meshcore_model_heard_node(&model, &n)); /* same key: update */
    CHECK(meshcore_model_node_count(&model) == 1 && meshcore_model_node(&model, 0)->rssi_dbm == -100);
    CHECK(meshcore_model_find_node(&model, n.key) == meshcore_model_node(&model, 0));
    CHECK(meshcore_model_find_node(&model, NULL) == NULL && meshcore_model_node(&model, 1) == NULL);
    meshcore_event_t e;
    CHECK(meshcore_model_event_count(&model) == 2 && meshcore_model_event(&model, 0, &e));
    CHECK(e.type == MESHCORE_EVENT_ADVERT && e.time_ms == 2000 && memcmp(e.key, n.key, sizeof(e.key)) == 0);

    /* Full table: the node heard least recently is replaced. */
    for (uint16_t i = 2; i <= MESHCORE_MODEL_MAX_NODES; ++i) {
        meshcore_node_t more = node(i, 3000U + i);
        CHECK(meshcore_model_heard_node(&model, &more));
    }
    CHECK(meshcore_model_node_count(&model) == MESHCORE_MODEL_MAX_NODES);
    n.last_heard_ms = 9000;
    CHECK(meshcore_model_heard_node(&model, &n)); /* node 1 is recent again */
    meshcore_node_t newcomer = node(MESHCORE_MODEL_MAX_NODES + 100U, 9100);
    CHECK(meshcore_model_heard_node(&model, &newcomer));
    CHECK(meshcore_model_node_count(&model) == MESHCORE_MODEL_MAX_NODES);
    CHECK(meshcore_model_find_node(&model, newcomer.key) && meshcore_model_find_node(&model, n.key));
    meshcore_node_t evicted = node(2, 0);
    CHECK(meshcore_model_find_node(&model, evicted.key) == NULL);
    CHECK(meshcore_model_last_signal(&model) == meshcore_model_find_node(&model, newcomer.key));
    /* History recorded out of order: reception time wins, not insertion. */
    static meshcore_model_t history; /* 600 KB since 0.9.16: not on the stack */
    meshcore_model_init(&history);
    meshcore_node_t recent = node(70, 50000), old_one = node(71, 1000);
    CHECK(meshcore_model_heard_node(&history, &recent) && meshcore_model_heard_node(&history, &old_one));
    CHECK(meshcore_model_last_signal(&history) == meshcore_model_find_node(&history, recent.key));
    meshcore_node_t wrapped = node(72, 5000), before_wrap = node(73, UINT32_MAX - 5000U);
    CHECK(meshcore_model_heard_node(&history, &wrapped) && meshcore_model_heard_node(&history, &before_wrap));
    CHECK(meshcore_model_last_signal(&history) == meshcore_model_find_node(&history, recent.key));

    /* Ring buffer keeps the newest events, newest first. */
    CHECK(meshcore_model_event_count(&model) == MESHCORE_MODEL_MAX_EVENTS);
    for (uint32_t i = 0; i < 20; ++i)
        CHECK(meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_RECEIVED, n.key, 20000U + i));
    CHECK(meshcore_model_event(&model, 0, &e) && e.time_ms == 20019 && e.type == MESHCORE_EVENT_MESSAGE_RECEIVED);
    CHECK(meshcore_model_event(&model, MESHCORE_MODEL_MAX_EVENTS - 1, &e) && e.time_ms == 20004);
    CHECK(!meshcore_model_event(&model, MESHCORE_MODEL_MAX_EVENTS, &e) && !meshcore_model_event(&model, 0, NULL));
    CHECK(!meshcore_model_push_event(&model, MESHCORE_EVENT_ADVERT, n.key, 1));
    CHECK(!meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_SENT, (const uint8_t *)"\0\0\0\0\0\0", 1));
    CHECK(meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_FAILED, NULL, 30000));

    /* Link changes are events; repeating a state is not. */
    uint32_t revision = meshcore_model_revision(&model);
    CHECK(meshcore_model_set_link(&model, MESHCORE_LINK_DISCONNECTED, 1) && meshcore_model_revision(&model) == revision);
    CHECK(meshcore_model_set_link(&model, MESHCORE_LINK_CONNECTED, 31000));
    CHECK(meshcore_model_event(&model, 0, &e) && e.type == MESHCORE_EVENT_LINK && e.link == MESHCORE_LINK_CONNECTED);
    CHECK(!meshcore_model_set_link(&model, (meshcore_link_state_t)7, 1));

    /* Freshness and windows across a clock wrap. */
    meshcore_node_t wrap = node(1, UINT32_MAX - 1000U);
    CHECK(meshcore_model_freshness(&wrap, 5000) == MESHCORE_FRESHNESS_RECENT);
    CHECK(meshcore_model_freshness(&wrap, (uint32_t)(MESHCORE_MODEL_RECENT_MS + 5000U)) == MESHCORE_FRESHNESS_IDLE);
    CHECK(meshcore_model_freshness(&wrap, (uint32_t)MESHCORE_MODEL_STALE_MS) == MESHCORE_FRESHNESS_STALE);
    CHECK(meshcore_model_freshness(NULL, 0) == MESHCORE_FRESHNESS_UNKNOWN);
    CHECK(meshcore_model_heard_within(&model, 100, 9100) == 2 && meshcore_model_heard_within(&model, 0, 9100) == 1);
}

static void test_listeners(void)
{
    meshcore_model_init(&model);
    unsigned int a = 0, b = 0;
    CHECK(meshcore_model_subscribe(&model, count_listener, &a) && meshcore_model_subscribe(&model, count_listener, &b));
    CHECK(!meshcore_model_subscribe(&model, count_listener, &a) && !meshcore_model_subscribe(&model, NULL, NULL));
    CHECK(meshcore_model_subscribe(&model, writing_listener, NULL));
    CHECK(meshcore_model_subscribe(&model, leaving_listener, NULL));
    CHECK(!meshcore_model_subscribe(&model, count_listener, &notified)); /* table full */
    notified = 0;
    CHECK(meshcore_model_set_simulated(&model, true));
    CHECK(a == 1 && b == 1 && notified == 1 && nested_refused);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED);
    CHECK(meshcore_model_set_simulated(&model, true) && a == 1); /* no change, no notification */
    meshcore_model_clear(&model); /* data cleared, listeners kept */
    CHECK(a == 2 && notified == 1 && !meshcore_model_is_simulated(&model) && meshcore_model_revision(&model) == 2);
    CHECK(meshcore_model_unsubscribe(&model, count_listener, &a) && !meshcore_model_unsubscribe(&model, count_listener, &a));
    CHECK(meshcore_model_set_self_name(&model, "Base") && a == 2 && b == 3);
}

static void run(meshcore_sim_t *sim, uint32_t ms, uint32_t step)
{
    for (uint32_t t = 0; t < ms; t += step)
        meshcore_sim_advance(sim, step < ms - t ? step : ms - t);
}

/* Events of the run only: the history loaded at start is stamped before
 * clock 0, i.e. a negative signed time with these short runs. */
static size_t count_events(const meshcore_model_t *m, meshcore_event_type_t type)
{
    size_t count = 0;
    meshcore_event_t e;
    for (size_t i = 0; meshcore_model_event(m, i, &e); ++i)
        count += e.type == type && (int32_t)e.time_ms >= 0;
    return count;
}
static void check_nodes_valid(const meshcore_model_t *m)
{
    for (size_t i = 0; i < meshcore_model_node_count(m); ++i)
        CHECK(meshcore_model_name_valid(meshcore_model_node(m, i)->name));
}

static void test_simulation(void)
{
    meshcore_sim_t sim, twin;
    meshcore_model_init(&model);
    meshcore_model_init(&other);
    CHECK(!meshcore_sim_start(NULL, &model, MESHCORE_SIM_NORMAL, 1));
    CHECK(!meshcore_sim_start(&sim, NULL, MESHCORE_SIM_NORMAL, 1));
    CHECK(!meshcore_sim_start(&sim, &model, MESHCORE_SIM_SCENARIO_COUNT, 1));
    for (int s = 0; s < MESHCORE_SIM_SCENARIO_COUNT; ++s) {
        const char *name = meshcore_sim_scenario_name((meshcore_sim_scenario_t)s);
        CHECK(name[0] != '\0' && meshcore_model_name_valid(name));
    }
    CHECK(strcmp(meshcore_sim_scenario_name(MESHCORE_SIM_SCENARIO_COUNT), "") == 0);

    /* Determinism: same seed, different step sizes, same state. */
    for (int s = 0; s < MESHCORE_SIM_SCENARIO_COUNT; ++s) {
        CHECK(meshcore_sim_start(&sim, &model, (meshcore_sim_scenario_t)s, 42));
        CHECK(meshcore_sim_start(&twin, &other, (meshcore_sim_scenario_t)s, 42));
        run(&sim, 600000, 16);
        meshcore_sim_advance(&twin, 600000);
        CHECK(meshcore_sim_clock(&sim) == 600000 && meshcore_sim_clock(&twin) == 600000);
        CHECK(model_hash(&model) == model_hash(&other));
        CHECK(meshcore_model_is_simulated(&model));
        check_nodes_valid(&model);
        uint32_t hash = model_hash(&model);
        CHECK(meshcore_sim_reset(&sim));
        meshcore_sim_advance(&sim, 600000);
        CHECK(model_hash(&model) == hash);
    }
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 42));
    CHECK(meshcore_sim_start(&twin, &other, MESHCORE_SIM_NORMAL, 43));
    meshcore_sim_advance(&sim, 600000);
    meshcore_sim_advance(&twin, 600000);
    CHECK(model_hash(&model) != model_hash(&other));

    /* A: normal traffic. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 7));
    const meshcore_radio_config_t *r = meshcore_model_radio(&model);
    CHECK(r && r->frequency_hz == 869618000UL && r->bandwidth_hz == 62500 && r->spreading_factor == 8 && r->coding_rate == 8);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED && meshcore_model_node_count(&model) == 6);
    CHECK(meshcore_model_freshness(meshcore_model_node(&model, 5), 0) == MESHCORE_FRESHNESS_STALE);
    CHECK(meshcore_model_freshness(meshcore_model_node(&model, 0), 0) == MESHCORE_FRESHNESS_RECENT);
    meshcore_sim_advance(&sim, 600000);
    CHECK(count_events(&model, MESHCORE_EVENT_MESSAGE_RECEIVED) > 0 && count_events(&model, MESHCORE_EVENT_MESSAGE_FAILED) == 0);
    CHECK(meshcore_model_heard_within(&model, 60000, meshcore_sim_clock(&sim)) > 0);

    /* B: connected, nobody heard. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_EMPTY, 7));
    meshcore_sim_advance(&sim, 600000);
    CHECK(meshcore_model_node_count(&model) == 0 && meshcore_model_radio(&model) && meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED);
    CHECK(meshcore_model_last_signal(&model) == NULL);

    /* C: full table, newcomers evict the least recent. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_BUSY, 7));
    CHECK(meshcore_model_node_count(&model) == MESHCORE_MODEL_MAX_NODES);
    meshcore_sim_advance(&sim, 600000);
    CHECK(meshcore_model_node_count(&model) == MESHCORE_MODEL_MAX_NODES);
    bool newcomer = false;
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i)
        newcomer = newcomer || (meshcore_model_node(&model, i)->key[1] | (meshcore_model_node(&model, i)->key[2] << 8)) >=
                                   (int)MESHCORE_MODEL_MAX_NODES;
    CHECK(newcomer && meshcore_model_event_count(&model) == MESHCORE_MODEL_MAX_EVENTS);

    /* D: weak signals and failures. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_DEGRADED, 7));
    meshcore_sim_advance(&sim, 900000);
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i)
        CHECK(meshcore_model_node(&model, i)->rssi_dbm <= -115 && meshcore_model_node(&model, i)->snr_tenth_db < 0);
    CHECK(count_events(&model, MESHCORE_EVENT_MESSAGE_FAILED) > 0);

    /* E: link lost at 10 s, then silence. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_DISCONNECTED, 7));
    meshcore_sim_advance(&sim, 9999);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED);
    meshcore_sim_advance(&sim, 1);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED);
    /* Only the device clock still changes: no radio event after the loss. */
    meshcore_event_t lost;
    CHECK(meshcore_model_event(&model, 0, &lost) && lost.type == MESHCORE_EVENT_LINK && lost.time_ms == 10000);
    size_t events = meshcore_model_event_count(&model);
    meshcore_sim_advance(&sim, 600000);
    meshcore_event_t latest;
    CHECK(meshcore_model_event(&model, 0, &latest) && latest.time_ms == 10000);
    CHECK(meshcore_model_event_count(&model) == events && meshcore_model_node_count(&model) == 6);
    uint32_t revision;

    /* F: sent messages time out. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_TX_FAILURE, 7));
    meshcore_sim_advance(&sim, 45000);
    meshcore_event_t e;
    bool timed_out = false;
    for (size_t i = 0; meshcore_model_event(&model, i, &e); ++i)
        timed_out = timed_out || (e.type == MESHCORE_EVENT_MESSAGE_FAILED && e.time_ms == 40000);
    CHECK(timed_out && count_events(&model, MESHCORE_EVENT_MESSAGE_SENT) == 1);

    /* G: missing fields everywhere. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_INCOMPLETE, 7));
    CHECK(meshcore_model_radio(&model) == NULL && strcmp(meshcore_model_self_name(&model), "") == 0);
    bool unnamed = false, unknown = false, silent = false;
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i) {
        const meshcore_node_t *n = meshcore_model_node(&model, i);
        unnamed = unnamed || n->name[0] == '\0';
        unknown = unknown || n->type == MESHCORE_NODE_UNKNOWN;
        silent = silent || !n->has_signal;
        CHECK(!n->has_location && !n->has_battery);
    }
    CHECK(unnamed && unknown && silent);

    /* H: reconnection, then every node heard again. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_RECONNECT, 7));
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED && meshcore_model_radio(&model) == NULL);
    CHECK(meshcore_model_heard_within(&model, (uint32_t)MESHCORE_MODEL_RECENT_MS, 0) == 0);
    meshcore_sim_advance(&sim, 3000);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTING);
    meshcore_sim_advance(&sim, 5000);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED && meshcore_model_radio(&model) != NULL);
    meshcore_sim_advance(&sim, 6 * 500);
    CHECK(meshcore_model_heard_within(&model, 5000, meshcore_sim_clock(&sim)) == 6);

    /* Pause, injection and restore. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 7));
    meshcore_sim_set_paused(&sim, true);
    revision = meshcore_model_revision(&model);
    meshcore_sim_advance(&sim, 600000);
    CHECK(meshcore_sim_paused(&sim) && meshcore_sim_clock(&sim) == 0 && meshcore_model_revision(&model) == revision);
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_MESSAGE));
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_TX_FAILURE));
    CHECK(meshcore_model_event(&model, 0, &e) && e.type == MESHCORE_EVENT_MESSAGE_FAILED);
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_ADVERT));
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_LOSS));
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_DISCONNECTED);
    CHECK(!meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_ADVERT) && !meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_MESSAGE));
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_RESTORE));
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTING);
    meshcore_sim_set_paused(&sim, false);
    meshcore_sim_advance(&sim, 2000);
    CHECK(meshcore_model_link(&model) == MESHCORE_LINK_CONNECTED);
    CHECK(!meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_RESTORE));
    CHECK(!meshcore_sim_reset(NULL) && !meshcore_sim_inject(NULL, MESHCORE_SIM_INJECT_ADVERT));

    /* Listeners survive a restart; the provider cannot run inside one. */
    unsigned int calls = 0;
    CHECK(meshcore_model_subscribe(&model, count_listener, &calls));
    CHECK(meshcore_model_subscribe(&model, writing_listener, NULL));
    nested_refused = false;
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 9));
    CHECK(calls > 0 && nested_refused);
}

static void test_device(void)
{
    meshcore_model_init(&model);
    const meshcore_device_status_t *d = meshcore_model_device(&model);
    CHECK(d && !d->has_clock && d->wifi == MESHCORE_WIFI_UNKNOWN && !d->has_battery);
    meshcore_device_status_t s;
    memset(&s, 0, sizeof(s));
    s.has_clock = true;
    s.hour = 23;
    s.minute = 59;
    s.wifi = MESHCORE_WIFI_CONNECTED;
    s.has_wifi_rssi = true;
    s.wifi_rssi_dbm = -61;
    s.has_battery = true;
    s.battery_percent = 100;
    CHECK(meshcore_model_set_device(&model, &s) && meshcore_model_revision(&model) == 1);
    CHECK(meshcore_model_set_device(&model, &s) && meshcore_model_revision(&model) == 1); /* unchanged */
    meshcore_device_status_t bad = s;
    bad.hour = 24;
    CHECK(!meshcore_model_set_device(&model, &bad));
    bad = s;
    bad.minute = 60;
    CHECK(!meshcore_model_set_device(&model, &bad));
    bad = s;
    bad.battery_percent = 101;
    CHECK(!meshcore_model_set_device(&model, &bad));
    bad = s;
    bad.wifi_rssi_dbm = 3;
    CHECK(!meshcore_model_set_device(&model, &bad));
    bad = s;
    bad.wifi = MESHCORE_WIFI_DISCONNECTED; /* no RSSI without a connection */
    CHECK(!meshcore_model_set_device(&model, &bad));
    bad = s;
    bad.wifi = (meshcore_wifi_state_t)9;
    CHECK(!meshcore_model_set_device(&model, &bad) && !meshcore_model_set_device(&model, NULL));
    CHECK(meshcore_model_revision(&model) == 1 && meshcore_model_device(&model)->hour == 23);
    /* Fields without meaning are ignored and cleared. */
    meshcore_device_status_t hidden = s;
    hidden.has_battery = false;
    hidden.battery_percent = 42;
    hidden.charging = true;
    CHECK(meshcore_model_set_device(&model, &hidden) && meshcore_model_revision(&model) == 2);
    CHECK(meshcore_model_device(&model)->battery_percent == 0 && !meshcore_model_device(&model)->charging);
    hidden.battery_percent = 7;
    CHECK(meshcore_model_set_device(&model, &hidden) && meshcore_model_revision(&model) == 2);
    /* Cable detection is shown on its own, and charging implies it. */
    meshcore_device_status_t plugged = s;
    plugged.external_power = true;
    CHECK(meshcore_model_set_device(&model, &plugged) && meshcore_model_revision(&model) == 3);
    CHECK(meshcore_model_device(&model)->external_power && !meshcore_model_device(&model)->charging);
    plugged.external_power = false;
    plugged.charging = true;
    CHECK(meshcore_model_set_device(&model, &plugged) && meshcore_model_device(&model)->external_power);
    CHECK(meshcore_model_revision(&model) == 4);

    meshcore_sim_t sim;
    CHECK(!meshcore_sim_set_wall_clock(NULL, 0));
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 3));
    d = meshcore_model_device(&model);
    CHECK(d->has_clock && d->hour == 14 && d->minute == 30 && d->wifi == MESHCORE_WIFI_CONNECTED);
    CHECK(d->has_wifi_rssi && d->wifi_rssi_dbm <= -55 && d->wifi_rssi_dbm >= -61);
    CHECK(d->has_battery && d->battery_percent == 78 && !d->charging);
    CHECK(!meshcore_sim_set_wall_clock(&sim, 24 * 60) && meshcore_sim_set_wall_clock(&sim, 23 * 60 + 58));
    CHECK(d->hour == 23 && d->minute == 58);
    meshcore_sim_advance(&sim, 59999);
    CHECK(d->minute == 58);
    meshcore_sim_advance(&sim, 1);
    CHECK(d->hour == 23 && d->minute == 59);
    meshcore_sim_advance(&sim, 60000);
    CHECK(d->hour == 0 && d->minute == 0); /* midnight wrap */
    meshcore_sim_advance(&sim, 10 * 60000);
    CHECK(d->battery_percent == 76); /* 12 min: -1 % every 6 min */
    CHECK(meshcore_sim_reset(&sim) && d->hour == 23 && d->minute == 58 && d->battery_percent == 78);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_BUSY, 3));
    CHECK(d->charging && d->external_power && d->battery_percent == 64);
    meshcore_sim_advance(&sim, 3U * 60U * 60000U);
    CHECK(d->battery_percent == 100 && !d->charging && d->external_power); /* full, still plugged */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_DEGRADED, 3) && d->battery_percent == 18);
    meshcore_sim_advance(&sim, 6U * 60U * 60000U);
    CHECK(d->battery_percent == 1);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_INCOMPLETE, 3));
    CHECK(!d->has_clock && d->wifi == MESHCORE_WIFI_UNKNOWN && !d->has_battery && !d->has_wifi_rssi);
}

static void test_activity(void)
{
    meshcore_model_init(&model);
    uint32_t t = 1;
    CHECK(!meshcore_model_now(&model, &t) && !meshcore_model_self_advert(&model, &t) && meshcore_model_unread(&model) == 0);
    CHECK(meshcore_model_set_time(&model, 5000) && meshcore_model_revision(&model) == 1);
    CHECK(meshcore_model_set_time(&model, 9999) && meshcore_model_revision(&model) == 1); /* same 10 s step */
    CHECK(meshcore_model_now(&model, &t) && t == 9999);
    CHECK(meshcore_model_set_time(&model, 10000) && meshcore_model_revision(&model) == 2);
    CHECK(!meshcore_model_now(&model, NULL));
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX] = {1};
    /* Unread messages come from conversations; bare events do not count. */
    CHECK(meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_RECEIVED, key, 10000));
    CHECK(meshcore_model_unread(&model) == 0);
    size_t dm = 9;
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", key, 0, &dm) && dm == 0);
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "un", 1, 10000));
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "deux", -1, 10000));
    CHECK(meshcore_model_unread(&model) == 2);
    uint32_t revision = meshcore_model_revision(&model);
    CHECK(meshcore_model_mark_read(&model) && meshcore_model_unread(&model) == 0 && meshcore_model_revision(&model) == revision + 1);
    CHECK(meshcore_model_mark_read(&model) && meshcore_model_revision(&model) == revision + 1);
    CHECK(meshcore_model_set_self_advert(&model, 9000) && meshcore_model_self_advert(&model, &t) && t == 9000);
    meshcore_node_t r = node(1, 9000), c = node(2, 9000), old = node(3, 1000);
    r.type = MESHCORE_NODE_REPEATER;
    old.type = MESHCORE_NODE_REPEATER;
    CHECK(meshcore_model_heard_node(&model, &r) && meshcore_model_heard_node(&model, &c) && meshcore_model_heard_node(&model, &old));
    CHECK(meshcore_model_heard_type_within(&model, MESHCORE_NODE_REPEATER, 5000, 10000) == 1);
    CHECK(meshcore_model_heard_type_within(&model, MESHCORE_NODE_REPEATER, 9000, 10000) == 2);
    CHECK(meshcore_model_heard_type_within(&model, MESHCORE_NODE_ROOM, 9000, 10000) == 0);
    unsigned int channels = 9;
    CHECK(!meshcore_model_channel_count(&model, &channels) && channels == 9);
    revision = meshcore_model_revision(&model);
    CHECK(meshcore_model_set_channel_count(&model, 3) && meshcore_model_channel_count(&model, &channels) && channels == 3);
    CHECK(meshcore_model_set_channel_count(&model, 3) && meshcore_model_revision(&model) == revision + 1);
    meshcore_model_clear(&model);
    CHECK(!meshcore_model_now(&model, &t) && !meshcore_model_self_advert(&model, &t) && meshcore_model_unread(&model) == 0);
    CHECK(!meshcore_model_channel_count(&model, &channels));

    /* Simulation: clock in the model, two unread messages, own adverts. */
    meshcore_sim_t sim;
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 4));
    CHECK(meshcore_model_now(&model, &t) && t == 0 && meshcore_model_unread(&model) == 2);
    CHECK(meshcore_model_channel_count(&model, &channels) && channels == 2);
    CHECK(meshcore_model_self_advert(&model, &t) && 0U - t == 7U * 60000U);
    meshcore_sim_advance(&sim, 8U * 60000U);
    CHECK(meshcore_model_self_advert(&model, &t) && t == 8U * 60000U);
    CHECK(meshcore_model_now(&model, &t) && t == 8U * 60000U);
    meshcore_sim_advance(&sim, 15U * 60000U);
    CHECK(meshcore_model_self_advert(&model, &t) && t == 23U * 60000U);
    CHECK(meshcore_model_unread(&model) > 2); /* messages kept arriving */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_INCOMPLETE, 4));
    CHECK(!meshcore_model_self_advert(&model, &t) && meshcore_model_unread(&model) == 0);
    CHECK(!meshcore_model_channel_count(&model, &channels)); /* scenario G: unknown */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_RECONNECT, 4));
    CHECK(!meshcore_model_self_advert(&model, &t));
    meshcore_sim_advance(&sim, 8000); /* connected at 8 s: announces itself */
    CHECK(meshcore_model_self_advert(&model, &t) && t == 8000);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_DISCONNECTED, 4));
    meshcore_sim_advance(&sim, 60U * 60000U); /* no own advert without a link */
    CHECK(meshcore_model_self_advert(&model, &t) && 0U - t == 7U * 60000U);
}

/* A listener that tries to send: nested writes must be refused. */
static bool nested_send_result = true;
static void sending_listener(const meshcore_model_t *m, void *user_data)
{
    (void)m;
    nested_send_result = meshcore_model_send_message(user_data, 0, "boucle", 0, NULL);
}

static void fill(char *text, size_t bytes, char c)
{
    memset(text, c, bytes);
    text[bytes] = '\0';
}

static void test_messages(void)
{
    meshcore_model_init(&model);
    uint8_t alpha[MESHCORE_MODEL_KEY_PREFIX] = {1, 2}, salon[MESHCORE_MODEL_KEY_PREFIX] = {3},
            zero[MESHCORE_MODEL_KEY_PREFIX] = {0};
    size_t pub = 9, dm = 9, room = 9, extra = 0;
    /* Conversations: valid names, a contact key for DM and room, no duplicates. */
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "", NULL, 0, NULL));
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "\xC3", NULL, 0, NULL));
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", NULL, 0, NULL));
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", zero, 0, NULL));
    CHECK(!meshcore_model_add_conversation(&model, (meshcore_conversation_type_t)7, "Alpha", alpha, 0, NULL));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Public", NULL, 0, &pub) && pub == 0);
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Autre", NULL, 0, NULL));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", alpha, 0, &dm) && dm == 1);
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_ROOM, "Même clé", alpha, 0, NULL));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_ROOM, "Salon", salon, 0, &room) && room == 2);
    CHECK(meshcore_model_conversation_count(&model) == 3 && meshcore_model_conversation(&model, 3) == NULL);
    CHECK(meshcore_model_conversation_count_of(&model, MESHCORE_CONVERSATION_ROOM) == 1);
    for (uint8_t ch = 1; meshcore_model_conversation_count(&model) < MESHCORE_MODEL_MAX_CONVERSATIONS; ++ch)
        CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Canal", NULL, ch, &extra));
    CHECK(!meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Canal", NULL, 200, NULL));

    /* Reception: strict UTF-8, at most 160 bytes, sender required outside DMs. */
    char text[MESHCORE_MODEL_TEXT_SIZE + 8];
    CHECK(!meshcore_model_receive_message(&model, pub, NULL, "sans auteur", 1, 1000));
    CHECK(!meshcore_model_receive_message(&model, pub, "Bravo", "", 1, 1000));
    CHECK(!meshcore_model_receive_message(&model, pub, "Bravo", "ligne\nsuivante", 1, 1000));
    CHECK(!meshcore_model_receive_message(&model, pub, "Bravo", "\xE9t\xE9", 1, 1000)); /* Latin-1 */
    CHECK(!meshcore_model_receive_message(&model, pub, "Bravo", "ok", 256, 1000));
    CHECK(!meshcore_model_receive_message(&model, 99, "Bravo", "ok", 1, 1000));
    fill(text, MESHCORE_MODEL_TEXT_MAX + 1U, 'x');
    CHECK(!meshcore_model_receive_message(&model, dm, NULL, text, 1, 1000));
    fill(text, MESHCORE_MODEL_TEXT_MAX, 'x');
    CHECK(meshcore_model_receive_message(&model, dm, "ignoré", text, 0, 1000));
    const meshcore_message_t *msg = meshcore_model_message(&model, dm, 0);
    CHECK(msg && msg->status == MESHCORE_MESSAGE_RECEIVED && msg->sender[0] == '\0' && msg->has_hops && msg->hops == 0);
    CHECK(strlen(msg->text) == MESHCORE_MODEL_TEXT_MAX);
    CHECK(meshcore_model_receive_message(&model, pub, "Bravo", "Salut à tous", -1, 2000));
    msg = meshcore_model_message(&model, pub, 0);
    CHECK(msg && strcmp(msg->sender, "Bravo") == 0 && !msg->has_hops);
    CHECK(meshcore_model_unread(&model) == 2 && meshcore_model_unread_of(&model, MESHCORE_CONVERSATION_DIRECT) == 1);
    CHECK(meshcore_model_mark_conversation_read(&model, dm) && meshcore_model_unread(&model) == 1);
    uint32_t revision = meshcore_model_revision(&model);
    CHECK(meshcore_model_mark_conversation_read(&model, dm) && meshcore_model_revision(&model) == revision);
    CHECK(!meshcore_model_mark_conversation_read(&model, 99));
    CHECK(meshcore_model_conversation(&model, pub)->activity > meshcore_model_conversation(&model, dm)->activity);

    /* Ring: the oldest message is dropped once the conversation is full. */
    uint32_t first_id = meshcore_model_message(&model, room, 0) ? 0 : 1;
    for (unsigned int i = 0; i < MESHCORE_MODEL_MAX_MESSAGES + 3U; ++i) {
        snprintf(text, sizeof(text), "post %u", i);
        CHECK(meshcore_model_receive_message(&model, room, "Charlie", text, 2, 3000 + i));
        if (i == 0)
            first_id = meshcore_model_message(&model, room, 0)->id;
    }
    CHECK(meshcore_model_conversation(&model, room)->count == MESHCORE_MODEL_MAX_MESSAGES);
    CHECK(strcmp(meshcore_model_message(&model, room, 0)->text, "post 3") == 0);
    snprintf(text, sizeof(text), "post %u", MESHCORE_MODEL_MAX_MESSAGES + 2U);
    CHECK(strcmp(meshcore_model_message(&model, room, MESHCORE_MODEL_MAX_MESSAGES - 1U)->text, text) == 0);
    CHECK(meshcore_model_message(&model, room, MESHCORE_MODEL_MAX_MESSAGES) == NULL);
    CHECK(meshcore_model_find_message(&model, first_id, NULL) == NULL); /* dropped */

    /* MeshCore limits, in bytes: 158 in a DM or room, 160 - "<name>: " in a channel. */
    CHECK(meshcore_model_text_limit(&model, dm) == 158 && meshcore_model_text_limit(&model, room) == 158);
    CHECK(meshcore_model_text_limit(&model, pub) == 158); /* no name yet: ": " only */
    CHECK(meshcore_model_set_self_name(&model, "T5 Démo")); /* 8 bytes */
    CHECK(meshcore_model_text_limit(&model, pub) == 150 && meshcore_model_text_limit(&model, 99) == 0);
    fill(text, 159, 'a');
    CHECK(!meshcore_model_send_message(&model, dm, text, 4000, NULL));
    fill(text, 151, 'a');
    CHECK(!meshcore_model_send_message(&model, pub, text, 4000, NULL));
    fill(text, 150, 'a');
    uint32_t sent_pub = 0, sent_dm = 0, id = 0;
    CHECK(meshcore_model_send_message(&model, pub, text, 4000, &sent_pub));
    /* 79 two-byte letters: 158 bytes, accepted; one more letter is too long. */
    text[0] = '\0';
    for (int i = 0; i < 79; ++i)
        strcat(text, "é");
    CHECK(meshcore_model_send_message(&model, dm, text, 4100, &sent_dm));
    strcat(text, "é");
    CHECK(!meshcore_model_send_message(&model, dm, text, 4100, NULL));
    CHECK(!meshcore_model_send_message(&model, dm, "", 4100, NULL));
    msg = meshcore_model_find_message(&model, sent_dm, &extra);
    CHECK(msg && extra == dm && msg->status == MESHCORE_MESSAGE_PENDING && msg->queued && msg->attempts == 0);

    /* The provider takes queued messages oldest first, then reports outcomes. */
    CHECK(!meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_DELIVERED, 4200)); /* not taken */
    CHECK(meshcore_model_take_outgoing(&model, &id) && id == sent_pub);
    CHECK(meshcore_model_take_outgoing(&model, &id) && id == sent_dm);
    CHECK(!meshcore_model_take_outgoing(&model, &id));
    CHECK(!meshcore_model_message_result(&model, sent_pub, MESHCORE_MESSAGE_DELIVERED, 4200)); /* no ack in channels */
    CHECK(!meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_RECEIVED, 4200));
    CHECK(meshcore_model_message_result(&model, sent_pub, MESHCORE_MESSAGE_SENT, 4200));
    CHECK(!meshcore_model_message_result(&model, sent_pub, MESHCORE_MESSAGE_FAILED, 4200)); /* final: no ack */
    CHECK(!meshcore_model_message_result(&model, sent_pub, MESHCORE_MESSAGE_SENT, 4200));
    /* A DM is transmitted first (one tick, no event yet), then times out. */
    size_t events = meshcore_model_event_count(&model);
    CHECK(meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_SENT, 4250));
    CHECK(meshcore_model_find_message(&model, sent_dm, NULL)->status == MESHCORE_MESSAGE_SENT);
    CHECK(meshcore_model_event_count(&model) == events);
    CHECK(!meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_SENT, 4260)); /* once */
    /* 0.9.14: a DM not received goes again by itself, up to
     * MESHCORE_MODEL_DM_ATTEMPTS sends, without an event in between. */
    for (unsigned int k = 1; k < MESHCORE_MODEL_DM_ATTEMPTS; ++k) {
        CHECK(meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_FAILED, 4300));
        msg = meshcore_model_find_message(&model, sent_dm, NULL);
        CHECK(msg->status == MESHCORE_MESSAGE_PENDING && msg->queued && !msg->awaiting && msg->attempts == k);
        CHECK(meshcore_model_event_count(&model) == events);
        CHECK(meshcore_model_take_outgoing(&model, &id) && id == sent_dm && msg->attempts == k + 1U);
    }
    CHECK(meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_FAILED, 4300));
    CHECK(msg->status == MESHCORE_MESSAGE_FAILED && msg->awaiting && !msg->queued);
    CHECK(!meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_DELIVERED, 4310)); /* too late */
    meshcore_event_t e;
    CHECK(meshcore_model_event(&model, 0, &e) && e.type == MESHCORE_EVENT_MESSAGE_FAILED && memcmp(e.key, alpha, 6) == 0);
    /* Its contact heard (advert): sent again, once, with all its tries. */
    uint8_t stranger[6] = {0x77, 1, 2, 3, 4, 5};
    meshcore_model_contact_heard(&model, stranger, 4400);
    CHECK(msg->status == MESHCORE_MESSAGE_FAILED && msg->awaiting);
    meshcore_model_contact_heard(&model, alpha, 4400);
    CHECK(msg->status == MESHCORE_MESSAGE_PENDING && msg->queued && !msg->awaiting && msg->attempts == 0);
    for (unsigned int k = 0; k < MESHCORE_MODEL_DM_ATTEMPTS; ++k) {
        CHECK(meshcore_model_take_outgoing(&model, &id) && id == sent_dm);
        CHECK(meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_FAILED, 4450));
    }
    CHECK(msg->status == MESHCORE_MESSAGE_FAILED && msg->awaiting);

    /* Resend: only a failed outgoing message, which is queued again. */
    CHECK(!meshcore_model_resend_message(&model, sent_pub, 5000));
    CHECK(!meshcore_model_resend_message(&model, meshcore_model_message(&model, dm, 0)->id, 5000)); /* received */
    CHECK(!meshcore_model_resend_message(&model, 0, 5000) && !meshcore_model_resend_message(&model, 999999, 5000));
    CHECK(meshcore_model_resend_message(&model, sent_dm, 5000));
    msg = meshcore_model_find_message(&model, sent_dm, NULL);
    CHECK(msg->status == MESHCORE_MESSAGE_PENDING && msg->queued && msg->time_ms == 5000 && msg->attempts == 0 &&
          !msg->awaiting); /* a full set of tries again */
    CHECK(!meshcore_model_resend_message(&model, sent_dm, 5000)); /* already pending */
    CHECK(meshcore_model_take_outgoing(&model, &id) && id == sent_dm && msg->attempts == 1);
    CHECK(meshcore_model_message_result(&model, sent_dm, MESHCORE_MESSAGE_DELIVERED, 5100));
    CHECK(msg->status == MESHCORE_MESSAGE_DELIVERED);

    /* Local time of a message, from the device clock and the provider clock. */
    uint8_t hour = 0, minute = 0;
    uint32_t days = 9;
    CHECK(!meshcore_model_message_clock(&model, msg, &hour, &minute, &days)); /* no clock yet */
    meshcore_device_status_t d;
    memset(&d, 0, sizeof(d));
    d.has_clock = true;
    d.hour = 0;
    d.minute = 10;
    CHECK(meshcore_model_set_device(&model, &d) && meshcore_model_set_time(&model, 5000U + 20U * 60000U + 59000U));
    CHECK(meshcore_model_message_clock(&model, msg, &hour, &minute, &days) && hour == 23 && minute == 50 && days == 1);
    CHECK(meshcore_model_set_time(&model, 5000U + 10U * 60000U)); /* exactly midnight: today */
    CHECK(meshcore_model_message_clock(&model, msg, &hour, &minute, &days) && hour == 0 && minute == 0 && days == 0);
    CHECK(meshcore_model_set_time(&model, 5000U + (10U + 1440U + 30U) * 60000U)); /* two midnights back */
    CHECK(meshcore_model_message_clock(&model, msg, &hour, &minute, NULL) && hour == 23 && minute == 30);
    CHECK(meshcore_model_message_clock(&model, msg, &hour, &minute, &days) && days == 2);
    CHECK(meshcore_model_set_time(&model, 1000)); /* message ahead of the clock: now */
    CHECK(meshcore_model_message_clock(&model, msg, &hour, &minute, &days) && hour == 0 && minute == 10 && days == 0);

    /* Clearing a conversation: this device only, the conversation stays. */
    size_t before = meshcore_model_conversation_count(&model);
    CHECK(meshcore_model_receive_message(&model, room, "Charlie", "à effacer", 1, 6000));
    CHECK(meshcore_model_unread_of(&model, MESHCORE_CONVERSATION_ROOM) > 0);
    CHECK(meshcore_model_clear_conversation(&model, room));
    CHECK(meshcore_model_conversation(&model, room)->count == 0 && meshcore_model_conversation(&model, room)->unread == 0);
    CHECK(meshcore_model_message(&model, room, 0) == NULL && meshcore_model_conversation_count(&model) == before);
    CHECK(strcmp(meshcore_model_conversation(&model, room)->name, "Salon") == 0);
    revision = meshcore_model_revision(&model);
    CHECK(meshcore_model_clear_conversation(&model, room) && meshcore_model_revision(&model) == revision);
    CHECK(!meshcore_model_clear_conversation(&model, 99) && !meshcore_model_clear_conversation(NULL, 0));
    CHECK(meshcore_model_receive_message(&model, room, "Charlie", "après", 1, 6100));
    CHECK(strcmp(meshcore_model_message(&model, room, 0)->text, "après") == 0);
    CHECK(meshcore_model_find_message(&model, sent_dm, NULL) != NULL); /* other conversations untouched */

    /* Writes from a listener are refused. */
    CHECK(meshcore_model_subscribe(&model, sending_listener, &model));
    CHECK(meshcore_model_mark_read(&model) && !nested_send_result);
    CHECK(meshcore_model_unsubscribe(&model, sending_listener, &model));
    CHECK(meshcore_model_unread(&model) == 0);
    meshcore_model_clear(&model);
    CHECK(meshcore_model_conversation_count(&model) == 0 && meshcore_model_find_message(&model, sent_dm, NULL) == NULL);
}

static size_t find_conversation(const meshcore_model_t *m, const char *name)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(m); ++i)
        if (strcmp(meshcore_model_conversation(m, i)->name, name) == 0)
            return i;
    return SIZE_MAX;
}

static const meshcore_message_t *last_message(const meshcore_model_t *m, size_t conversation)
{
    const meshcore_conversation_t *c = meshcore_model_conversation(m, conversation);
    return c && c->count ? meshcore_model_message(m, conversation, c->count - 1U) : NULL;
}

static void test_sim_messages(void)
{
    meshcore_sim_t sim;
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 5));
    CHECK(meshcore_model_conversation_count(&model) == 5);
    CHECK(meshcore_model_conversation_count_of(&model, MESHCORE_CONVERSATION_CHANNEL) == 2);
    CHECK(meshcore_model_conversation_count_of(&model, MESHCORE_CONVERSATION_ROOM) == 1);
    size_t alpha = find_conversation(&model, "Portable Alpha"), base = find_conversation(&model, "Base Atelier"),
           pub = find_conversation(&model, "Public");
    CHECK(alpha != SIZE_MAX && base != SIZE_MAX && pub != SIZE_MAX);
    CHECK(meshcore_model_conversation(&model, alpha)->unread == 2 && meshcore_model_unread(&model) == 2);
    CHECK(strcmp(last_message(&model, alpha)->text, "Je te préviens quand je redescends.") == 0);
    CHECK(last_message(&model, base)->status == MESHCORE_MESSAGE_FAILED);
    CHECK(meshcore_model_message(&model, pub, 1)->status == MESHCORE_MESSAGE_SENT);
    CHECK(meshcore_model_find_node(&model, meshcore_model_conversation(&model, alpha)->key) != NULL);
    /* History times follow the wall clock set after the start. */
    CHECK(meshcore_sim_set_wall_clock(&sim, 9U * 60U));
    uint8_t hour = 0, minute = 0;
    CHECK(meshcore_model_message_clock(&model, last_message(&model, alpha), &hour, &minute, NULL) && hour == 8 &&
          minute == 58);

    /* A DM is delivered after the simulated acknowledgement delay. */
    uint32_t id = 0;
    CHECK(meshcore_model_send_message(&model, alpha, "Bien reçu.", meshcore_sim_clock(&sim), &id));
    meshcore_sim_advance(&sim, 250);
    const meshcore_message_t *msg = meshcore_model_find_message(&model, id, NULL);
    CHECK(msg && msg->status == MESHCORE_MESSAGE_PENDING && !msg->queued && msg->attempts == 1);
    meshcore_sim_advance(&sim, MESHCORE_SIM_TX_MS - 250U);
    CHECK(msg->status == MESHCORE_MESSAGE_SENT); /* left the radio: one tick */
    meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS - MESHCORE_SIM_TX_MS - 1U);
    CHECK(msg->status == MESHCORE_MESSAGE_SENT);
    meshcore_sim_advance(&sim, 1);
    CHECK(msg->status == MESHCORE_MESSAGE_DELIVERED); /* acknowledged: two ticks */
    /* Lost acknowledgement: failed, then resent and delivered. */
    meshcore_sim_set_ack_loss(&sim, true);
    CHECK(meshcore_model_send_message(&model, alpha, "Tu me reçois ?", meshcore_sim_clock(&sim), &id));
    msg = meshcore_model_find_message(&model, id, NULL);
    for (unsigned int k = 1; k < MESHCORE_MODEL_DM_ATTEMPTS; ++k) { /* tried again by itself (0.9.14) */
        meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
        CHECK(msg->status != MESHCORE_MESSAGE_FAILED && msg->attempts >= k);
    }
    meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(msg->status == MESHCORE_MESSAGE_FAILED && msg->attempts == MESHCORE_MODEL_DM_ATTEMPTS);
    meshcore_sim_set_ack_loss(&sim, false);
    CHECK(meshcore_model_resend_message(&model, id, meshcore_sim_clock(&sim)));
    meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(msg->status == MESHCORE_MESSAGE_DELIVERED && msg->attempts == 1);
    /* Channels have no acknowledgement: sent, even with lost acks. */
    meshcore_sim_set_ack_loss(&sim, true);
    CHECK(meshcore_model_send_message(&model, pub, "Bonjour le canal", meshcore_sim_clock(&sim), &id));
    meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_SENT);
    /* Clearing while a DM is still on its way: the simulation gives up on it. */
    CHECK(meshcore_model_send_message(&model, alpha, "Effacé en route", meshcore_sim_clock(&sim), &id));
    meshcore_sim_advance(&sim, 250);
    CHECK(meshcore_model_clear_conversation(&model, alpha));
    meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(meshcore_model_find_message(&model, id, NULL) == NULL && sim.outgoing_count == 0);
    CHECK(meshcore_model_conversation(&model, alpha)->count == 0);
    /* The switch survives a reset. */
    CHECK(meshcore_sim_reset(&sim) && sim.ack_loss);
    meshcore_sim_set_ack_loss(&sim, false);

    /* Incoming traffic carries real texts. */
    unsigned int unread = meshcore_model_unread(&model);
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_MESSAGE) && meshcore_model_unread(&model) == unread + 1U);
    /* Without a radio module, a send fails. */
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_LOSS));
    CHECK(meshcore_model_send_message(&model, alpha, "Hors ligne", meshcore_sim_clock(&sim), &id));
    for (unsigned int k = 0; k < MESHCORE_MODEL_DM_ATTEMPTS; ++k)
        meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_FAILED);
    /* "Transmission en échec": every direct message stays unacknowledged. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_TX_FAILURE, 5));
    alpha = find_conversation(&model, "Portable Alpha");
    CHECK(alpha != SIZE_MAX && meshcore_model_unread(&model) == 0);
    CHECK(meshcore_model_send_message(&model, alpha, "Essai", meshcore_sim_clock(&sim), &id));
    for (unsigned int k = 0; k < MESHCORE_MODEL_DM_ATTEMPTS; ++k)
        meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_FAILED);
    /* Empty network: channels only; incomplete data: no conversation. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_EMPTY, 5) && meshcore_model_conversation_count(&model) == 2);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_INCOMPLETE, 5) && meshcore_model_conversation_count(&model) == 0);
    /* Determinism: same seed, same texts. */
    char first[MESHCORE_MODEL_TEXT_SIZE];
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_BUSY, 11));
    meshcore_sim_advance(&sim, 10U * 60000U);
    CHECK(meshcore_model_event_count(&model) > 0);
    size_t newest = 0;
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i)
        if (meshcore_model_conversation(&model, i)->activity > meshcore_model_conversation(&model, newest)->activity)
            newest = i;
    snprintf(first, sizeof(first), "%s", last_message(&model, newest)->text);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_BUSY, 11));
    meshcore_sim_advance(&sim, 10U * 60000U);
    CHECK(strcmp(last_message(&model, newest)->text, first) == 0);
}

static void test_actions(void)
{
    meshcore_model_init(&model);
    /* Advert: queued, taken, sent; refused while busy. */
    meshcore_advert_scope_t scope = MESHCORE_ADVERT_FLOOD;
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_IDLE && !meshcore_model_self_advert_scope(&model, &scope));
    CHECK(!meshcore_model_take_advert(&model, &scope) && !meshcore_model_advert_result(&model, true, 1));
    CHECK(!meshcore_model_request_advert(&model, (meshcore_advert_scope_t)5));
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_ZERO_HOP));
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(!meshcore_model_request_advert(&model, MESHCORE_ADVERT_FLOOD)); /* busy */
    CHECK(meshcore_model_take_advert(&model, &scope) && scope == MESHCORE_ADVERT_ZERO_HOP);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_RUNNING && !meshcore_model_take_advert(&model, &scope));
    CHECK(!meshcore_model_request_advert(&model, MESHCORE_ADVERT_FLOOD));
    CHECK(meshcore_model_advert_result(&model, true, 5000));
    uint32_t when = 0;
    CHECK(meshcore_model_self_advert(&model, &when) && when == 5000);
    CHECK(meshcore_model_self_advert_scope(&model, &scope) && scope == MESHCORE_ADVERT_ZERO_HOP);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_IDLE);
    /* A failed flood keeps the previous advert. */
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_FLOOD) && meshcore_model_take_advert(&model, &scope));
    CHECK(scope == MESHCORE_ADVERT_FLOOD && meshcore_model_advert_result(&model, false, 6000));
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(meshcore_model_self_advert(&model, &when) && when == 5000);
    CHECK(meshcore_model_self_advert_scope(&model, &scope) && scope == MESHCORE_ADVERT_ZERO_HOP);
    CHECK(meshcore_model_set_self_advert(&model, 5500)); /* the device on its own: scope unknown */
    CHECK(!meshcore_model_self_advert_scope(&model, &scope) && meshcore_model_self_advert(&model, &when) && when == 5500);
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_FLOOD)); /* allowed again after a failure */

    /* Discovery: replies only while running, bounded, updated by key. */
    uint8_t a[MESHCORE_MODEL_KEY_PREFIX] = {1}, b[MESHCORE_MODEL_KEY_PREFIX] = {2},
            zero[MESHCORE_MODEL_KEY_PREFIX] = {0};
    CHECK(!meshcore_model_discovery_reply(&model, a, "Relais", MESHCORE_NODE_REPEATER, 55, 1));
    CHECK(!meshcore_model_discovery_done(&model, NULL));
    CHECK(meshcore_model_request_discovery(&model) && !meshcore_model_request_discovery(&model));
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(!meshcore_model_discovery_reply(&model, a, "Relais", MESHCORE_NODE_REPEATER, 55, 1)); /* not taken */
    CHECK(meshcore_model_take_discovery(&model, 7000) && meshcore_model_discovery_state(&model) == MESHCORE_ACTION_RUNNING);
    CHECK(meshcore_model_discovery_reply(&model, a, "Relais", MESHCORE_NODE_REPEATER, 55, 7400));
    CHECK(meshcore_model_discovery_reply(&model, b, NULL, MESHCORE_NODE_ROOM, -32, 7700));
    CHECK(!meshcore_model_discovery_reply(&model, zero, NULL, MESHCORE_NODE_ROOM, 0, 7700));
    CHECK(!meshcore_model_discovery_reply(&model, b, "\xC3", MESHCORE_NODE_ROOM, 0, 7700));
    CHECK(!meshcore_model_discovery_reply(&model, b, NULL, (meshcore_node_type_t)9, 0, 7700));
    CHECK(!meshcore_model_discovery_reply(&model, b, NULL, MESHCORE_NODE_ROOM, 40000, 7700));
    CHECK(meshcore_model_discovery_reply(&model, a, NULL, MESHCORE_NODE_REPEATER, 61, 7900)); /* again */
    CHECK(meshcore_model_discovered_count(&model) == 2);
    const meshcore_discovered_t *d = meshcore_model_find_discovered(&model, a);
    CHECK(d && strcmp(d->name, "Relais") == 0 && d->snr_tenth_db == 61 && d->time_ms == 7900);
    CHECK(meshcore_model_discovered(&model, 1)->name[0] == '\0' && meshcore_model_discovered(&model, 2) == NULL);
    for (uint8_t i = 3; meshcore_model_discovered_count(&model) < MESHCORE_MODEL_MAX_DISCOVERED; ++i) {
        uint8_t k[MESHCORE_MODEL_KEY_PREFIX] = {i, 9};
        CHECK(meshcore_model_discovery_reply(&model, k, NULL, MESHCORE_NODE_SENSOR, 0, 8000));
    }
    uint8_t extra[MESHCORE_MODEL_KEY_PREFIX] = {0xEE};
    CHECK(!meshcore_model_discovery_reply(&model, extra, NULL, MESHCORE_NODE_SENSOR, 0, 8000)); /* full */
    /* Asked again while running (on the move): queued anew, replies forgotten. */
    CHECK(meshcore_model_request_discovery(&model) && meshcore_model_discovered_count(&model) == 0);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_QUEUED && !meshcore_model_request_discovery(&model));
    CHECK(!meshcore_model_end_discovery(&model, true, 8100)); /* the old run cannot end it */
    CHECK(meshcore_model_take_discovery(&model, 8200) && meshcore_model_discovery_reply(&model, a, NULL, MESHCORE_NODE_REPEATER, 50, 8300));
    CHECK(meshcore_model_end_discovery(&model, true, 10000) && !meshcore_model_end_discovery(&model, true, 10000));
    uint32_t started = 0;
    CHECK(meshcore_model_discovery_done(&model, &started) && started == 8200);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_IDLE);
    /* A new discovery forgets the replies; a failed one is reported. */
    CHECK(meshcore_model_request_discovery(&model) && meshcore_model_discovered_count(&model) == 0);
    CHECK(meshcore_model_take_discovery(&model, 11000) && meshcore_model_end_discovery(&model, false, 11000));
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(meshcore_model_discovery_done(&model, &started) && started == 11000); /* the earlier one completed */

    /* Simulation: an advert goes on air, a discovery collects replies. */
    meshcore_sim_t sim;
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 5));
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_IDLE && meshcore_model_discovered_count(&model) == 0);
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_FLOOD));
    meshcore_sim_advance(&sim, 100);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_RUNNING);
    meshcore_sim_advance(&sim, MESHCORE_SIM_ADVERT_MS);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_self_advert(&model, &when) && when == meshcore_sim_clock(&sim) - 100U);
    CHECK(meshcore_model_self_advert_scope(&model, &scope) && scope == MESHCORE_ADVERT_FLOOD);
    size_t expected = 0;
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i) {
        const meshcore_node_t *n = meshcore_model_node(&model, i);
        /* Repeaters and sensors answer; companions and rooms do not. */
        expected += n->has_signal && (n->type == MESHCORE_NODE_REPEATER || n->type == MESHCORE_NODE_SENSOR);
    }
    CHECK(expected > 0);
    expected += 1; /* "Relais Moulin", heard by nobody before */
    CHECK(meshcore_model_request_discovery(&model));
    meshcore_sim_advance(&sim, MESHCORE_SIM_REPLY_MS + 10U);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_RUNNING && meshcore_model_discovered_count(&model) == 1);
    const meshcore_discovered_t *first = meshcore_model_discovered(&model, 0);
    const meshcore_node_t *heard = meshcore_model_find_node(&model, first->key);
    CHECK(heard != NULL && first->name[0] != '\0');
    CHECK(heard->last_heard_ms == first->time_ms && heard->snr_tenth_db == first->snr_tenth_db); /* heard again */
    meshcore_sim_advance(&sim, MESHCORE_SIM_DISCOVERY_MS);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_discovered_count(&model) == (expected < MESHCORE_MODEL_MAX_DISCOVERED ? expected : MESHCORE_MODEL_MAX_DISCOVERED));
    /* Without a radio module, both fail. */
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_LOSS));
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_ZERO_HOP) && meshcore_model_request_discovery(&model));
    meshcore_sim_advance(&sim, MESHCORE_SIM_DISCOVERY_MS);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_FAILED);
}

static void hex_is(const uint8_t *bytes, size_t count, const char *hex)
{
    char text[129];
    for (size_t i = 0; i < count; ++i)
        snprintf(text + 2 * i, 3, "%02x", bytes[i]);
    CHECK(strcmp(text, hex) == 0);
}

static void test_channel_helpers(void)
{
    /* SHA-256: FIPS 180-4 vectors, padding over one and two blocks. */
    uint8_t digest[MESHCORE_SHA256_SIZE];
    meshcore_sha256(NULL, 0, digest);
    hex_is(digest, 32, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    meshcore_sha256("abc", 3, digest);
    hex_is(digest, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const char *two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    meshcore_sha256(two, strlen(two), digest);
    hex_is(digest, 32, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    char thousand[1000];
    memset(thousand, 'a', sizeof(thousand));
    meshcore_sha256(thousand, sizeof(thousand), digest);
    hex_is(digest, 32, "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

    /* Channel keys: public, hashtags (sha256("#name"), first 16 bytes). */
    uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE], other[MESHCORE_CHANNEL_SECRET_SIZE];
    meshcore_channel_public_secret(secret);
    hex_is(secret, 16, "8b3387e9c5cdea6ac9e5edbaa115cd72");
    CHECK(meshcore_channel_kind("Public", secret) == MESHCORE_CHANNEL_PUBLIC);
    char name[MESHCORE_MODEL_NAME_SIZE];
    CHECK(meshcore_channel_hashtag_name(" #Marmande ", name) && strcmp(name, "#marmande") == 0);
    CHECK(meshcore_channel_hashtag_name("test-47", name) && strcmp(name, "#test-47") == 0);
    CHECK(!meshcore_channel_hashtag_name("#", name) && !meshcore_channel_hashtag_name("", name));
    CHECK(!meshcore_channel_hashtag_name("#deux mots", name) && !meshcore_channel_hashtag_name("#été", name));
    CHECK(!meshcore_channel_hashtag_name("#abcdefghijklmnopqrstuvwxyz01234", name)); /* 32 bytes with '#' */
    CHECK(meshcore_channel_hashtag_name("#abcdefghijklmnopqrstuvwxyz0123", name) && strlen(name) == 31);
    CHECK(meshcore_channel_hashtag_secret("#marmande", secret));
    hex_is(secret, 16, "8e5972a548c405fddc1d39da362c0fa7");
    CHECK(meshcore_channel_hashtag_secret("#test", secret));
    hex_is(secret, 16, "9cd8fcf22a47333b591d96a2b848b73f");
    CHECK(!meshcore_channel_hashtag_secret("#Test", other) && !meshcore_channel_hashtag_secret("test", other));
    CHECK(meshcore_channel_kind("#test", secret) == MESHCORE_CHANNEL_HASHTAG);
    CHECK(meshcore_channel_kind("#autre", secret) == MESHCORE_CHANNEL_PRIVATE);
    CHECK(meshcore_channel_kind("Équipe", secret) == MESHCORE_CHANNEL_PRIVATE);

    /* Hexadecimal keys. */
    CHECK(meshcore_channel_parse_secret("8B3387E9 C5CDEA6A:C9E5EDBA A115CD72", other));
    meshcore_channel_public_secret(secret);
    CHECK(memcmp(other, secret, 16) == 0);
    CHECK(!meshcore_channel_parse_secret("8b3387e9c5cdea6ac9e5edbaa115cd7", other));   /* 31 digits */
    CHECK(!meshcore_channel_parse_secret("8b3387e9c5cdea6ac9e5edbaa115cd722", other)); /* 33 digits */
    CHECK(!meshcore_channel_parse_secret("8b3387e9c5cdea6ac9e5edbaa115cd7g", other));
    CHECK(!meshcore_channel_parse_secret("00000000000000000000000000000000", other));
    CHECK(!meshcore_channel_parse_secret(NULL, other));
    char hex[MESHCORE_CHANNEL_SECRET_HEX_SIZE];
    meshcore_channel_format_secret(secret, hex);
    CHECK(strcmp(hex, "8b3387e9c5cdea6ac9e5edbaa115cd72") == 0);
    CHECK(meshcore_channel_name_valid("Équipe secours") && !meshcore_channel_name_valid(""));
    CHECK(!meshcore_channel_name_valid("Un nom beaucoup trop long pour la radio"));

    /* Sharing links, as in docs/qr_codes.md of MeshCore. */
    char url[MESHCORE_SHARE_URL_SIZE];
    CHECK(meshcore_channel_share_url("Public", secret, url, sizeof(url)));
    CHECK(strcmp(url, "meshcore://channel/add?name=Public&secret=8b3387e9c5cdea6ac9e5edbaa115cd72") == 0);
    CHECK(meshcore_channel_share_url("Équipe secours", secret, url, sizeof(url)));
    CHECK(strcmp(url, "meshcore://channel/add?name=%C3%89quipe+secours&secret=8b3387e9c5cdea6ac9e5edbaa115cd72") == 0);
    CHECK(!meshcore_channel_share_url("Public", secret, url, 40) && url[0] == '\0'); /* too small */
    memset(other, 0, sizeof(other));
    CHECK(!meshcore_channel_share_url("Public", other, url, sizeof(url)));
    uint8_t key[MESHCORE_PUBLIC_KEY_SIZE];
    static const char example[] = "9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1";
    for (size_t i = 0; i < sizeof(key); ++i) {
        unsigned int byte = 0;
        CHECK(sscanf(example + 2 * i, "%2x", &byte) == 1);
        key[i] = (uint8_t)byte;
    }
    CHECK(meshcore_contact_share_url("Example Contact", key, MESHCORE_NODE_CHAT, url, sizeof(url)));
    CHECK(strcmp(url, "meshcore://contact/add?name=Example+Contact&public_key=9cd8fcf22a47333b591d96a2b848b73f"
                      "457b1bb1a3ea2453a885f9e5787765b1&type=1") == 0);
    CHECK(!meshcore_contact_share_url("", key, MESHCORE_NODE_CHAT, url, sizeof(url)));
    CHECK(!meshcore_contact_share_url("X", key, MESHCORE_NODE_UNKNOWN, url, sizeof(url)));
    /* Longest name, every byte escaped: still fits. */
    char wide[MESHCORE_MODEL_NAME_SIZE];
    memset(wide, 0, sizeof(wide));
    for (size_t i = 0; i + 2 < sizeof(wide); i += 2)
        memcpy(wide + i, "\xC3\xA9", 2); /* é */
    CHECK(meshcore_contact_share_url(wide, key, MESHCORE_NODE_SENSOR, url, sizeof(url)));
    CHECK(strlen(url) < MESHCORE_SHARE_URL_SIZE);

    /* Scanned links: the reverse of the sharing links. */
    meshcore_share_link_t link;
    CHECK(meshcore_share_parse(url, &link) && link.kind == MESHCORE_SHARE_CONTACT && link.type == MESHCORE_NODE_SENSOR);
    CHECK(memcmp(link.key, key, sizeof(key)) == 0 && strcmp(link.name, wide) == 0);
    CHECK(meshcore_share_parse("meshcore://contact/add?name=Example+Contact&public_key=9cd8fcf22a47333b591d96a2b848b73f"
                               "457b1bb1a3ea2453a885f9e5787765b1&type=1", &link));
    CHECK(link.kind == MESHCORE_SHARE_CONTACT && strcmp(link.name, "Example Contact") == 0 && link.type == MESHCORE_NODE_CHAT);
    CHECK(meshcore_share_parse("meshcore://contact/add?public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1"
                               "&foo=bar&name=%C3%89quipe", &link)); /* any order, unknown ignored, type 1 by default */
    CHECK(strcmp(link.name, "Équipe") == 0 && link.type == MESHCORE_NODE_CHAT);
    CHECK(meshcore_share_parse("meshcore://channel/add?name=%23marmande&secret=8e5972a548c405fddc1d39da362c0fa7", &link));
    CHECK(link.kind == MESHCORE_SHARE_CHANNEL && strcmp(link.name, "#marmande") == 0);
    CHECK(meshcore_channel_kind(link.name, link.secret) == MESHCORE_CHANNEL_HASHTAG);
    static const char *const refused[] = {
        "https://example.com", "meshcore://contact/add?name=X", "meshcore://contact/add?public_key=00",
        "meshcore://contact/add?name=X&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b",
        "meshcore://contact/add?name=X&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1&type=7",
        "meshcore://contact/add?name=%C3&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://contact/add?name=%4&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://contact/add?name=a%00b&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://channel/add?name=Public&secret=00000000000000000000000000000000",
        "meshcore://channel/add?name=Un+nom+beaucoup+trop+long+pour+la+radio&secret=8b3387e9c5cdea6ac9e5edbaa115cd72",
        "meshcore://channel/add?secret=8b3387e9c5cdea6ac9e5edbaa115cd72",
        /* 1.0.5: control characters in a name, a parameter twice */
        "meshcore://contact/add?name=a%0Ab&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://contact/add?name=a%1B%5B2Jb&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://channel/add?name=a%7Fb&secret=8b3387e9c5cdea6ac9e5edbaa115cd72",
        "meshcore://contact/add?name=X&name=Y&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://contact/add?name=X&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1"
        "&public_key=1cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        "meshcore://contact/add?name=X&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1&type=1&type=2",
        "meshcore://channel/add?name=X&secret=8b3387e9c5cdea6ac9e5edbaa115cd72&secret=8b3387e9c5cdea6ac9e5edbaa115cd73",
        "MESHCORE://contact/add?name=X&public_key=9cd8fcf22a47333b591d96a2b848b73f457b1bb1a3ea2453a885f9e5787765b1",
        " meshcore://channel/add?name=X&secret=8b3387e9c5cdea6ac9e5edbaa115cd72", "OK", "", NULL};
    for (size_t i = 0; refused[i] != NULL; ++i)
        CHECK(!meshcore_share_parse(refused[i], &link) && link.kind == MESHCORE_SHARE_NONE);
    CHECK(!meshcore_share_parse(NULL, &link) && !meshcore_share_parse("meshcore://contact/add?", NULL));

    /* Random bytes: filled, and not twice the same. */
    uint8_t r1[16] = {0}, r2[16] = {0};
    CHECK(meshcore_random_fill(r1, sizeof(r1)) && meshcore_random_fill(r2, sizeof(r2)));
    CHECK(memcmp(r1, r2, sizeof(r1)) != 0);
    CHECK(meshcore_random_fill(NULL, 0) && !meshcore_random_fill(NULL, 4));
}

static void test_autoadd_and_channels(void)
{
    meshcore_model_init(&model);
    /* Default: every type added, queued once for the provider. */
    const meshcore_autoadd_t *a = meshcore_model_autoadd(&model);
    CHECK(a && !a->manual && a->config == MESHCORE_AUTOADD_ALL_TYPES && a->max_hops == 0);
    for (int t = MESHCORE_NODE_UNKNOWN; t <= MESHCORE_NODE_SENSOR; ++t)
        CHECK(meshcore_model_autoadd_allows(&model, (meshcore_node_type_t)t, 7));
    meshcore_autoadd_t taken;
    CHECK(meshcore_model_take_autoadd(&model, &taken) && !taken.manual && !meshcore_model_take_autoadd(&model, &taken));
    /* Manual: only the selected types; hop limit applies in both modes. */
    meshcore_autoadd_t manual = {true, MESHCORE_AUTOADD_REPEATER | MESHCORE_AUTOADD_ROOM, 2};
    CHECK(meshcore_model_set_autoadd(&model, &manual) && meshcore_model_take_autoadd(&model, &taken));
    CHECK(taken.manual && taken.config == manual.config && taken.max_hops == 2);
    CHECK(meshcore_model_autoadd_allows(&model, MESHCORE_NODE_REPEATER, 1));
    CHECK(!meshcore_model_autoadd_allows(&model, MESHCORE_NODE_REPEATER, 2));
    CHECK(!meshcore_model_autoadd_allows(&model, MESHCORE_NODE_CHAT, 0));
    CHECK(!meshcore_model_autoadd_allows(&model, MESHCORE_NODE_UNKNOWN, 0));
    meshcore_autoadd_t bad = {false, 0x40, 0};
    CHECK(!meshcore_model_set_autoadd(&model, &bad));
    bad.config = 0;
    bad.max_hops = 65;
    CHECK(!meshcore_model_set_autoadd(&model, &bad) && !meshcore_model_set_autoadd(&model, NULL));

    /* Discovery: an unknown node joins the nodes, unnamed; pending when
     * auto-add refuses its type. */
    uint8_t rep[MESHCORE_MODEL_KEY_PREFIX] = {0x31, 1}, chat[MESHCORE_MODEL_KEY_PREFIX] = {0x32, 2};
    CHECK(meshcore_model_request_discovery(&model) && meshcore_model_take_discovery(&model, 100));
    CHECK(meshcore_model_discovery_reply(&model, rep, NULL, MESHCORE_NODE_REPEATER, 70, 200));
    CHECK(meshcore_model_discovery_reply(&model, chat, NULL, MESHCORE_NODE_CHAT, 20, 300));
    const meshcore_node_t *n = meshcore_model_find_node(&model, rep);
    CHECK(n && n->name[0] == '\0' && !n->pending && n->type == MESHCORE_NODE_REPEATER && n->last_heard_ms == 200);
    CHECK(n->snr_tenth_db == 70 && !n->has_signal);
    n = meshcore_model_find_node(&model, chat);
    CHECK(n && n->pending);
    CHECK(meshcore_model_node_count(&model) == 2);
    /* Its advert brings the name. */
    meshcore_node_t named;
    memset(&named, 0, sizeof(named));
    memcpy(named.key, rep, sizeof(rep));
    snprintf(named.name, sizeof(named.name), "Relais Moulin");
    named.type = MESHCORE_NODE_REPEATER;
    named.last_heard_ms = 900;
    CHECK(meshcore_model_heard_node(&model, &named));
    CHECK(strcmp(meshcore_model_find_node(&model, rep)->name, "Relais Moulin") == 0 && meshcore_model_node_count(&model) == 2);
    CHECK(meshcore_model_end_discovery(&model, true, 3100));

    /* This node's public key. */
    uint8_t zero_key[MESHCORE_MODEL_PUBLIC_KEY_SIZE] = {0}, self_key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    CHECK(meshcore_model_self_key(&model) == NULL && !meshcore_model_set_self_key(&model, zero_key));
    memset(self_key, 0xA5, sizeof(self_key));
    uint32_t revision = meshcore_model_revision(&model);
    CHECK(meshcore_model_set_self_key(&model, self_key) && meshcore_model_revision(&model) == revision + 1U);
    CHECK(meshcore_model_set_self_key(&model, self_key) && meshcore_model_revision(&model) == revision + 1U);
    CHECK(memcmp(meshcore_model_self_key(&model), self_key, sizeof(self_key)) == 0);

    /* Channels: lowest free slot, secret kept, duplicates refused. */
    uint8_t pub[16], tag[16], zero16[16] = {0};
    meshcore_channel_public_secret(pub);
    CHECK(meshcore_model_set_channel_count(&model, 1));
    size_t index = SIZE_MAX;
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Public", NULL, 0, &index));
    CHECK(meshcore_model_set_channel_secret(&model, index, pub));
    CHECK(meshcore_model_find_channel(&model, pub, &index) && index == 0);
    CHECK(!meshcore_model_request_channel(&model, "Public bis", pub)); /* already there */
    CHECK(!meshcore_model_request_channel(&model, "Vide", zero16));
    CHECK(!meshcore_model_request_channel(&model, "", pub));
    CHECK(meshcore_channel_hashtag_secret("#marmande", tag));
    CHECK(meshcore_model_request_channel(&model, "#marmande", tag));
    CHECK(meshcore_model_channel_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(!meshcore_model_request_channel(&model, "#autre", pub)); /* busy */
    char got[MESHCORE_MODEL_NAME_SIZE];
    uint8_t got_secret[16], slot = 0xFF;
    CHECK(meshcore_model_take_channel(&model, got, got_secret, &slot) && !meshcore_model_take_channel(&model, NULL, NULL, NULL));
    CHECK(strcmp(got, "#marmande") == 0 && memcmp(got_secret, tag, 16) == 0 && slot == 1);
    CHECK(meshcore_model_channel_state(&model) == MESHCORE_ACTION_RUNNING);
    size_t added = SIZE_MAX;
    CHECK(meshcore_model_channel_result(&model, true, &added) && added == 1);
    const meshcore_conversation_t *c = meshcore_model_conversation(&model, added);
    CHECK(c->type == MESHCORE_CONVERSATION_CHANNEL && c->channel == 1 && c->has_secret && memcmp(c->secret, tag, 16) == 0);
    CHECK(strcmp(c->name, "#marmande") == 0 && meshcore_model_channel_state(&model) == MESHCORE_ACTION_IDLE);
    unsigned int channels = 0;
    CHECK(meshcore_model_channel_count(&model, &channels) && channels == 2);
    CHECK(!meshcore_model_channel_result(&model, true, NULL)); /* nothing running */
    /* A failure leaves no conversation. */
    uint8_t priv[16];
    memset(priv, 0x42, sizeof(priv));
    CHECK(meshcore_model_request_channel(&model, "Privé", priv) && meshcore_model_take_channel(&model, NULL, NULL, &slot));
    CHECK(slot == 2 && meshcore_model_channel_result(&model, false, &added));
    CHECK(meshcore_model_channel_state(&model) == MESHCORE_ACTION_FAILED && meshcore_model_conversation_count(&model) == 2);
    CHECK(!meshcore_model_set_channel_secret(&model, 1, pub)); /* used by Public */
    /* Conversations full: refused. */
    for (uint8_t k = 0; meshcore_model_conversation_count(&model) < MESHCORE_MODEL_MAX_CONVERSATIONS; ++k) {
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX] = {0x70, k};
        CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Contact", key, 0, NULL));
    }
    CHECK(!meshcore_model_request_channel(&model, "Privé", priv));

    /* A contact added by hand (scanned QR). */
    meshcore_model_init(&model);
    uint8_t pk[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    for (size_t i = 0; i < sizeof(pk); ++i)
        pk[i] = (uint8_t)(0x40 + i);
    CHECK(!meshcore_model_request_contact(&model, "", pk, MESHCORE_NODE_CHAT));
    CHECK(!meshcore_model_request_contact(&model, "Delta", pk, MESHCORE_NODE_UNKNOWN));
    CHECK(!meshcore_model_request_contact(&model, "Delta", zero_key, MESHCORE_NODE_CHAT));
    CHECK(meshcore_model_set_self_key(&model, pk) && !meshcore_model_request_contact(&model, "Moi", pk, MESHCORE_NODE_CHAT));
    meshcore_model_init(&model);
    CHECK(meshcore_model_request_contact(&model, "Portable Delta", pk, MESHCORE_NODE_CHAT));
    CHECK(meshcore_model_contact_state(&model) == MESHCORE_ACTION_QUEUED && !meshcore_model_request_contact(&model, "X", pk, MESHCORE_NODE_CHAT));
    char cname[MESHCORE_MODEL_NAME_SIZE];
    uint8_t ckey[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    meshcore_node_type_t ctype = MESHCORE_NODE_UNKNOWN;
    CHECK(meshcore_model_take_contact(&model, cname, ckey, &ctype) && strcmp(cname, "Portable Delta") == 0);
    CHECK(memcmp(ckey, pk, sizeof(pk)) == 0 && ctype == MESHCORE_NODE_CHAT && !meshcore_model_take_contact(&model, NULL, NULL, NULL));
    CHECK(meshcore_model_contact_result(&model, true, 5000) && meshcore_model_contact_state(&model) == MESHCORE_ACTION_IDLE);
    n = meshcore_model_find_node(&model, pk);
    CHECK(n && strcmp(n->name, "Portable Delta") == 0 && !n->pending && n->last_heard_ms == 5000 && meshcore_model_node_count(&model) == 1);
    CHECK(meshcore_model_request_contact(&model, "Delta bis", pk, MESHCORE_NODE_ROOM) && meshcore_model_take_contact(&model, NULL, NULL, NULL));
    CHECK(meshcore_model_contact_result(&model, true, 6000) && meshcore_model_node_count(&model) == 1); /* updated */
    CHECK(strcmp(meshcore_model_find_node(&model, pk)->name, "Delta bis") == 0);
    CHECK(meshcore_model_request_contact(&model, "Echo", ckey, MESHCORE_NODE_CHAT) && meshcore_model_take_contact(&model, NULL, NULL, NULL));
    CHECK(meshcore_model_contact_result(&model, false, 7000) && meshcore_model_contact_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(!meshcore_model_contact_result(&model, true, 7000));

    /* New name of this node (Options, CMD_SET_ADVERT_NAME). */
    meshcore_model_init(&model);
    CHECK(meshcore_model_set_self_name(&model, "T5 Démo"));
    CHECK(!meshcore_model_request_name(&model, "") && !meshcore_model_request_name(&model, "T5 Démo"));
    CHECK(!meshcore_model_request_name(&model, "Un nom beaucoup trop long pour la radio"));
    CHECK(!meshcore_model_take_name(&model, NULL) && !meshcore_model_name_result(&model, true));
    CHECK(meshcore_model_request_name(&model, "Poste Marmande") && meshcore_model_name_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(!meshcore_model_request_name(&model, "Autre"));
    char nname[MESHCORE_MODEL_NAME_SIZE];
    CHECK(meshcore_model_take_name(&model, nname) && strcmp(nname, "Poste Marmande") == 0);
    CHECK(strcmp(meshcore_model_self_name(&model), "T5 Démo") == 0); /* not before the radio */
    CHECK(meshcore_model_name_result(&model, true) && strcmp(meshcore_model_self_name(&model), "Poste Marmande") == 0);
    CHECK(meshcore_model_name_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_request_name(&model, "Poste Agen") && meshcore_model_take_name(&model, NULL));
    CHECK(meshcore_model_name_result(&model, false) && meshcore_model_name_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(strcmp(meshcore_model_self_name(&model), "Poste Marmande") == 0);

    /* Deleting conversations: a channel frees its slot, a DM removes its contact. */
    meshcore_model_init(&model);
    uint8_t rk[MESHCORE_MODEL_KEY_PREFIX] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    size_t rch = 0, rdm = 0, rtag = 0;
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Public", NULL, 0, &rch));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Bravo", rk, 0, &rdm));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "#agen", NULL, 3, &rtag));
    meshcore_node_t rnode = {.type = MESHCORE_NODE_CHAT};
    memcpy(rnode.key, rk, sizeof(rk));
    snprintf(rnode.name, sizeof(rnode.name), "Bravo");
    CHECK(meshcore_model_heard_node(&model, &rnode) && meshcore_model_node_count(&model) == 1);
    CHECK(!meshcore_model_request_remove(&model, 9) && !meshcore_model_take_remove(&model, NULL, NULL, NULL));
    CHECK(meshcore_model_request_remove(&model, rtag) && !meshcore_model_request_remove(&model, rdm));
    meshcore_conversation_type_t rtype = MESHCORE_CONVERSATION_DIRECT;
    uint8_t rkey[MESHCORE_MODEL_KEY_PREFIX], rslot = 0;
    CHECK(meshcore_model_take_remove(&model, &rtype, rkey, &rslot) && rtype == MESHCORE_CONVERSATION_CHANNEL && rslot == 3);
    CHECK(meshcore_model_conversation_count(&model) == 3); /* not before the radio */
    CHECK(meshcore_model_remove_result(&model, true) && meshcore_model_conversation_count(&model) == 2);
    CHECK(strcmp(meshcore_model_conversation(&model, 0)->name, "Public") == 0 &&
          strcmp(meshcore_model_conversation(&model, 1)->name, "Bravo") == 0);
    CHECK(meshcore_model_request_remove(&model, 1) && meshcore_model_take_remove(&model, &rtype, rkey, NULL));
    CHECK(rtype == MESHCORE_CONVERSATION_DIRECT && memcmp(rkey, rk, sizeof(rk)) == 0);
    CHECK(meshcore_model_remove_result(&model, false) && meshcore_model_remove_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(meshcore_model_conversation_count(&model) == 2 && meshcore_model_node_count(&model) == 1);
    CHECK(meshcore_model_request_remove(&model, 1) && meshcore_model_take_remove(&model, NULL, NULL, NULL));
    CHECK(meshcore_model_remove_result(&model, true) && meshcore_model_conversation_count(&model) == 1);
    CHECK(meshcore_model_node_count(&model) == 0 && meshcore_model_find_node(&model, rk) == NULL);
    CHECK(!meshcore_model_remove_result(&model, true));

    /* Node sheet: status of a repeater, telemetry of a sensor; room login;
     * conversation of a contact. */
    meshcore_model_init(&model);
    meshcore_node_t nrep = {.type = MESHCORE_NODE_REPEATER, .key = {1, 2, 3, 4, 5, 6}};
    meshcore_node_t sen = {.type = MESHCORE_NODE_SENSOR, .key = {7, 7, 7, 7, 7, 7}};
    meshcore_node_t cli = {.type = MESHCORE_NODE_CHAT, .key = {9, 8, 7, 6, 5, 4}};
    meshcore_node_t roo = {.type = MESHCORE_NODE_ROOM, .key = {3, 3, 3, 3, 3, 3}};
    snprintf(nrep.name, sizeof(nrep.name), "Relais");
    snprintf(cli.name, sizeof(cli.name), "Portable Echo");
    CHECK(meshcore_model_heard_node(&model, &nrep) && meshcore_model_heard_node(&model, &sen) &&
          meshcore_model_heard_node(&model, &cli) && meshcore_model_heard_node(&model, &roo));
    CHECK(!meshcore_model_request_status(&model, cli.key) && !meshcore_model_request_status(&model, zero_key));
    CHECK(meshcore_model_request_status(&model, nrep.key) && !meshcore_model_request_status(&model, sen.key));
    uint8_t sk[MESHCORE_MODEL_KEY_PREFIX];
    meshcore_node_type_t stype = MESHCORE_NODE_UNKNOWN;
    CHECK(meshcore_model_take_status(&model, sk, &stype) && stype == MESHCORE_NODE_REPEATER && memcmp(sk, nrep.key, 6) == 0);
    meshcore_node_status_t answer = {.type = MESHCORE_NODE_REPEATER, .battery_mv = 4087, .uptime_s = 90061};
    CHECK(meshcore_model_status_result(&model, &answer, 1234) && meshcore_model_status_state(&model) == MESHCORE_ACTION_IDLE);
    const meshcore_node_status_t *ngot = meshcore_model_node_status(&model, nrep.key);
    CHECK(ngot && ngot->battery_mv == 4087 && ngot->received_ms == 1234 && memcmp(ngot->key, nrep.key, 6) == 0);
    CHECK(meshcore_model_node_status(&model, sen.key) == NULL);
    CHECK(meshcore_model_request_status(&model, sen.key) && meshcore_model_take_status(&model, NULL, NULL));
    CHECK(meshcore_model_status_result(&model, NULL, 2000) && meshcore_model_status_state(&model) == MESHCORE_ACTION_FAILED);
    CHECK(meshcore_model_node_status(&model, nrep.key) != NULL); /* the last answer stays */
    size_t dm_conv = 99, room_conv = 99, again = 0;
    CHECK(!meshcore_model_contact_conversation(&model, &nrep, &again));
    CHECK(meshcore_model_contact_conversation(&model, &cli, &dm_conv) && meshcore_model_conversation_count(&model) == 1);
    CHECK(meshcore_model_conversation(&model, dm_conv)->type == MESHCORE_CONVERSATION_DIRECT);
    CHECK(strcmp(meshcore_model_conversation(&model, dm_conv)->name, "Portable Echo") == 0);
    CHECK(meshcore_model_contact_conversation(&model, &cli, &again) && again == dm_conv); /* found, not added */
    CHECK(meshcore_model_contact_conversation(&model, &roo, &room_conv));
    CHECK(strcmp(meshcore_model_conversation(&model, room_conv)->name, "Room 030303") == 0); /* unnamed */
    CHECK(!meshcore_model_conversation(&model, room_conv)->logged_in);
    CHECK(!meshcore_model_request_login(&model, dm_conv, "") && !meshcore_model_request_login(&model, room_conv, NULL));
    CHECK(!meshcore_model_request_login(&model, room_conv, "seize caracteres"));
    CHECK(meshcore_model_request_login(&model, room_conv, "atelier"));
    char pw[MESHCORE_MODEL_PASSWORD_SIZE];
    uint8_t lk[MESHCORE_MODEL_KEY_PREFIX];
    CHECK(meshcore_model_take_login(&model, lk, pw) && strcmp(pw, "atelier") == 0 && memcmp(lk, roo.key, 6) == 0);
    CHECK(model.login_password[0] == '\0'); /* not kept once sent */
    CHECK(meshcore_model_login_result(&model, false) && !meshcore_model_conversation(&model, room_conv)->logged_in);
    CHECK(meshcore_model_request_login(&model, room_conv, "") && meshcore_model_take_login(&model, NULL, NULL));
    CHECK(meshcore_model_login_result(&model, true) && meshcore_model_conversation(&model, room_conv)->logged_in);
    CHECK(meshcore_model_set_logged_in(&model, room_conv, false) && !meshcore_model_set_logged_in(&model, dm_conv, true));

    /* Simulation: own key, channel keys, a channel added, the unknown
     * repeater found by Discover then named by its advert. */
    meshcore_sim_t sim;
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 9));
    CHECK(meshcore_model_self_key(&model) != NULL);
    meshcore_channel_public_secret(pub);
    CHECK(meshcore_model_find_channel(&model, pub, &index) && strcmp(meshcore_model_conversation(&model, index)->name, "Public") == 0);
    CHECK(meshcore_model_conversation(&model, 1)->has_secret);
    CHECK(meshcore_model_request_channel(&model, "#marmande", tag));
    meshcore_sim_advance(&sim, 10);
    CHECK(meshcore_model_channel_state(&model) == MESHCORE_ACTION_RUNNING);
    meshcore_sim_advance(&sim, MESHCORE_SIM_CHANNEL_MS);
    CHECK(meshcore_model_channel_state(&model) == MESHCORE_ACTION_IDLE && meshcore_model_find_channel(&model, tag, &index));
    CHECK(meshcore_model_conversation(&model, index)->channel == 2);
    size_t before = meshcore_model_node_count(&model);
    CHECK(meshcore_model_request_discovery(&model));
    meshcore_sim_advance(&sim, MESHCORE_SIM_DISCOVERY_MS + 100U);
    CHECK(meshcore_model_discovery_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_node_count(&model) == before + 1U);
    const meshcore_node_t *moulin = NULL;
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i)
        if (meshcore_model_node(&model, i)->name[0] == '\0')
            moulin = meshcore_model_node(&model, i);
    CHECK(moulin && moulin->type == MESHCORE_NODE_REPEATER && !moulin->pending);
    CHECK(meshcore_model_find_discovered(&model, moulin->key) != NULL);
    uint8_t moulin_key[MESHCORE_MODEL_KEY_PREFIX];
    memcpy(moulin_key, moulin->key, sizeof(moulin_key));
    meshcore_sim_advance(&sim, MESHCORE_SIM_STRANGER_ADVERT_MS);
    CHECK(strcmp(meshcore_model_find_node(&model, moulin_key)->name, "Relais Moulin") == 0);
    /* A new node name, stored by the radio. */
    CHECK(meshcore_model_request_name(&model, "Poste Marmande"));
    meshcore_sim_advance(&sim, MESHCORE_SIM_NAME_MS + 10U);
    CHECK(meshcore_model_name_state(&model) == MESHCORE_ACTION_IDLE && strcmp(meshcore_model_self_name(&model), "Poste Marmande") == 0);
    /* A repeater answers its status, a sensor its measures; seeded rooms
     * are logged in. */
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i) {
        const meshcore_node_t *nd = meshcore_model_node(&model, i);
        if (nd->type != MESHCORE_NODE_REPEATER && nd->type != MESHCORE_NODE_SENSOR)
            continue;
        uint8_t k6[MESHCORE_MODEL_KEY_PREFIX];
        memcpy(k6, nd->key, sizeof(k6));
        meshcore_node_type_t t = nd->type;
        CHECK(meshcore_model_request_status(&model, k6));
        meshcore_sim_advance(&sim, MESHCORE_SIM_STATUS_MS + 10U);
        const meshcore_node_status_t *a2 = meshcore_model_node_status(&model, k6);
        CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_IDLE && a2 != NULL && a2->type == t);
        CHECK(t == MESHCORE_NODE_SENSOR ? a2->has_temperature : a2->battery_mv > 3000);
    }
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i)
        if (meshcore_model_conversation(&model, i)->type == MESHCORE_CONVERSATION_ROOM)
            CHECK(meshcore_model_conversation(&model, i)->logged_in);
    /* A channel deleted, stored by the radio. */
    size_t count_before = meshcore_model_conversation_count(&model);
    CHECK(meshcore_model_request_remove(&model, count_before - 1U));
    meshcore_sim_advance(&sim, MESHCORE_SIM_REMOVE_MS + 10U);
    CHECK(meshcore_model_remove_state(&model) == MESHCORE_ACTION_IDLE && meshcore_model_conversation_count(&model) == count_before - 1U);
    /* Without the radio module, a channel fails. */
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_LOSS));
    memset(priv, 0x43, sizeof(priv));
    CHECK(meshcore_model_request_channel(&model, "Privé", priv));
    meshcore_sim_advance(&sim, MESHCORE_SIM_CHANNEL_MS + 10U);
    CHECK(meshcore_model_channel_state(&model) == MESHCORE_ACTION_FAILED && !meshcore_model_find_channel(&model, priv, NULL));
    /* Status and login without the radio module fail. */
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i)
        if (meshcore_model_node(&model, i)->type == MESHCORE_NODE_REPEATER) {
            CHECK(meshcore_model_request_status(&model, meshcore_model_node(&model, i)->key));
            break;
        }
    meshcore_sim_advance(&sim, MESHCORE_SIM_STATUS_MS + 10U);
    CHECK(meshcore_model_status_state(&model) == MESHCORE_ACTION_FAILED);
    /* Deleting without the radio module fails: the conversation stays. */
    size_t before_remove = meshcore_model_conversation_count(&model);
    CHECK(meshcore_model_request_remove(&model, 0));
    meshcore_sim_advance(&sim, MESHCORE_SIM_REMOVE_MS + 10U);
    CHECK(meshcore_model_remove_state(&model) == MESHCORE_ACTION_FAILED && meshcore_model_conversation_count(&model) == before_remove);
    /* A new name without the radio module fails too. */
    CHECK(meshcore_model_request_name(&model, "Poste Delta"));
    meshcore_sim_advance(&sim, MESHCORE_SIM_NAME_MS + 10U);
    CHECK(meshcore_model_name_state(&model) == MESHCORE_ACTION_FAILED && strcmp(meshcore_model_self_name(&model), "Poste Delta") != 0);
    /* A scanned contact without the radio module fails too. */
    CHECK(meshcore_model_request_contact(&model, "Portable Delta", pk, MESHCORE_NODE_CHAT));
    meshcore_sim_advance(&sim, MESHCORE_SIM_CONTACT_MS + 10U);
    CHECK(meshcore_model_contact_state(&model) == MESHCORE_ACTION_FAILED);
    /* Manual auto-add, nothing selected: a new node stays pending. */
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 9));
    meshcore_autoadd_t none = {true, 0, 0};
    CHECK(meshcore_model_set_autoadd(&model, &none));
    meshcore_sim_advance(&sim, 10);
    CHECK(!meshcore_model_take_autoadd(&model, NULL)); /* taken by the provider */
    CHECK(meshcore_model_request_discovery(&model));
    meshcore_sim_advance(&sim, MESHCORE_SIM_DISCOVERY_MS + MESHCORE_SIM_STRANGER_ADVERT_MS + 100U);
    for (size_t i = 0; i < meshcore_model_node_count(&model); ++i)
        if (strcmp(meshcore_model_node(&model, i)->name, "Relais Moulin") == 0)
            moulin = meshcore_model_node(&model, i);
    CHECK(moulin && moulin->pending);
}

/* 0.6.9: relays of a channel message heard by the radio, "non relayé" after
 * the wait, resend of an unrelayed channel message, deletion of one message
 * anywhere in the ring. */
static void test_relays_and_delete(void)
{
    meshcore_model_init(&model);
    size_t pub = 0, dm = 0;
    uint8_t alpha[MESHCORE_MODEL_KEY_PREFIX] = {1, 2};
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Public", NULL, 0, &pub));
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_DIRECT, "Alpha", alpha, 0, &dm));
    CHECK(meshcore_model_set_time(&model, 1000));
    uint32_t id = 0, other = 0;
    CHECK(meshcore_model_send_message(&model, pub, "Bonjour le réseau", 1000, &id));
    CHECK(meshcore_model_take_outgoing(&model, &other) && other == id);
    /* Only outgoing channel messages are tracked. */
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "salut", 0, 1000));
    CHECK(!meshcore_model_relay_tracking(&model, meshcore_model_message(&model, dm, 0)->id));
    CHECK(!meshcore_model_relay_heard(&model, id, (const uint8_t *)"\xA1", 1, 1, 8)); /* not tracked yet */
    CHECK(meshcore_model_relay_tracking(&model, id));
    CHECK(meshcore_model_message_result(&model, id, MESHCORE_MESSAGE_SENT, 1500));
    const meshcore_message_t *msg = meshcore_model_find_message(&model, id, NULL);
    CHECK(msg->relays_tracked && msg->relays == 0 && !msg->unrelayed);
    /* Within the wait: not yet "non relayé". */
    CHECK(meshcore_model_set_time(&model, 1000 + MESHCORE_MODEL_RELAY_WAIT_MS - 1));
    CHECK(!msg->unrelayed);
    /* Two relays on one path, one on another: 3 heard, 2 paths kept. */
    const uint8_t p1[] = {0xA1}, p2[] = {0xA1, 0xB2};
    uint32_t rev = meshcore_model_revision(&model);
    CHECK(meshcore_model_relay_heard(&model, id, p1, 1, 1, 26));
    CHECK(meshcore_model_relay_heard(&model, id, p1, 1, 1, 20));
    CHECK(meshcore_model_relay_heard(&model, id, p2, 1, 2, -6));
    CHECK(meshcore_model_revision(&model) != rev);
    CHECK(msg->relays == 3 && msg->relay_paths == 2 && msg->paths[0].hash_count == 1 && msg->paths[0].hashes[0] == 0xA1);
    CHECK(msg->paths[0].snr_quarter_db == 26 && msg->paths[1].hash_count == 2 && msg->paths[1].hashes[1] == 0xB2);
    CHECK(meshcore_model_set_time(&model, 1000 + 5 * MESHCORE_MODEL_RELAY_WAIT_MS) && !msg->unrelayed);
    /* A long path is cut to what is kept; bad arguments refused. */
    uint8_t longp[30];
    for (unsigned int i = 0; i < sizeof(longp); ++i)
        longp[i] = (uint8_t)i;
    CHECK(meshcore_model_relay_heard(&model, id, longp, 2, 15, 0));
    CHECK(msg->relay_paths == 3 && msg->paths[2].hash_size == 2 && msg->paths[2].hash_count == 6);
    CHECK(meshcore_model_relay_heard(&model, id, p2, 1, 2, 0) && msg->relay_paths == 3 && msg->relays == 5);
    CHECK(!meshcore_model_relay_heard(&model, id, p1, 0, 1, 0) && !meshcore_model_relay_heard(&model, id, p1, 4, 1, 0));
    CHECK(!meshcore_model_relay_heard(&model, id, NULL, 1, 1, 0) && !meshcore_model_relay_heard(&model, 999, p1, 1, 1, 0));
    /* A relay never heard: "non relayé" once the wait is over, then resent. */
    uint32_t lonely = 0;
    CHECK(meshcore_model_send_message(&model, pub, "Personne ?", 200000, &lonely));
    CHECK(meshcore_model_take_outgoing(&model, &other) && other == lonely);
    CHECK(meshcore_model_relay_tracking(&model, lonely));
    CHECK(meshcore_model_message_result(&model, lonely, MESHCORE_MESSAGE_SENT, 200100));
    CHECK(!meshcore_model_resend_message(&model, lonely, 200200)); /* not yet */
    rev = meshcore_model_revision(&model);
    CHECK(meshcore_model_set_time(&model, 200000 + MESHCORE_MODEL_RELAY_WAIT_MS + 1)); /* same 10 s step */
    msg = meshcore_model_find_message(&model, lonely, NULL);
    CHECK(msg->unrelayed && meshcore_model_revision(&model) != rev);
    CHECK(meshcore_model_resend_message(&model, lonely, 240000));
    CHECK(msg->status == MESHCORE_MESSAGE_PENDING && msg->queued && !msg->unrelayed);
    /* An untracked channel message (no key) never turns "non relayé". */
    uint32_t untracked = 0;
    CHECK(meshcore_model_send_message(&model, pub, "Sans clé", 300000, &untracked));
    CHECK(meshcore_model_take_outgoing(&model, &other) && other == lonely); /* the resend first */
    CHECK(meshcore_model_take_outgoing(&model, &other) && other == untracked);
    CHECK(meshcore_model_message_result(&model, untracked, MESHCORE_MESSAGE_SENT, 300100));
    CHECK(meshcore_model_set_time(&model, 300000 + 10 * MESHCORE_MODEL_RELAY_WAIT_MS));
    CHECK(!meshcore_model_find_message(&model, untracked, NULL)->unrelayed);

    /* Deletion: one message in the middle of a ring that wrapped. */
    char text[32];
    for (unsigned int i = 0; i < MESHCORE_MODEL_MAX_MESSAGES + 5U; ++i) {
        snprintf(text, sizeof(text), "m%u", i);
        CHECK(meshcore_model_receive_message(&model, dm, NULL, text, 0, 1000 + i));
    }
    const meshcore_conversation_t *c = meshcore_model_conversation(&model, dm);
    CHECK(c->count == MESHCORE_MODEL_MAX_MESSAGES);
    uint32_t gone = meshcore_model_message(&model, dm, 7)->id;
    char after[MESHCORE_MODEL_TEXT_SIZE];
    snprintf(after, sizeof(after), "%s", meshcore_model_message(&model, dm, 8)->text);
    rev = meshcore_model_revision(&model);
    CHECK(meshcore_model_delete_message(&model, gone));
    CHECK(meshcore_model_revision(&model) != rev && c->count == MESHCORE_MODEL_MAX_MESSAGES - 1U);
    CHECK(meshcore_model_find_message(&model, gone, NULL) == NULL);
    CHECK(strcmp(meshcore_model_message(&model, dm, 7)->text, after) == 0);
    snprintf(text, sizeof(text), "m%u", MESHCORE_MODEL_MAX_MESSAGES + 4U); /* the newest */
    CHECK(strcmp(meshcore_model_message(&model, dm, c->count - 1U)->text, text) == 0);
    CHECK(!meshcore_model_delete_message(&model, gone) && !meshcore_model_delete_message(&model, 0));
    /* A new message after a deletion still lands at the end. */
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "dernier", 0, 9000));
    CHECK(strcmp(meshcore_model_message(&model, dm, c->count - 1U)->text, "dernier") == 0);
    /* Down to none, then one again. */
    while (c->count > 0)
        CHECK(meshcore_model_delete_message(&model, meshcore_model_message(&model, dm, 0)->id));
    CHECK(meshcore_model_receive_message(&model, dm, NULL, "seul", 0, 9100) && c->count == 1);
    CHECK(strcmp(meshcore_model_message(&model, dm, 0)->text, "seul") == 0);
}

/* 0.9.44: what the radio says of a received message, and its copies. */
static void test_reception(void)
{
    static meshcore_model_t model;
    meshcore_model_init(&model);
    size_t ch = 0;
    CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_CHANNEL, "Public", NULL, 0, &ch));
    meshcore_reception_t rx = {.has_snr = true, .snr_quarter_db = -9, .direct_route = false, .sent_epoch = 1797000000U};
    uint32_t id = 0, out = 0;
    CHECK(meshcore_model_receive_message_with(&model, ch, "Bob", "Salut", 2, &rx, 100, &id) && id != 0);
    const meshcore_message_t *m = meshcore_model_find_message(&model, id, NULL);
    CHECK(m->has_snr && m->snr_quarter_db == -9 && m->sent_epoch == 1797000000U && m->hops == 2);
    CHECK(m->relays == 0 && !m->has_rssi && m->packet_hash == 0);
    static const uint8_t a[4] = {0xA1, 0xB2, 0xC3, 0xD4}, b[2] = {0xA1, 0xB2};
    CHECK(meshcore_model_message_copy(&model, id, 77, a, 2, 2, 12, -88));
    CHECK(meshcore_model_message_copy(&model, id, 78, a, 2, 2, 4, -95)); /* same way: counted only */
    CHECK(meshcore_model_message_copy(&model, id, 77, b, 1, 2, 0, -99));
    CHECK(meshcore_model_message_copy(&model, id, 77, NULL, 1, 0, 0, -60)); /* heard straight */
    m = meshcore_model_find_message(&model, id, NULL);
    CHECK(m->relays == 4 && m->relay_paths == 2 && m->packet_hash == 77 && m->has_rssi && m->rssi == -88);
    CHECK(m->paths[0].hash_size == 2 && m->paths[0].hash_count == 2 && m->paths[1].hash_size == 1);
    CHECK(!meshcore_model_message_copy(&model, id, 77, a, 4, 1, 0, 0)); /* bad identifier size */
    CHECK(!meshcore_model_message_copy(&model, id, 77, NULL, 1, 1, 0, 0));
    CHECK(!meshcore_model_message_copy(&model, 999, 77, a, 1, 1, 0, 0));
    CHECK(meshcore_model_send_message(&model, ch, "Coucou", 200, &out));
    CHECK(!meshcore_model_message_copy(&model, out, 77, a, 1, 1, 0, 0)); /* outgoing: its relays instead */
    /* Without details, as before. */
    CHECK(meshcore_model_receive_message(&model, ch, "Eve", "Hop", -1, 300));
    m = meshcore_model_message(&model, ch, meshcore_model_conversation(&model, ch)->count - 1U);
    CHECK(!m->has_snr && m->sent_epoch == 0 && !m->has_hops);
}

int main(void)
{
    test_reception();
    test_relays_and_delete();
    test_validation();
    test_nodes_and_events();
    test_listeners();
    test_simulation();
    test_device();
    test_activity();
    test_messages();
    test_sim_messages();
    test_actions();
    test_channel_helpers();
    test_autoadd_and_channels();
    puts("Model: validation, bounds, events, listeners, device status and scenarios A-H passed");
    return EXIT_SUCCESS;
}
