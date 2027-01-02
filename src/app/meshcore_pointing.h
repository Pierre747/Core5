#ifndef MESHCORE_POINTING_H
#define MESHCORE_POINTING_H
/* 1.2.1: antenna pointing. A repeater chosen in Contacts is measured again
 * and again with a trace-route (meshcore_model_request_trace): the SNR the
 * first repeater heard this radio with ("it hears you") and the one this
 * radio heard the answer with ("you hear it"), plus the RSSI of that answer
 * (radio survey, CMD_GET_STATS). One measure at a time, the next one
 * MESHCORE_POINTING_PAUSE_MS after the last ended: turn the antenna a
 * little, wait for a measure, and so on. Pure logic over the model: any
 * thread that owns the model, no LVGL. */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_POINTING_SAMPLES 40U
#define MESHCORE_POINTING_PAUSE_MS 2500U /* between the end of a measure and the next */
#define MESHCORE_POINTING_LEVELS 5U      /* 0 (poor) .. 4 (strong): the beep's pitch */

typedef struct {
    uint32_t at_ms;
    bool ok;               /* answered; else failure says why */
    meshcore_trace_failure_t failure;
    int8_t up_q, down_q;   /* SNR in 0.25 dB: the repeater heard us / we heard it */
    bool has_rssi;
    int16_t rssi_dbm;      /* of the last packet received, read just after the answer */
} meshcore_pointing_sample_t;

typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    bool running, waiting, rssi_asked;
    uint32_t asked_ms, next_ms, answer_ms;
    meshcore_pointing_sample_t samples[MESHCORE_POINTING_SAMPLES]; /* oldest first */
    unsigned int count;
    unsigned int sent, answered;
    bool has_best;
    int8_t best_up_q, best_down_q;
} meshcore_pointing_t;

/* Starts (or restarts, history cleared) on that node; the first measure is
 * asked at the next step. */
void meshcore_pointing_start(meshcore_pointing_t *p, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX], uint32_t now_ms);
/* Stops asking; a measure on its way is left to end by itself. */
void meshcore_pointing_stop(meshcore_pointing_t *p);
/* Call often (UI timer): asks the next measure when due, takes its answer.
 * True when a new sample (answer or failure) was added. */
bool meshcore_pointing_step(meshcore_pointing_t *p, meshcore_model_t *model, uint32_t now_ms);
/* Last sample, NULL if none. */
const meshcore_pointing_sample_t *meshcore_pointing_last(const meshcore_pointing_t *p);
/* The weaker direction decides: below −7.5 dB 0, −2.5 dB 1, +2.5 dB 2,
 * +7.5 dB 3, else 4. */
unsigned int meshcore_pointing_level(int up_q, int down_q);
#endif
