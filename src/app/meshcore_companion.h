#ifndef MESHCORE_COMPANION_H
#define MESHCORE_COMPANION_H
/* MeshCore companion protocol: the link between CORE5 and a radio running
 * the MeshCore companion_radio firmware (the Unit C6L on the Tab5's Grove
 * port, built with SERIAL_RX/SERIAL_TX; the same frames over USB).
 *
 * Framing (helpers/ArduinoSerialInterface): app -> radio '<' + length (16
 * bits, little endian) + frame; radio -> app '>' + length + frame. Frame
 * contents follow examples/companion_radio/MyMesh.cpp (protocol v3+).
 *
 * Transport-agnostic and single-threaded, like the model: the host feeds
 * received bytes, calls tick() regularly and gives a write callback; every
 * call must come from the thread that owns the model. No allocation.
 *
 * Start-up check, one command at a time, each with a timeout:
 *   DEVICE_QUERY (firmware, limits) -> APP_START (name, radio, own key)
 *   -> SET_DEVICE_TIME (when the host knows the time) -> GET_DEVICE_TIME
 *   -> GET_AUTOADD_CONFIG -> GET_CONTACTS -> GET_CHANNEL 0..n-1
 *   -> SYNC_NEXT_MESSAGE until none is left -> ready (link connected).
 * Then: pushed adverts and messages, the user's actions taken from the
 * model (advert, discovery, messages, channels, contacts, name, radio,
 * auto-add, removals), and a keep-alive (GET_DEVICE_TIME every 5 s) that
 * notices a lost radio; its profile (name kept, radio settings) is then
 * cleared so no stale value stays on screen. Contacts and conversations stay
 * (they age), and come back up to date at the next start-up. Status, telemetry and room login are not written
 * yet: they are refused at once rather than left waiting. */
#include "meshcore_model.h"
#include "meshcore_packet.h"

#define MESHCORE_COMPANION_FRAME_MAX 176U   /* MAX_FRAME_SIZE of the firmware */
#define MESHCORE_COMPANION_REPLY_MS 2000U   /* a command without answer is lost */
#define MESHCORE_COMPANION_RETRY_MS 3000U   /* between two start-up attempts */
#define MESHCORE_COMPANION_KEEPALIVE_MS 5000U  /* unplugged C6L noticed within 7 s */
#define MESHCORE_COMPANION_BATTERY_FIRST_MS 2000U /* 0.9.40: after the start-up */
#define MESHCORE_COMPANION_BATTERY_MS 60000U      /* then once a minute */
#define MESHCORE_COMPANION_DISCOVERY_MS 8000U /* repeaters answer after a random delay */
#define MESHCORE_COMPANION_ACK_MARGIN_MS 3000U
#define MESHCORE_COMPANION_MAX_KEYS 512U    /* full keys kept for removals (0.9.14: a contact each) */
#define MESHCORE_COMPANION_MAX_NAME_READS 8U /* records read again after an advert (0.9.44; whole since 0.9.49) */
#define MESHCORE_COMPANION_MAX_INQUIRIES 16U   /* 0.9.49: nodes found by DISCOVER, asked one by one */
#define MESHCORE_COMPANION_INQUIRY_GAP_MS 1500U /* between two packets of an inquiry on air */
#define MESHCORE_COMPANION_INQUIRY_AGAIN_MS 120000U /* a node asked this recently is not asked again */
#define MESHCORE_COMPANION_MAX_ACKS 8U
#define MESHCORE_COMPANION_MAX_LOGINS 8U         /* nodes logged in this session */
#define MESHCORE_COMPANION_REQ_MIN_MS 4000U      /* wait at least, whatever the radio estimates */
#define MESHCORE_COMPANION_REQ_MAX_MS 30000U     /* ... and at most */
#define MESHCORE_COMPANION_MAX_RELAYS 4U         /* channel messages whose relays are looked for */
#define MESHCORE_COMPANION_RELAY_WINDOW_MS 120000U /* relays counted this long after the send */
/* 0.9.44: a received message's packet, found in the receive log. */
#define MESHCORE_COMPANION_HEARD 8U               /* recent text packets kept for the next message */
#define MESHCORE_COMPANION_HEARD_MS 20000U        /* a packet waits this long for its message */
#define MESHCORE_COMPANION_RECEIVED 6U            /* recent messages whose other copies are counted */
#define MESHCORE_COMPANION_COPIES_MS 60000U       /* copies counted this long after the message */
#define MESHCORE_COMPANION_PROTOCOL 3U      /* version asked in DEVICE_QUERY */

typedef size_t (*meshcore_companion_write_t)(const uint8_t *data, size_t length, void *user);
typedef void (*meshcore_companion_log_t)(const char *line, void *user);

