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

#define MESHCORE_SIM_MAX_OUTGOING 8U
#define MESHCORE_SIM_TX_MS 400U   /* simulated time until a message leaves the radio */
#define MESHCORE_SIM_ACK_MS 1400U /* until a DM is acknowledged or given up */
#define MESHCORE_SIM_ADVERT_MS 300U     /* until an advert asked by the user is on air */
#define MESHCORE_SIM_DISCOVERY_MS 3000U /* listening time of a discovery */
#define MESHCORE_SIM_REPLY_MS 350U      /* between two simulated discovery replies */
#define MESHCORE_SIM_CHANNEL_MS 400U    /* until a channel asked by the user is stored by the radio */
#define MESHCORE_SIM_CONTACT_MS 300U    /* until a contact added by hand is stored by the radio */
#define MESHCORE_SIM_NAME_MS 250U       /* until a new node name is stored by the radio */
#define MESHCORE_SIM_REMOVE_MS 300U     /* until a deleted channel or contact leaves the radio */
#define MESHCORE_SIM_RADIO_MS 400U      /* until new radio settings are applied */
#define MESHCORE_SIM_PURGE_MS 500U      /* until inactive contacts leave the radio */
#define MESHCORE_SIM_TRACE_MS 1200U    /* until a trace-route comes back (0.9.14) */
#define MESHCORE_SIM_STATUS_MS 700U     /* until a repeater or sensor answers its status request */
#define MESHCORE_SIM_LOGIN_MS 400U      /* until a room server answers a login */
#define MESHCORE_SIM_ADMIN_MS 700U      /* 1.2.0: until a repeater answers an admin login or command;
                                         * the password "wrong" is refused, "guest" gives guest rights */
#define MESHCORE_SIM_STRANGER_ADVERT_MS 4000U /* after a discovery, the advert of the unknown repeater */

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
    bool ack_loss; /* every direct message stays unacknowledged */
    struct {
        uint32_t id, tx_ms, due_ms;
        bool transmitted;
    } outgoing[MESHCORE_SIM_MAX_OUTGOING]; /* messages taken from the model */
    uint8_t outgoing_count;
    /* Advert and discovery asked by the user. */
    bool advert_pending, discovery_running;
    uint32_t advert_due_ms, discovery_next_ms, discovery_end_ms;
    uint8_t discovery_replies;
    bool stranger_replied, stranger_advert; /* unknown repeater answering Discover */
    uint32_t stranger_advert_ms;
    bool channel_pending; /* channel taken from the model */
    uint32_t channel_due_ms;
    bool contact_pending; /* scanned contact taken from the model */
    uint32_t contact_due_ms;
    bool name_pending; /* new node name taken from the model */
    uint32_t name_due_ms;
    bool radio_pending, purge_pending; /* radio settings, contact purge */
    uint32_t radio_due_ms, purge_due_ms;
    bool remove_pending; /* deleted conversation taken from the model */
    uint32_t remove_due_ms;
    bool status_pending, login_pending; /* status request, room login */
    bool trace_pending;                 /* trace-route (0.9.14) */
    uint32_t trace_due_ms;
    uint8_t trace_key[MESHCORE_MODEL_KEY_PREFIX];
    uint32_t status_due_ms, login_due_ms;
    meshcore_node_type_t status_type;
    bool admin_pending, admin_login; /* 1.2.0: admin login or console command */
    uint32_t admin_due_ms;
    uint8_t admin_key[MESHCORE_MODEL_KEY_PREFIX];
    char admin_password[MESHCORE_MODEL_PASSWORD_SIZE];
    char admin_command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
    char admin_name[MESHCORE_MODEL_NAME_SIZE]; /* the repeater's name after "set name" */
} meshcore_sim_t;

/* Clears the model (listeners kept) and loads the scenario at clock 0, with
 * fictional conversations: channels "Public" and "Équipe secours", direct
 * messages with "Portable Alpha" (two unread) and "Base Atelier" (one
 * message not received), room "Salon Atelier". Messages the user sends are
 * taken from the model, transmitted MESHCORE_SIM_TX_MS later (SENT), and a
 * DM is acknowledged or failed MESHCORE_SIM_ACK_MS after it was taken.
 * Returns false for invalid arguments; the model is then left unchanged. */
bool meshcore_sim_start(meshcore_sim_t *sim, meshcore_model_t *model, meshcore_sim_scenario_t scenario,
                        uint32_t seed);
/* Local time of day shown at simulated clock 0 (default 14:30), e.g. the
 * host time in the desktop simulator. Kept by reset; 0..1439. */
bool meshcore_sim_set_wall_clock(meshcore_sim_t *sim, uint16_t minutes_of_day);
/* Adverts asked by the user go on air MESHCORE_SIM_ADVERT_MS after they are
 * taken (failed without a radio module). A discovery listens for
 * MESHCORE_SIM_DISCOVERY_MS: repeaters and sensors heard with a signal reply
 * one by one, every MESHCORE_SIM_REPLY_MS (companions and room servers do
 * not answer a discovery in MeshCore), then "Relais Moulin", a repeater
 * never heard before: the model adds it as auto-add allows, unnamed, and
 * its advert brings the name MESHCORE_SIM_STRANGER_ADVERT_MS after the end.
 * Nodes heard for the first time follow the auto-add setting of the model
 * (zero hop assumed). A channel asked by the user is stored
 * MESHCORE_SIM_CHANNEL_MS after it is taken, failed without a radio module;
 * a contact added by hand (scanned QR) likewise after MESHCORE_SIM_CONTACT_MS,
 * a new node name after MESHCORE_SIM_NAME_MS, a deleted channel or contact
 * after MESHCORE_SIM_REMOVE_MS, a status or telemetry answer after
 * MESHCORE_SIM_STATUS_MS (fictional figures), a room login (any password,
 * the guest access included) after MESHCORE_SIM_LOGIN_MS. Seeded rooms are
 * logged in, as after an earlier session.
 * This node has a fictional public key, and the channels their keys (the
 * public one, a private one for "Équipe secours"). */

/* Developer switch: direct messages sent by the user get no acknowledgement
 * and end as failed (to try the resend). Kept by reset. Scenarios
 * "Transmission en échec" and "Dégradation radio" lose acknowledgements too. */
void meshcore_sim_set_ack_loss(meshcore_sim_t *sim, bool lost);
bool meshcore_sim_ack_loss(const meshcore_sim_t *sim);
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
