/* 1.2.1: antenna pointing over the model: one trace at a time, a pause
 * between measures, both SNR read, the best kept, the RSSI of the answer,
 * failures, the level of the beep, the history ring, stop. */
#include "app/meshcore_pointing.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x);                                 \
            exit(EXIT_FAILURE);                                                                                   \
        }                                                                                                         \
    } while (0)

static meshcore_model_t model;
static meshcore_pointing_t p;

/* The radio's side: the trace comes back with these SNR (quarter dB). */
static void answer(int up, int down)
{
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    CHECK(meshcore_model_take_trace(&model, key));
    meshcore_trace_t t;
    memset(&t, 0, sizeof(t));
    t.hash_size = 1;
    t.hops = 1;
    t.hashes[0][0] = key[0];
    t.snr_quarter_db[0] = (int8_t)up;
    t.snr_quarter_db[1] = (int8_t)down;
    CHECK(meshcore_model_trace_result(&model, &t, MESHCORE_TRACE_FAIL_NONE, 0));
}

int main(void)
{
    meshcore_model_init(&model);
    meshcore_node_t relay;
    memset(&relay, 0, sizeof(relay));
    relay.type = MESHCORE_NODE_REPEATER;
    relay.key[0] = 0xF5, relay.key[1] = 0x94, relay.key[2] = 0x60;
    snprintf(relay.name, sizeof(relay.name), "Goja");
    CHECK(meshcore_model_heard_node(&model, &relay));
    CHECK(meshcore_model_set_link(&model, MESHCORE_LINK_CONNECTED, 0));

    /* Levels: the weaker direction decides. */
    CHECK(meshcore_pointing_level(40, -31) == 0 && meshcore_pointing_level(-11, 40) == 1 &&
          meshcore_pointing_level(0, 9) == 2 && meshcore_pointing_level(29, 40) == 3 && meshcore_pointing_level(30, 30) == 4);

    uint32_t now = 1000;
    meshcore_pointing_start(&p, relay.key, now);
    CHECK(p.running && p.count == 0 && meshcore_pointing_last(&p) == NULL);
    CHECK(!meshcore_pointing_step(&p, &model, now) && p.waiting && p.sent == 1);
    CHECK(meshcore_model_trace_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(!meshcore_pointing_step(&p, &model, now + 100)); /* still on its way */
    answer(38, 45);                                         /* 9.5 dB / 11.25 dB */
    CHECK(meshcore_pointing_step(&p, &model, now + 1500));
    const meshcore_pointing_sample_t *s = meshcore_pointing_last(&p);
    CHECK(s != NULL && s->ok && s->up_q == 38 && s->down_q == 45 && !s->has_rssi && p.answered == 1);
    CHECK(p.has_best && p.best_up_q == 38 && p.best_down_q == 45);
    /* The survey read after the answer gives its RSSI. */
    CHECK(p.rssi_asked && meshcore_model_take_radio_stats(&model));
    meshcore_radio_stats_t st;
    memset(&st, 0, sizeof(st));
    st.noise_floor_dbm = -112;
    st.last_rssi_dbm = -78;
    CHECK(meshcore_model_radio_stats_result(&model, &st));
    CHECK(!meshcore_pointing_step(&p, &model, now + 1600));
    s = meshcore_pointing_last(&p);
    CHECK(s->has_rssi && s->rssi_dbm == -78 && !p.rssi_asked);
    /* A pause before the next measure. */
    CHECK(!meshcore_pointing_step(&p, &model, now + 1500 + MESHCORE_POINTING_PAUSE_MS - 1) && !p.waiting);
    CHECK(!meshcore_pointing_step(&p, &model, now + 1500 + MESHCORE_POINTING_PAUSE_MS) && p.waiting && p.sent == 2);
    /* A weaker answer: the best stays. */
    answer(10, 20);
    CHECK(meshcore_pointing_step(&p, &model, now + 6000));
    CHECK(p.best_up_q == 38 && p.best_down_q == 45 && p.count == 2);
    /* No answer: a failed sample, nothing best. */
    now += 10000;
    CHECK(!meshcore_pointing_step(&p, &model, now) && p.waiting);
    CHECK(meshcore_model_take_trace(&model, NULL));
    CHECK(meshcore_model_trace_result(&model, NULL, MESHCORE_TRACE_FAIL_NO_ANSWER, 0));
    CHECK(meshcore_pointing_step(&p, &model, now + 100));
    s = meshcore_pointing_last(&p);
    CHECK(!s->ok && s->failure == MESHCORE_TRACE_FAIL_NO_ANSWER && p.answered == 2 && p.best_up_q == 38);
    /* Another trace running (a node sheet): waits, tries again. */
    now += 10000;
    meshcore_node_t other = relay;
    other.key[0] = 0x11;
    CHECK(meshcore_model_heard_node(&model, &other));
    CHECK(meshcore_model_request_trace(&model, other.key));
    CHECK(!meshcore_pointing_step(&p, &model, now) && !p.waiting && p.next_ms == now + 500U);
    CHECK(meshcore_model_take_trace(&model, NULL) && meshcore_model_trace_result(&model, NULL, MESHCORE_TRACE_FAIL_NO_ANSWER, 0));
    CHECK(!meshcore_pointing_step(&p, &model, now + 500) && p.waiting);
    answer(30, 30);
    CHECK(meshcore_pointing_step(&p, &model, now + 900));
    /* The ring keeps the last MESHCORE_POINTING_SAMPLES. */
    for (unsigned int i = 0; i < MESHCORE_POINTING_SAMPLES + 5U; ++i) {
        now += 10000;
        CHECK(!meshcore_pointing_step(&p, &model, now) && p.waiting);
        answer((int)i % 40, 20);
        CHECK(meshcore_pointing_step(&p, &model, now + 100));
    }
    CHECK(p.count == MESHCORE_POINTING_SAMPLES && meshcore_pointing_last(&p)->up_q == (int8_t)((MESHCORE_POINTING_SAMPLES + 4U) % 40U));
    /* Stopped: nothing more asked; one on its way is still taken. */
    now += 10000;
    CHECK(!meshcore_pointing_step(&p, &model, now) && p.waiting);
    meshcore_pointing_stop(&p);
    answer(4, 4);
    CHECK(meshcore_pointing_step(&p, &model, now + 100));
    CHECK(!meshcore_pointing_step(&p, &model, now + 100000) && !p.waiting);
    /* No radio: nothing asked. */
    meshcore_pointing_start(&p, relay.key, now);
    CHECK(meshcore_model_set_link(&model, MESHCORE_LINK_DISCONNECTED, 0));
    CHECK(!meshcore_pointing_step(&p, &model, now + 200000) && !p.waiting && p.sent == 0);
    puts("meshcore_pointing: ok");
    return 0;
}
