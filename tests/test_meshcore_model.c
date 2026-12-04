/* Data model and deterministic simulation: plain C, no LVGL. */
#include "app/meshcore_model.h"
#include "app/meshcore_sim.h"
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
static meshcore_node_t node(uint8_t id, uint32_t heard)
{
    meshcore_node_t n;
    memset(&n, 0, sizeof(n));
    n.key[0] = 0x10;
    n.key[1] = id;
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
    for (uint8_t i = 2; i <= MESHCORE_MODEL_MAX_NODES; ++i) {
        meshcore_node_t more = node(i, 3000U + i);
        CHECK(meshcore_model_heard_node(&model, &more));
    }
    CHECK(meshcore_model_node_count(&model) == MESHCORE_MODEL_MAX_NODES);
    n.last_heard_ms = 9000;
    CHECK(meshcore_model_heard_node(&model, &n)); /* node 1 is recent again */
    meshcore_node_t newcomer = node(200, 9100);
    CHECK(meshcore_model_heard_node(&model, &newcomer));
    CHECK(meshcore_model_node_count(&model) == MESHCORE_MODEL_MAX_NODES);
    CHECK(meshcore_model_find_node(&model, newcomer.key) && meshcore_model_find_node(&model, n.key));
    meshcore_node_t evicted = node(2, 0);
    CHECK(meshcore_model_find_node(&model, evicted.key) == NULL);
    CHECK(meshcore_model_last_signal(&model) == meshcore_model_find_node(&model, newcomer.key));
    /* History recorded out of order: reception time wins, not insertion. */
    meshcore_model_t history;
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

static size_t count_events(const meshcore_model_t *m, meshcore_event_type_t type)
{
    size_t count = 0;
    meshcore_event_t e;
    for (size_t i = 0; meshcore_model_event(m, i, &e); ++i)
        count += e.type == type;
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
        newcomer = newcomer || meshcore_model_node(&model, i)->key[1] >= MESHCORE_MODEL_MAX_NODES;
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
    CHECK(meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_RECEIVED, key, 10000));
    CHECK(meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_SENT, key, 10000));
    CHECK(meshcore_model_push_event(&model, MESHCORE_EVENT_MESSAGE_RECEIVED, NULL, 10000));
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

int main(void)
{
    test_validation();
    test_nodes_and_events();
    test_listeners();
    test_simulation();
    test_device();
    test_activity();
    puts("Model: validation, bounds, events, listeners, device status and scenarios A-H passed");
    return EXIT_SUCCESS;
}
