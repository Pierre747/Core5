#ifndef MESHCORE_SIM_H
#define MESHCORE_SIM_H
/* Deterministic MeshCore simulation provider (scenarios A to H).
 *
 * Writes fictional data into a meshcore_model_t, flagged as simulated.
 * Same scenario + same seed + same sequence of calls = same model state.
 * No allocation and no clock of its own: the host advances simulated time.
 * Data is illustrative only: no radio, no network and no real position. */
#include "meshcore_model.h"

typedef enum {
    MESHCORE_SIM_NORMAL,       /* A: several nodes, regular traffic */
    MESHCORE_SIM_EMPTY,        /* B: connected, nobody heard */
    MESHCORE_SIM_BUSY,         /* C: node table full, heavy traffic, on charge */
    MESHCORE_SIM_DEGRADED,     /* D: weak RSSI, variable SNR, failures */
    MESHCORE_SIM_DISCONNECTED, /* E: link lost after 10 s */
    MESHCORE_SIM_TX_FAILURE,   /* F: sent messages time out */
    MESHCORE_SIM_INCOMPLETE,   /* G: missing names, types, positions... */
    MESHCORE_SIM_RECONNECT,    /* H: link returns, then data resyncs */
    MESHCORE_SIM_SCENARIO_COUNT
} meshcore_sim_scenario_t;

typedef enum {
    MESHCORE_SIM_INJECT_ADVERT,
    MESHCORE_SIM_INJECT_MESSAGE,
    MESHCORE_SIM_INJECT_TX_FAILURE,
    MESHCORE_SIM_INJECT_LINK_LOSS,
    MESHCORE_SIM_INJECT_LINK_RESTORE
} meshcore_sim_injection_t;

typedef struct {
    /* Fields are private: use the functions below. */
    meshcore_model_t *model;
    meshcore_sim_scenario_t scenario;
    uint32_t seed, rng, clock_ms;
    uint32_t next_advert_ms, next_message_ms, next_transition_ms, failure_due_ms, next_self_advert_ms;
    uint16_t next_identity, burst;
    uint16_t wall_minutes; /* local time of day at clock 0 */
    uint8_t phase;
    bool transition_pending, failure_pending, paused, started;
} meshcore_sim_t;

/* Clears the model (listeners kept) and loads the scenario at clock 0.
 * Returns false for invalid arguments; the model is then left unchanged. */
bool meshcore_sim_start(meshcore_sim_t *sim, meshcore_model_t *model, meshcore_sim_scenario_t scenario,
                        uint32_t seed);
/* Local time of day shown at simulated clock 0 (default 14:30), e.g. the
 * host time in the desktop simulator. Kept by reset; 0..1439. */
bool meshcore_sim_set_wall_clock(meshcore_sim_t *sim, uint16_t minutes_of_day);
/* Restarts the same scenario with the same seed. */
bool meshcore_sim_reset(meshcore_sim_t *sim);
void meshcore_sim_set_paused(meshcore_sim_t *sim, bool paused);
bool meshcore_sim_paused(const meshcore_sim_t *sim);
/* Advances simulated time; events are applied in time order, even for a
 * long step. Does nothing while paused. */
void meshcore_sim_advance(meshcore_sim_t *sim, uint32_t elapsed_ms);
/* Applies one event now, paused or not. */
bool meshcore_sim_inject(meshcore_sim_t *sim, meshcore_sim_injection_t injection);
/* Simulated "now", to compute ages with the model. */
uint32_t meshcore_sim_clock(const meshcore_sim_t *sim);
meshcore_sim_scenario_t meshcore_sim_scenario(const meshcore_sim_t *sim);
/* French label for developer menus, e.g. "Réseau normal". */
const char *meshcore_sim_scenario_name(meshcore_sim_scenario_t scenario);
#endif