typedef enum {
    MESHCORE_COMPANION_IDLE,     /* not started */
    MESHCORE_COMPANION_STARTING, /* start-up check running */
    MESHCORE_COMPANION_READY,    /* connected, synchronised */
    MESHCORE_COMPANION_WAITING   /* no answer: start-up again after RETRY_MS */
} meshcore_companion_state_t;

/* What the start-up check read from the radio. */
typedef struct {
    uint8_t firmware_code;          /* FIRMWARE_VER_CODE */
    char firmware[21];              /* e.g. "v1.11.0" */
    char build_date[13];
    char manufacturer[41];
    unsigned int max_contacts, max_channels;
    unsigned int contacts;          /* on the radio */
    unsigned int contacts_kept;     /* in the model (it keeps the most recent) */
    unsigned int channels;          /* configured (named) channels */
    unsigned int messages;          /* waiting messages read at start-up */
    bool clock_set;                 /* SET_DEVICE_TIME accepted */
    bool has_battery;               /* 0.9.40: CMD_GET_BATT_AND_STORAGE answered with a voltage */
    uint16_t battery_mv;
} meshcore_companion_info_t;

typedef struct {
    meshcore_model_t *model;
    meshcore_companion_write_t write;
    void *write_user;
    meshcore_companion_log_t log;
    void *log_user;
    meshcore_companion_state_t state;
    unsigned int step;              /* start-up step, see the .c */
    uint32_t now_ms;
    /* Receiving. */
    uint8_t rx[MESHCORE_COMPANION_FRAME_MAX];
    uint16_t rx_want, rx_got;
    uint8_t rx_state;
    /* Command in flight: one at a time. */
    uint8_t pending;                /* command code, 0 for none */
    unsigned int pending_kind;      /* why it was sent, see the .c */
    uint32_t pending_ms;
    uint32_t retry_ms;
    uint32_t keepalive_ms;
    uint32_t battery_ms;            /* 0.9.40: next battery question */
    bool battery_none_told;         /* 0.9.41: "no battery" logged */
    unsigned int answered;          /* frames received since the last start */
    unsigned int silent_starts;     /* start-ups that got no answer at all */
    /* Clocks: the radio's (epoch seconds at a host time) and the host's. */
    uint32_t radio_epoch, radio_epoch_ms;
    bool has_radio_epoch;
    uint32_t host_epoch, host_epoch_ms;
    bool has_host_epoch;
    bool clock_wanted;              /* send the host time to the radio once ready */
    /* Start-up data. */
    meshcore_companion_info_t info;
    uint8_t manual_add;             /* from SELF_INFO, for SET_OTHER_PARAMS */
    uint8_t telemetry_modes, advert_loc_policy, multi_acks;
    uint8_t channel_next;
    bool sync_wanted;               /* PUSH_CODE_MSG_WAITING seen */
    /* Actions. */
    uint32_t message_id;            /* outgoing message being sent */
    meshcore_radio_config_t radio_request;
    meshcore_advert_location_t location_request; /* LATLON sent, policy next */
    bool favourite_on;              /* mark being set (record asked first) */
    uint32_t reset_message_id;      /* DM whose route is reset before its last send (0.9.14) */
    uint32_t trace_tag, trace_deadline_ms; /* trace-route on air (0.9.14), 0: none */
    bool trace_waiting;
    uint8_t purge_keys[MESHCORE_MODEL_MAX_NODES][MESHCORE_MODEL_KEY_PREFIX];
    size_t purge_count, purge_next;
    bool purge_failed;
    bool discovery_running;
    uint32_t discovery_tag, discovery_end_ms;
    /* 0.9.44: nodes shown without a name (found by DISCOVER, or kept by the
     * radio before their name came): the radio's record is read again when
     * they are heard, since an advert of a known contact only brings its key. */
    uint8_t name_reads[MESHCORE_COMPANION_MAX_NAME_READS][MESHCORE_MODEL_KEY_PREFIX];
    size_t name_read_count;
    struct {
        uint32_t ack, message_id, deadline_ms;
        bool used;
    } acks[MESHCORE_COMPANION_MAX_ACKS];
    struct {
        uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
        bool used;
    } keys[MESHCORE_COMPANION_MAX_KEYS];
    size_t key_next;
    uint32_t random_state;
    /* Channel messages sent: the payload the radio sent (meshcore_packet.h),
     * to recognise its relays in the receive log (PUSH_CODE_LOG_RX_DATA). */
    struct {
        uint8_t payload[MESHCORE_PACKET_MAX_PAYLOAD];
        uint8_t size;
        uint32_t message_id, sent_ms;
        bool used;
    } relays[MESHCORE_COMPANION_MAX_RELAYS];
    size_t relay_next;
    uint32_t rx_log_frames, relays_heard; /* diagnostics */
    /* 0.9.44: text packets of the receive log (channel and direct), each
     * with the repeaters it came through: the radio logs a packet before it
     * hands over the message. A channel message is found by its very
     * payload (built again from its secret, time and text); a direct one
     * (encrypted for this radio only) by its sender's and this radio's
     * identifiers, the latest packet of the last seconds. */
    struct {
        uint32_t hash, at_ms;
        uint8_t type, dst, src;
        uint8_t hash_size, hash_count;
        uint8_t path[MESHCORE_MODEL_RELAY_PATH_BYTES];
        int8_t snr, rssi;
        bool used;
    } heard[MESHCORE_COMPANION_HEARD];
    size_t heard_next;
    struct {
        uint32_t hash, message_id, at_ms;
        bool used;
    } received[MESHCORE_COMPANION_RECEIVED];
    size_t received_next;
    uint32_t paths_found; /* diagnostics: received messages whose packet was found */
    /* Requests to a node (0.6.12): a repeater or a sensor answers only a
     * client in its access list, so a guest login (empty password) comes
     * first; a room login is the same exchange with the user's password. */
    struct {
        uint8_t stage; /* REQ_* in meshcore_companion.c */
        uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
        meshcore_node_type_t type;
        bool room;     /* a room login asked by the user, not a status */
        bool admin;    /* 1.2.0: an admin login, or a console command (stage REQ_ADMIN_*) */
        uint32_t deadline_ms;
    } req;
    uint8_t logged[MESHCORE_COMPANION_MAX_LOGINS][MESHCORE_MODEL_KEY_PREFIX]; /* guest sessions open */
    size_t logged_next;
    /* 0.9.49: after a DISCOVER, each node found is asked everything it
     * gives: the radio's record and advert cache, then on air (zero hop)
     * its owner and clock (anonymous), a guest login, its status, firmware
     * and neighbours. One step at a time, spaced on air. */
    struct {
        uint8_t queue[MESHCORE_COMPANION_MAX_INQUIRIES][MESHCORE_MODEL_PUBLIC_KEY_SIZE];
        size_t count, total, done;
        uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE]; /* the node being asked */
        uint8_t step, phase;                         /* INQ_* and PH_* in meshcore_companion.c */
        uint32_t tag, deadline_ms, next_ms;
        bool kept, any;                              /* in the radio's contacts; anything learned */
        struct {
            uint8_t prefix[MESHCORE_MODEL_KEY_PREFIX];
            uint32_t at_ms;
        } recent[MESHCORE_COMPANION_MAX_INQUIRIES];  /* asked lately: not again so soon */
        size_t recent_next;
    } inq;
} meshcore_companion_t;

