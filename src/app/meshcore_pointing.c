#include "meshcore_pointing.h"
#include <string.h>

static bool due(uint32_t now, uint32_t at) { return (int32_t)(now - at) >= 0; }

void meshcore_pointing_start(meshcore_pointing_t *p, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX], uint32_t now_ms)
{
    if (p == NULL || key == NULL)
        return;
    memset(p, 0, sizeof(*p));
    memcpy(p->key, key, sizeof(p->key));
    p->running = true;
    p->next_ms = now_ms;
}

void meshcore_pointing_stop(meshcore_pointing_t *p)
{
    if (p != NULL)
        p->running = false;
}

static meshcore_pointing_sample_t *add(meshcore_pointing_t *p, uint32_t now_ms)
{
    if (p->count == MESHCORE_POINTING_SAMPLES) {
        memmove(&p->samples[0], &p->samples[1], (MESHCORE_POINTING_SAMPLES - 1U) * sizeof(p->samples[0]));
        --p->count;
    }
    meshcore_pointing_sample_t *s = &p->samples[p->count++];
    memset(s, 0, sizeof(*s));
    s->at_ms = now_ms;
    return s;
}

const meshcore_pointing_sample_t *meshcore_pointing_last(const meshcore_pointing_t *p)
{
    return p != NULL && p->count > 0 ? &p->samples[p->count - 1U] : NULL;
}

bool meshcore_pointing_step(meshcore_pointing_t *p, meshcore_model_t *m, uint32_t now_ms)
{
    if (p == NULL || m == NULL)
        return false;
    bool added = false;
    /* The RSSI of the answer: the radio survey asked just after it (its
     * "last packet" is the answer, unless another packet came between). */
    if (p->rssi_asked) {
        meshcore_action_state_t st_state = meshcore_model_radio_stats_state(m);
        if (st_state == MESHCORE_ACTION_IDLE || st_state == MESHCORE_ACTION_FAILED) {
            const meshcore_radio_stats_t *st = meshcore_model_radio_stats(m);
            meshcore_pointing_sample_t *last = p->count ? &p->samples[p->count - 1U] : NULL;
            if (st_state == MESHCORE_ACTION_IDLE && st != NULL && last != NULL && last->ok) {
                last->has_rssi = true;
                last->rssi_dbm = st->last_rssi_dbm;
            }
            p->rssi_asked = false; /* failed: an older radio, SNR only */
        } else if (due(now_ms, p->answer_ms + 5000U)) {
            p->rssi_asked = false;
        }
    }
    if (p->waiting) {
        meshcore_action_state_t state = meshcore_model_trace_state(m);
        if (state == MESHCORE_ACTION_QUEUED || state == MESHCORE_ACTION_RUNNING)
            return false;
        p->waiting = false;
        meshcore_pointing_sample_t *s = add(p, now_ms);
        const meshcore_trace_t *t = meshcore_model_node_trace(m, p->key);
        /* IDLE after our request: the trace just stored is ours (the model
         * keeps the key it was asked for). */
        if (state == MESHCORE_ACTION_IDLE && t != NULL && t->hops > 0) {
            s->ok = true;
            s->up_q = t->snr_quarter_db[0];           /* the first repeater heard us */
            s->down_q = t->snr_quarter_db[t->hops];   /* we heard the answer */
            ++p->answered;
            if (!p->has_best || s->up_q > p->best_up_q)
                p->best_up_q = s->up_q;
            if (!p->has_best || s->down_q > p->best_down_q)
                p->best_down_q = s->down_q;
            p->has_best = true;
            p->answer_ms = now_ms;
            p->rssi_asked = meshcore_model_request_radio_stats(m);
        } else {
            s->failure = state == MESHCORE_ACTION_FAILED ? meshcore_model_trace_failure(m)
                                                         : MESHCORE_TRACE_FAIL_NO_ANSWER;
            if (s->failure == MESHCORE_TRACE_FAIL_NONE)
                s->failure = MESHCORE_TRACE_FAIL_NO_ANSWER;
        }
        p->next_ms = now_ms + MESHCORE_POINTING_PAUSE_MS;
        added = true;
    }
    if (p->running && !p->waiting && due(now_ms, p->next_ms) && meshcore_model_link(m) == MESHCORE_LINK_CONNECTED) {
        if (meshcore_model_request_trace(m, p->key)) {
            p->waiting = true;
            p->asked_ms = now_ms;
            ++p->sent;
        } else {
            p->next_ms = now_ms + 500U; /* another trace running (a node sheet): try again soon */
        }
    }
    return added;
}

unsigned int meshcore_pointing_level(int up_q, int down_q)
{
    int q = up_q < down_q ? up_q : down_q; /* quarter dB */
    return q < -30 ? 0U : q < -10 ? 1U : q < 10 ? 2U : q < 30 ? 3U : 4U;
}