/* model must outlive the companion; write sends bytes to the radio. */
bool meshcore_companion_init(meshcore_companion_t *c, meshcore_model_t *model, meshcore_companion_write_t write,
                             void *write_user);
/* Optional: one line per step of the start-up check, errors and losses. */
void meshcore_companion_set_log(meshcore_companion_t *c, meshcore_companion_log_t log, void *user);
/* Wall clock of the host (GPS, NTP), Unix seconds at now_ms; 0 = unknown.
 * Given to the radio at start-up (it refuses to go back in time). */
void meshcore_companion_set_host_time(meshcore_companion_t *c, uint32_t epoch_s, uint32_t now_ms);
/* Sends the host time to the radio now (once ready), e.g. after a network
 * time sync. False without a host time. The radio still refuses to go back. */
bool meshcore_companion_request_clock(meshcore_companion_t *c);
/* Starts (or restarts) the start-up check; the link becomes "connecting". */
void meshcore_companion_start(meshcore_companion_t *c, uint32_t now_ms);
/* Bytes from the radio, any split. */
void meshcore_companion_feed(meshcore_companion_t *c, const uint8_t *data, size_t length, uint32_t now_ms);
/* Timeouts, keep-alive and the user's actions: call every few tens of ms. */
void meshcore_companion_tick(meshcore_companion_t *c, uint32_t now_ms);

meshcore_companion_state_t meshcore_companion_state(const meshcore_companion_t *c);
const meshcore_companion_info_t *meshcore_companion_info(const meshcore_companion_t *c);
/* Start-ups that ended without a single frame from the radio: the host may
 * try another wiring (the Tab5 swaps the Grove pins). */
unsigned int meshcore_companion_silent_starts(const meshcore_companion_t *c);
/* 0.9.51: frames received since the last start. One is enough to know the
 * port holds a MeshCore companion, even if the start then failed (a burst
 * lost, a hiccup): it must never be called "not a companion". */
unsigned int meshcore_companion_answered(const meshcore_companion_t *c);

/* Frame helpers, exposed for the tests. */
size_t meshcore_companion_encode(const uint8_t *frame, size_t length, uint8_t *out, size_t out_size);
/* Strict UTF-8 copy of at most max bytes (NUL not counted) from raw bytes:
 * control characters become spaces, invalid sequences '?', trailing spaces
 * removed; out holds max + 1 bytes. */
void meshcore_companion_clean_text(const uint8_t *raw, size_t raw_length, char *out, size_t max);
#endif
