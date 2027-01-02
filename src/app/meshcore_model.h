#ifndef MESHCORE_MODEL_H
#define MESHCORE_MODEL_H
/* Application state shared by the UI and the data providers.
 *
 * Plain C99, no LVGL and no dynamic allocation: the caller owns a
 * meshcore_model_t (static storage recommended) and every array is bounded.
 * Not thread-safe: call every function from the thread that runs the UI.
 * A provider (simulation today, a real MeshCore link later) writes through
 * the setters; the UI reads through the getters and subscribes to changes.
 *
 * Times are milliseconds of a caller-supplied monotonic clock. Ages use
 * unsigned subtraction, so a clock wrap after ~49 days is handled. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_MODEL_NAME_SIZE 33U       /* 32 bytes of UTF-8 + NUL */
#define MESHCORE_MODEL_PRESET_SIZE 24U
#define MESHCORE_MODEL_KEY_PREFIX 6U       /* Public-key prefix used as identity */
#define MESHCORE_MODEL_MAX_ALIASES 128U    /* names given by the user (0.9.44) */
/* 0.9.14: as many nodes as the C6L keeps contacts (MeshCore companion
 * firmware: up to 500), about 110 bytes each (PSRAM on the Tab5). */
#define MESHCORE_MODEL_MAX_NODES 500U
#define MESHCORE_MODEL_PATH_BYTES 32U /* route to a contact kept (MeshCore allows 64) */
#define MESHCORE_MODEL_DM_ATTEMPTS 3U /* sends of a DM before it waits for its contact; the last one floods */
#define MESHCORE_MODEL_TRACE_HOPS 16U /* hops of a trace-route, there and back */
#define MESHCORE_MODEL_MAX_EVENTS 16U
#define MESHCORE_MODEL_MAX_LISTENERS 4U
/* Messages. MeshCore carries at most 160 bytes of text (MAX_TEXT_LEN,
 * 10 AES blocks): a direct message above 158 bytes is refused after the
 * third attempt, and a channel message holds "<sender>: <text>" in those
 * 160 bytes, the excess being cut. Limits are bytes of UTF-8, not characters. */
#define MESHCORE_MODEL_TEXT_MAX 160U
#define MESHCORE_MODEL_TEXT_SIZE (MESHCORE_MODEL_TEXT_MAX + 1U)
#define MESHCORE_MODEL_DIRECT_TEXT_MAX 158U
#define MESHCORE_MODEL_MAX_CONVERSATIONS 10U
#define MESHCORE_MODEL_MAX_MESSAGES 200U /* per conversation, oldest dropped (20 before 0.9.16) */
#define MESHCORE_MODEL_MAX_DISCOVERED 16U /* replies kept from the last discovery */
/* 0.9.49: what CORE5 learned of repeaters, rooms and sensors (inquiries
 * after DISCOVER, adverts), kept across restarts in the Tab5's memory. */
#define MESHCORE_MODEL_MAX_DETAILS 64U
#define MESHCORE_MODEL_MAX_NEIGHBOURS 11U /* one GET_NEIGHBOURS answer (130 bytes, 6-byte prefixes) */
#define MESHCORE_MODEL_FIRMWARE_SIZE 32U
#define MESHCORE_MODEL_OWNER_SIZE 96U
#define MESHCORE_MODEL_PUBLIC_KEY_SIZE 32U /* full Ed25519 public key of this node */
#define MESHCORE_MODEL_CHANNEL_SECRET 16U  /* AES-128 key of a group channel */
/* Provisional UI thresholds for "recently heard" and "stale". */
#define MESHCORE_MODEL_RECENT_MS (30UL * 60UL * 1000UL)
#define MESHCORE_MODEL_STALE_MS (24UL * 60UL * 60UL * 1000UL)

typedef enum {
    MESHCORE_LINK_DISCONNECTED,
    MESHCORE_LINK_CONNECTING,
    MESHCORE_LINK_CONNECTED,
    MESHCORE_LINK_ERROR
} meshcore_link_state_t;

/* Same values as the advert type of MeshCore. */
typedef enum {
    MESHCORE_NODE_UNKNOWN = 0,
    MESHCORE_NODE_CHAT = 1,
    MESHCORE_NODE_REPEATER = 2,
    MESHCORE_NODE_ROOM = 3,
    MESHCORE_NODE_SENSOR = 4
} meshcore_node_type_t;

typedef enum {
    MESHCORE_FRESHNESS_UNKNOWN, /* never heard */
    MESHCORE_FRESHNESS_RECENT,
    MESHCORE_FRESHNESS_IDLE,
    MESHCORE_FRESHNESS_STALE
} meshcore_freshness_t;

typedef struct {
    uint32_t frequency_hz;   /* e.g. 869618000 */
    uint32_t bandwidth_hz;   /* one of the LoRa bandwidths, e.g. 62500 */
    uint8_t spreading_factor; /* 5..12 */
    uint8_t coding_rate;     /* 5..8, meaning 4/5..4/8 */
    int8_t tx_power_dbm;     /* meaningful only if has_tx_power */
    bool has_tx_power;
    char preset[MESHCORE_MODEL_PRESET_SIZE]; /* may be empty */
} meshcore_radio_config_t;

typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    char name[MESHCORE_MODEL_NAME_SIZE];
    meshcore_node_type_t type;
    uint32_t last_heard_ms;
    /* Last received packet; meaningful only if has_signal. */
    int16_t rssi_dbm;
    int16_t snr_tenth_db;
    bool has_signal;
    /* Position advertised by the node itself, never estimated. */
    int32_t latitude_e6;
    int32_t longitude_e6;
    bool has_location;
    uint8_t battery_percent;
    bool has_battery;
    /* Heard but not in the radio's contacts (auto-add refused it: manual
     * mode, type not selected, too many hops or contacts full). */
    bool pending;
    /* MeshCore favourite (contact flags bit 0): kept by the radio when its
     * contacts are full, and by CORE5's clean-up of inactive contacts. */
    bool favourite;
    /* Route the radio keeps to it (0.9.14, contact out_path): path_hops
     * repeaters of path_hash_size bytes; has_path false: unknown (the radio
     * floods), path_hops 0: in direct range. */
    bool has_path;
    uint8_t path_hash_size; /* 1..3 */
    uint8_t path_hops;
    uint8_t path[MESHCORE_MODEL_PATH_BYTES];
} meshcore_node_t;

typedef enum {
    MESHCORE_EVENT_ADVERT,
    MESHCORE_EVENT_MESSAGE_RECEIVED,
    MESHCORE_EVENT_MESSAGE_SENT,
    MESHCORE_EVENT_MESSAGE_FAILED,
    MESHCORE_EVENT_LINK,
    MESHCORE_EVENT_NEW_CONTACT /* a node heard for the first time (PUSH_CODE_NEW_ADVERT) */
} meshcore_event_type_t;

typedef struct {
    uint32_t time_ms;
    meshcore_event_type_t type;
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX]; /* related node, or zeros */
    meshcore_link_state_t link;             /* for MESHCORE_EVENT_LINK */
} meshcore_event_t;

typedef enum {
    MESHCORE_WIFI_UNKNOWN, /* no information from the device */
    MESHCORE_WIFI_OFF,
    MESHCORE_WIFI_DISCONNECTED,
    MESHCORE_WIFI_CONNECTING,
    MESHCORE_WIFI_CONNECTED
} meshcore_wifi_state_t;

/* State of the Tab5 itself, shown in the status bar. */
typedef struct {
    bool has_clock;
    uint8_t hour;   /* 0..23, local time */
    uint8_t minute; /* 0..59 */
    meshcore_wifi_state_t wifi;
    bool has_wifi_rssi; /* meaningful only when connected */
    int8_t wifi_rssi_dbm; /* -127..0 */
    bool has_battery;
    uint8_t battery_percent; /* 0..100 */
    bool charging;
    bool external_power; /* charging cable detected, charging or not */
} meshcore_device_status_t;

typedef enum {
    MESHCORE_CONVERSATION_CHANNEL, /* group channel: broadcast, no acknowledgement */
    MESHCORE_CONVERSATION_DIRECT,  /* direct message: acknowledged by the recipient */
    MESHCORE_CONVERSATION_ROOM     /* room server: posts kept by the server */
} meshcore_conversation_type_t;

typedef enum {
    MESHCORE_MESSAGE_RECEIVED,  /* incoming */
    MESHCORE_MESSAGE_PENDING,   /* outgoing, not yet transmitted by the radio */
    MESHCORE_MESSAGE_DELIVERED, /* direct message acknowledged by the recipient (two ticks) */
    MESHCORE_MESSAGE_SENT,      /* transmitted (one tick): final for a channel or room,
                                   which have no ack; a DM still waits for its ack */
    MESHCORE_MESSAGE_FAILED     /* no ack (or not transmitted): may be resent */
} meshcore_message_status_t;

/* A relay of an outgoing channel message, heard by the radio (receive log):
 * the repeaters it went through, in order (the last one is the repeater
 * the radio heard), and the SNR of that last hop. */
#define MESHCORE_MODEL_RELAY_PATHS 3U       /* distinct paths kept per message */
#define MESHCORE_MODEL_RELAY_PATH_BYTES 12U /* path bytes kept (MeshCore allows 64) */
#define MESHCORE_MODEL_RELAY_WAIT_MS 30000U /* no relay heard after this: "non relayé" */
typedef struct {
    uint8_t hash_size;  /* bytes per repeater, 1..3 */
    uint8_t hash_count; /* repeaters kept (the path may be longer: hash_count * hash_size <= 12) */
    uint8_t hashes[MESHCORE_MODEL_RELAY_PATH_BYTES];
    int8_t snr_quarter_db; /* SNR x 4 of the reception */
} meshcore_relay_path_t;

typedef struct {
    uint32_t id;      /* unique, never 0 */
    meshcore_message_status_t status;
    uint32_t time_ms; /* provider clock at reception or at the last send */
    uint32_t epoch;   /* the same moment in Unix seconds (0.9.16, history), 0 until the date is known */
    bool undated;     /* read back from the history before the date was known: time_ms not set yet */
    bool restored;    /* put back from the history (0.9.19): already seen, never announced again */
    bool has_hops;    /* received: path length; 0 means heard directly */
    uint8_t hops;
    bool queued;      /* outgoing: not yet taken by the provider */
    uint8_t attempts; /* outgoing: sends so far, resends included */
    bool awaiting;    /* DM not received after MESHCORE_MODEL_DM_ATTEMPTS sends: sent again when its contact is heard */
    char sender[MESHCORE_MODEL_NAME_SIZE]; /* received in a channel or room */
    char text[MESHCORE_MODEL_TEXT_SIZE];
    /* Outgoing channel message: relays heard (meshcore_model_relay_tracking).
     * Received message (0.9.44): the copies of its packet the radio heard
     * (relays) and their distinct paths, the repeaters it came through
     * from the sender (meshcore_model_message_copy). */
    bool relays_tracked; /* the provider recognises its relays */
    bool unrelayed;      /* tracked, sent, and no relay heard in MESHCORE_MODEL_RELAY_WAIT_MS */
    uint8_t relays;      /* receptions of a relay (255 at most) */
    uint8_t relay_paths;
    meshcore_relay_path_t paths[MESHCORE_MODEL_RELAY_PATHS];
    /* Received (0.9.44, the message's Info): what the radio said of it.
     * Not kept in the history: a message read back has none of it. */
    bool has_snr;
    int8_t snr_quarter_db; /* SNR x 4 of the reception the radio decoded */
    bool has_rssi;
    int8_t rssi;           /* dBm, of the first copy heard in the receive log */
    bool direct_route;     /* came along a direct route (known path): no repeater list in the packet */
    uint32_t sent_epoch;   /* the sender's clock when sent, Unix seconds, 0 unknown */
    uint32_t packet_hash;  /* of the packet's payload (0 unknown): recognises its other copies */
} meshcore_message_t;

/* What the radio says of a received message (0.9.44). */
typedef struct {
    bool has_snr;
    int8_t snr_quarter_db;
    bool direct_route;
    uint32_t sent_epoch;
} meshcore_reception_t;

typedef struct {
    meshcore_conversation_type_t type;
    char name[MESHCORE_MODEL_NAME_SIZE];
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX]; /* contact of a DM or room; zeros for a channel */
    uint8_t channel;  /* channel index on the radio, for a channel */
    bool has_secret;  /* channel key known (needed to share the channel) */
    uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET];
    uint16_t unread;
    uint32_t activity; /* order of the last message, larger is newer */
    meshcore_message_t messages[MESHCORE_MODEL_MAX_MESSAGES]; /* ring, see first and count */
    uint8_t first, count;
    bool logged_in; /* room: login accepted by its server (CMD_SEND_LOGIN) */
} meshcore_conversation_t;

#define MESHCORE_MODEL_PASSWORD_SIZE 16U /* 15 characters + NUL, as MeshCore */

/* Answer of a repeater (status, MeshCore RepeaterStats) or of a sensor
 * (telemetry, Cayenne LPP) to a request from its node sheet. */
typedef struct {
    meshcore_node_type_t type;
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    uint32_t received_ms;
    /* Repeater. */
    uint16_t battery_mv;
    uint32_t uptime_s, airtime_s;
    uint32_t packets_received, packets_sent;
    int16_t noise_floor_dbm;
    /* Sensor: each value only when reported. */
    bool has_temperature, has_humidity, has_pressure, has_voltage;
    int16_t temperature_tenth_c;
    uint16_t humidity_tenth_percent, pressure_tenth_hpa, voltage_mv;
} meshcore_node_status_t;

/* Advert of this node (CMD_SEND_SELF_ADVERT): zero-hop reaches the nodes in
 * direct radio range only; flood is relayed by repeaters across the mesh and
 * costs more airtime. */
typedef enum { MESHCORE_ADVERT_ZERO_HOP, MESHCORE_ADVERT_FLOOD } meshcore_advert_scope_t;

/* Trace-route (0.9.14, CMD_SEND_TRACE_PATH): the packet goes along the
 * route to the node and back; each repeater adds the SNR it heard it with.
 * hops[i] is the i-th node passed (its key prefix, hash_size bytes) and
 * snr_quarter_db[i] what it heard; snr_quarter_db[hops] is this radio's. */
typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX]; /* node traced */
    uint32_t received_ms;
    uint8_t hash_size; /* 1, 2 or 4 */
    uint8_t hops;
    uint8_t hashes[MESHCORE_MODEL_TRACE_HOPS][4];
    int8_t snr_quarter_db[MESHCORE_MODEL_TRACE_HOPS + 1];
} meshcore_trace_t;

typedef enum {
    MESHCORE_TRACE_FAIL_NONE,
    MESHCORE_TRACE_FAIL_NO_ANSWER, /* sent, not back in time */
    MESHCORE_TRACE_FAIL_NO_ROUTE,  /* the radio knows no route to it yet (it floods) */
    MESHCORE_TRACE_FAIL_DIRECT,    /* a client or room in direct range: no repeater to trace */
    MESHCORE_TRACE_FAIL_NO_RADIO
} meshcore_trace_failure_t;

/* Why the last status / telemetry request failed (0.6.12). */
typedef enum {
    MESHCORE_STATUS_FAIL_NONE,
    MESHCORE_STATUS_FAIL_NO_ANSWER,     /* sent, no answer in time (out of range) */
    MESHCORE_STATUS_FAIL_LOGIN_REFUSED, /* the node refused the guest login (it has a guest password) */
    MESHCORE_STATUS_FAIL_NOT_CONTACT,   /* not in the radio's contacts (heard but not added) */
    MESHCORE_STATUS_FAIL_NO_RADIO       /* no radio module */
} meshcore_status_failure_t;

/* Life of a user action (advert, discovery). */
typedef enum {
    MESHCORE_ACTION_IDLE,    /* nothing asked, or the last request succeeded */
    MESHCORE_ACTION_QUEUED,  /* asked, not yet taken by the provider */
    MESHCORE_ACTION_RUNNING, /* taken: on air, or listening for replies */
    MESHCORE_ACTION_FAILED   /* the last request failed (e.g. no radio module) */
} meshcore_action_state_t;

/* 1.2.0: remote administration of a repeater (or a room server) from its
 * node sheet: a login with its admin password (CMD_SEND_LOGIN, the answer
 * says whether the rights are an admin's), then text commands of its
 * console (CMD_SEND_TXT_MSG of type CLI, as the MeshCore apps send them:
 * "ver", "neighbors", "set name …", "clock sync", "reboot"…), each answered
 * by a text message of the same type. One node at a time; the lines of the
 * console (command and answer) are kept for the session, the newest last. */
#define MESHCORE_MODEL_ADMIN_COMMAND_SIZE 128U /* a console line + NUL */
#define MESHCORE_MODEL_ADMIN_REPLY_SIZE 168U   /* an answer (a MeshCore text) + NUL */
#define MESHCORE_MODEL_ADMIN_LINES 16U
typedef enum {
    MESHCORE_ADMIN_FAIL_NONE,
    MESHCORE_ADMIN_FAIL_NO_ANSWER,   /* sent, no answer in time */
    MESHCORE_ADMIN_FAIL_REFUSED,     /* wrong password */
    MESHCORE_ADMIN_FAIL_NOT_ADMIN,   /* logged in, but as a guest (its guest password) */
    MESHCORE_ADMIN_FAIL_NOT_CONTACT, /* not in the radio's contacts */
    MESHCORE_ADMIN_FAIL_NO_RADIO
} meshcore_admin_failure_t;
typedef struct {
    char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
    char reply[MESHCORE_MODEL_ADMIN_REPLY_SIZE];
    bool answered, failed; /* failed: no answer in time */
    uint32_t sent_ms, answered_ms;
} meshcore_admin_line_t;
typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX]; /* node of the session, zeros: none */
    bool logged_in;                         /* admin rights granted */
    meshcore_action_state_t state;          /* the login or the command asked */
    bool login;                             /* what is asked: a login, else a command */
    char password[MESHCORE_MODEL_PASSWORD_SIZE]; /* until taken by the provider */
    meshcore_admin_failure_t failure;       /* of the last login or command */
    meshcore_admin_line_t lines[MESHCORE_MODEL_ADMIN_LINES];
    size_t line_count;                      /* oldest first */
} meshcore_admin_t;

/* Reply to a discovery (zero-hop CONTROL request): a node in direct range. */
typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    char name[MESHCORE_MODEL_NAME_SIZE]; /* may be empty */
    meshcore_node_type_t type;
    int16_t snr_tenth_db; /* as received by this node */
    uint32_t time_ms;
} meshcore_discovered_t;

/* 0.9.49: a repeater's RepeaterStats (REQ_TYPE_GET_STATUS), every field. */
typedef struct {
    uint16_t battery_mv, tx_queue;
    int16_t noise_floor_dbm, last_rssi_dbm, last_snr_quarter_db;
    uint32_t received, sent, airtime_s, uptime_s;
    uint32_t sent_flood, sent_direct, received_flood, received_direct;
    uint16_t errors, direct_dups, flood_dups;
    uint32_t rx_airtime_s, receive_errors;
    bool has_extended; /* the fields after uptime (older firmwares stop there) */
} meshcore_repeater_stats_t;

/* A node the repeater hears (REQ_TYPE_GET_NEIGHBOURS). */
typedef struct {
    uint8_t prefix[MESHCORE_MODEL_KEY_PREFIX];
    uint32_t heard_s_ago;
    int8_t snr_quarter_db;
} meshcore_neighbour_t;

typedef enum {
    MESHCORE_GUEST_UNTRIED = 0,
    MESHCORE_GUEST_ACCEPTED,
    MESHCORE_GUEST_REFUSED,
} meshcore_guest_t;

/* 0.9.49: everything learned of a repeater, room or sensor: from its
 * adverts (name, position), the radio's records (route), and an inquiry
 * after DISCOVER (owner, firmware, clock, status, neighbours). Kept across
 * restarts; the oldest leaves first when full. */
typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    meshcore_node_type_t type;
    char name[MESHCORE_MODEL_NAME_SIZE];       /* its own (advert, owner answer) */
    bool has_location;                         /* last position it advertised */
    int32_t latitude_e6, longitude_e6;
    uint32_t learned_epoch;                    /* last time anything was learned (wall clock) */
    uint32_t inquired_epoch;                   /* last inquiry, 0 never */
    bool kept;                                 /* in the radio's contacts at the last inquiry */
    bool has_full_key;
    uint8_t full_key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    char firmware[MESHCORE_MODEL_FIRMWARE_SIZE];
    char owner[MESHCORE_MODEL_OWNER_SIZE];     /* the owner's text, lines joined by " / " */
    bool has_clock;
    int32_t clock_offset_s;                    /* its clock minus ours */
    uint8_t features;                          /* ANON_REQ_TYPE_BASIC: bridge, no forwarding */
    bool has_advert_path;                      /* the radio's advert cache: hops, when */
    uint8_t advert_path_len;
    uint32_t advert_epoch;
    meshcore_guest_t guest;
    bool has_stats;
    uint32_t stats_epoch;
    meshcore_repeater_stats_t stats;
    bool has_neighbours;
    uint16_t neighbour_total;                  /* all it hears; the strongest are listed */
    uint8_t neighbour_count;
    meshcore_neighbour_t neighbours[MESHCORE_MODEL_MAX_NEIGHBOURS];
} meshcore_node_details_t;

/* Automatic addition of the nodes heard to the radio's contacts, as the
 * companion firmware does it (NodePrefs): manual_add_contacts set by
 * CMD_SET_OTHER_PARAMS, autoadd_config and autoadd_max_hops by
 * CMD_SET_AUTOADD_CONFIG (58). Not manual: every type is added; manual:
 * only the types whose bit is set. max_hops 0: no limit, N: up to N-1 hops.
 * The radio adds a node when it hears its advert; CORE5 also adds, the same
 * way, a node that replied to Discover (CMD_ADD_UPDATE_CONTACT), named
 * when its first advert arrives. */
#define MESHCORE_AUTOADD_OVERWRITE_OLDEST 0x01U /* full: replace the oldest non-favourite */
#define MESHCORE_AUTOADD_CHAT 0x02U
#define MESHCORE_AUTOADD_REPEATER 0x04U
#define MESHCORE_AUTOADD_ROOM 0x08U
#define MESHCORE_AUTOADD_SENSOR 0x10U
#define MESHCORE_AUTOADD_ALL_TYPES (MESHCORE_AUTOADD_CHAT | MESHCORE_AUTOADD_REPEATER | MESHCORE_AUTOADD_ROOM | MESHCORE_AUTOADD_SENSOR)
typedef struct {
    bool manual;
    uint8_t config;   /* MESHCORE_AUTOADD_* bits */
    uint8_t max_hops; /* 0..64 */
} meshcore_autoadd_t;

/* Radio survey of the C6L (CMD_GET_STATS, STATS_TYPE_RADIO, protocol 8+). */
typedef struct {
    int16_t noise_floor_dbm;   /* background noise the radio measures */
    int8_t last_rssi_dbm;      /* last packet received */
    int8_t last_snr_quarter_db; /* last packet, in 0.25 dB */
    uint32_t tx_air_s, rx_air_s; /* time on air since the radio started */
    uint32_t time_ms;          /* when it was read (provider clock) */
} meshcore_radio_stats_t;

/* Position the radio puts in its adverts: advert_loc_policy of
 * CMD_SET_OTHER_PARAMS (0 none, 1 share) and CMD_SET_ADVERT_LATLON. The
 * companion firmware has no approximate mode: CORE5 rounds before sending. */
typedef struct {
    bool share;
    int32_t latitude_e6, longitude_e6;
} meshcore_advert_location_t;

/* Size of the node identifiers this radio puts in the paths of the packets
 * it sends (CMD_SET_PATH_HASH_MODE, firmware 1.14+): mode 0, 1, 2 for 1, 2,
 * 3 bytes. Longer ones collide less; older repeaters only pass 1 byte on. */
#define MESHCORE_PATH_HASH_MODES 3U

/* 0.9.44: a name the user gave a node, kept by CORE5 only (the radio
 * rewrites a contact's name at each of its adverts). */
typedef struct {
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    char name[MESHCORE_MODEL_NAME_SIZE];
} meshcore_alias_t;

typedef struct meshcore_model meshcore_model_t;
/* Called synchronously after each change, with the new revision. */
typedef void (*meshcore_model_listener_t)(const meshcore_model_t *model, void *user_data);

struct meshcore_model {
    /* Fields are private: use the functions below. */
    uint32_t revision;
    bool simulated;
    meshcore_link_state_t link;
    bool has_radio;
    meshcore_radio_config_t radio;
    char self_name[MESHCORE_MODEL_NAME_SIZE];
    meshcore_device_status_t device;
    bool wifi_owned;          /* Wi-Fi fields come from the Wi-Fi manager */
    meshcore_wifi_state_t own_wifi;
    bool own_has_rssi;
    int8_t own_rssi;
    uint32_t now_ms;          /* provider clock, for ages shown in the UI */
    bool has_now;
    uint32_t self_advert_ms;  /* last advert sent by this node */
    bool has_self_advert;
    meshcore_advert_scope_t self_advert_scope; /* of the last advert asked by the user */
    bool has_self_advert_scope;
    meshcore_action_state_t advert_state, discovery_state;
    meshcore_advert_scope_t advert_scope;      /* of the queued or running advert */
    uint32_t discovery_started_ms;
    bool has_discovery;                        /* a discovery has completed */
    meshcore_discovered_t discovered[MESHCORE_MODEL_MAX_DISCOVERED];
    size_t discovered_count;
    meshcore_node_details_t details[MESHCORE_MODEL_MAX_DETAILS]; /* 0.9.49 */
    size_t detail_count;
    uint32_t detail_generation;   /* changes with every detail learned */
    uint32_t wall_epoch;          /* wall clock for learned_epoch (0: unknown) */
    uint32_t wall_epoch_ms;
    bool inquiring;               /* the provider is asking the nodes found */
    size_t inquiry_done, inquiry_total;
    uint8_t channels;         /* configured channels, public one included */
    bool has_channels;
    meshcore_autoadd_t autoadd;
    bool autoadd_queued;      /* to be applied by the provider */
    uint8_t self_key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    bool has_self_key;
    meshcore_action_state_t channel_state; /* channel being added */
    char channel_name[MESHCORE_MODEL_NAME_SIZE];
    uint8_t channel_secret[MESHCORE_MODEL_CHANNEL_SECRET];
    uint8_t channel_slot;
    meshcore_action_state_t contact_state; /* contact being added (scanned QR) */
    meshcore_action_state_t name_state;    /* new name of this node, being set */
    meshcore_action_state_t radio_state;   /* radio settings, being set */
    meshcore_radio_config_t radio_request;
    meshcore_action_state_t purge_state;   /* inactive contacts, being removed */
    uint8_t purge_keys[MESHCORE_MODEL_MAX_NODES][MESHCORE_MODEL_KEY_PREFIX];
    size_t purge_count;
    meshcore_action_state_t remove_state;  /* conversation being deleted */
    meshcore_action_state_t status_state;  /* status / telemetry asked to a node */
    uint8_t status_key[MESHCORE_MODEL_KEY_PREFIX];
    meshcore_node_status_t status;          /* last answer */
    bool has_status;
    meshcore_status_failure_t status_failure; /* why the last request failed */
    meshcore_action_state_t trace_state;    /* trace-route asked from a node sheet (0.9.14) */
    uint8_t trace_key[MESHCORE_MODEL_KEY_PREFIX];
    meshcore_trace_t trace;                 /* last answer */
    bool has_trace;
    meshcore_trace_failure_t trace_failure;
    meshcore_action_state_t login_state;   /* login to a room */
    uint8_t login_key[MESHCORE_MODEL_KEY_PREFIX];
    char login_password[MESHCORE_MODEL_PASSWORD_SIZE];
    meshcore_conversation_type_t remove_type;
    uint8_t remove_key[MESHCORE_MODEL_KEY_PREFIX]; /* contact of a DM or room */
    uint8_t remove_channel;                        /* slot of a channel */
    char name_request[MESHCORE_MODEL_NAME_SIZE];
    char contact_name[MESHCORE_MODEL_NAME_SIZE];
    uint8_t contact_key[MESHCORE_MODEL_PUBLIC_KEY_SIZE];
    meshcore_node_type_t contact_type;
    bool contact_adopt;       /* contact_key holds only the prefix (request_adopt) */
    uint8_t path_hash_mode;   /* the radio's */
    bool has_path_hash_mode;
    meshcore_action_state_t path_hash_state;
    uint8_t path_hash_request;
    meshcore_advert_location_t advert_location; /* the radio's */
    bool has_advert_location;
    meshcore_action_state_t advert_location_state;
    meshcore_advert_location_t advert_location_request;
    meshcore_action_state_t favourite_state; /* favourite mark being set */
    uint8_t favourite_key[MESHCORE_MODEL_KEY_PREFIX];
    bool favourite_request;
    meshcore_radio_stats_t radio_stats;
    bool has_radio_stats;
    meshcore_action_state_t radio_stats_state;
    meshcore_admin_t admin;   /* 1.2.0: remote administration of a node */
    uint32_t new_contacts;    /* nodes heard for the first time, since start */
    uint8_t new_contact_key[MESHCORE_MODEL_KEY_PREFIX];
    meshcore_node_t nodes[MESHCORE_MODEL_MAX_NODES];
    uint32_t heard_order[MESHCORE_MODEL_MAX_NODES]; /* wrap-free recency */
    meshcore_alias_t aliases[MESHCORE_MODEL_MAX_ALIASES]; /* 0.9.44, also for nodes not heard now */
    size_t alias_count;
    uint32_t alias_generation; /* changes with every alias set or removed */
    uint32_t heard_counter;
    size_t node_count;
    meshcore_conversation_t conversations[MESHCORE_MODEL_MAX_CONVERSATIONS];
    size_t conversation_count;
    uint32_t message_counter;  /* last message id */
    uint32_t activity_counter;
    meshcore_event_t events[MESHCORE_MODEL_MAX_EVENTS];
    size_t event_next, event_count;
    struct {
        meshcore_model_listener_t callback;
        void *user_data;
    } listeners[MESHCORE_MODEL_MAX_LISTENERS];
    unsigned int notify_depth;
};

/* ---- 0.9.49: details of repeaters, rooms and sensors ------------------------------------ */
size_t meshcore_model_detail_count(const meshcore_model_t *model);
const meshcore_node_details_t *meshcore_model_detail_at(const meshcore_model_t *model, size_t index);
const meshcore_node_details_t *meshcore_model_details(const meshcore_model_t *model, const uint8_t *key);
/* The entry of key, created if create (the oldest leaves when full), or NULL.
 * Change it, then meshcore_model_details_changed. Not during a notify. */
meshcore_node_details_t *meshcore_model_details_edit(meshcore_model_t *model, const uint8_t *key, bool create);
/* Bumps the generation; a node shown without a name or a position takes
 * them from its details; notifies. */
void meshcore_model_details_changed(meshcore_model_t *model, const uint8_t *key);
uint32_t meshcore_model_detail_generation(const meshcore_model_t *model);
/* Files read back (no notify per entry): replaces everything. */
void meshcore_model_clear_details(meshcore_model_t *model);
/* Wall clock for the details' dates (seconds since 1970 at now_ms). */
void meshcore_model_set_wall_clock(meshcore_model_t *model, uint32_t epoch, uint32_t now_ms);
uint32_t meshcore_model_wall_epoch(const meshcore_model_t *model, uint32_t now_ms); /* 0: unknown */
/* The provider asking the nodes found (done of total); total 0 ends it. */
void meshcore_model_set_inquiry(meshcore_model_t *model, size_t done, size_t total);
bool meshcore_model_inquiry(const meshcore_model_t *model, size_t *done, size_t *total);

/* ---- Stage 2 options (0.8.0): each one an official companion command. ---- */
/* From the radio (DEVICE_INFO, SELF_INFO); no notify when unchanged. */
bool meshcore_model_set_path_hash_mode(meshcore_model_t *model, uint8_t mode);
bool meshcore_model_set_advert_location(meshcore_model_t *model, const meshcore_advert_location_t *location);
/* False when unknown (older firmware, no radio). */
bool meshcore_model_path_hash_mode(const meshcore_model_t *model, uint8_t *mode);
const meshcore_advert_location_t *meshcore_model_advert_location(const meshcore_model_t *model); /* NULL: unknown */
/* Requests, taken by the provider, then its result. */
bool meshcore_model_request_path_hash_mode(meshcore_model_t *model, uint8_t mode);
bool meshcore_model_take_path_hash_mode(meshcore_model_t *model, uint8_t *mode);
bool meshcore_model_path_hash_result(meshcore_model_t *model, bool stored);
meshcore_action_state_t meshcore_model_path_hash_state(const meshcore_model_t *model);
/* Coordinates checked (±90 / ±180 degrees); none sent when share is false. */
bool meshcore_model_request_advert_location(meshcore_model_t *model, const meshcore_advert_location_t *location);
bool meshcore_model_take_advert_location(meshcore_model_t *model, meshcore_advert_location_t *location);
bool meshcore_model_advert_location_result(meshcore_model_t *model, bool stored);
meshcore_action_state_t meshcore_model_advert_location_state(const meshcore_model_t *model);
/* Favourite mark of a contact of the radio (not a pending node). */
bool meshcore_model_request_favourite(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                      bool favourite);
bool meshcore_model_take_favourite(meshcore_model_t *model, uint8_t key[MESHCORE_MODEL_KEY_PREFIX], bool *favourite);
bool meshcore_model_favourite_result(meshcore_model_t *model, bool stored);
meshcore_action_state_t meshcore_model_favourite_state(const meshcore_model_t *model);
/* Radio survey: asked by the screen showing it, read by the provider. */
bool meshcore_model_request_radio_stats(meshcore_model_t *model);
bool meshcore_model_take_radio_stats(meshcore_model_t *model);
/* stats NULL: the radio could not answer (older firmware). */
bool meshcore_model_radio_stats_result(meshcore_model_t *model, const meshcore_radio_stats_t *stats);
const meshcore_radio_stats_t *meshcore_model_radio_stats(const meshcore_model_t *model); /* NULL: none yet */
meshcore_action_state_t meshcore_model_radio_stats_state(const meshcore_model_t *model);
/* A node heard for the first time: counted, an event, its key kept. */
bool meshcore_model_new_contact(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                uint32_t now_ms);
uint32_t meshcore_model_new_contact_count(const meshcore_model_t *model);
const uint8_t *meshcore_model_last_new_contact(const meshcore_model_t *model); /* NULL: none */

/* Empty model: disconnected, no radio configuration, no nodes, not
 * simulated; auto-add of every node type, queued for the provider. */
void meshcore_model_init(meshcore_model_t *model);
/* Clears data but keeps listeners; notifies once. */
void meshcore_model_clear(meshcore_model_t *model);

/* Listeners: at most MESHCORE_MODEL_MAX_LISTENERS; duplicates are rejected.
 * A listener must not modify the model (nested writes are refused). */
bool meshcore_model_subscribe(meshcore_model_t *model, meshcore_model_listener_t callback, void *user_data);
bool meshcore_model_unsubscribe(meshcore_model_t *model, meshcore_model_listener_t callback, void *user_data);

/* Writers. Each validates completely before changing anything, returns false
 * on invalid input or when called from a listener, and notifies on success. */
bool meshcore_model_set_simulated(meshcore_model_t *model, bool simulated);
bool meshcore_model_set_self_name(meshcore_model_t *model, const char *name);
bool meshcore_model_set_radio(meshcore_model_t *model, const meshcore_radio_config_t *radio);
bool meshcore_model_clear_radio(meshcore_model_t *model);
/* Notifies only when a displayed value actually changes. */
bool meshcore_model_set_device(meshcore_model_t *model, const meshcore_device_status_t *device);
/* The Wi-Fi manager owns the Wi-Fi fields from now on: set_device keeps
 * these values (the status bar shows the real Wi-Fi). */
bool meshcore_model_set_wifi(meshcore_model_t *model, meshcore_wifi_state_t wifi, bool has_rssi, int8_t rssi_dbm);
/* Records a MESHCORE_EVENT_LINK when the state actually changes. */
bool meshcore_model_set_link(meshcore_model_t *model, meshcore_link_state_t link, uint32_t now_ms);
/* Inserts or updates a node by key and records an advert event. When full,
 * the node with the oldest reception time is replaced. */
bool meshcore_model_heard_node(meshcore_model_t *model, const meshcore_node_t *node);
/* 0.9.44: the name of a known node as the radio's contact record gives it
 * (found by DISCOVER, or renamed by its owner); true only when it changed. */
bool meshcore_model_set_node_name(meshcore_model_t *model, const uint8_t *key, const char *name);

/* 0.9.44: names given by the user, by key prefix. Never sent to the radio:
 * MeshCore rewrites a contact's name at each of its adverts. The user's name
 * comes first everywhere; the advertised name stays in node->name.
 * set: NULL or "" removes it; false when unchanged, invalid or full. */
bool meshcore_model_set_alias(meshcore_model_t *model, const uint8_t *key, const char *name);
/* The user's name for key, NULL when none. */
const char *meshcore_model_alias(const meshcore_model_t *model, const uint8_t *key);
size_t meshcore_model_alias_count(const meshcore_model_t *model);
const meshcore_alias_t *meshcore_model_alias_at(const meshcore_model_t *model, size_t index);
uint32_t meshcore_model_alias_generation(const meshcore_model_t *model);
/* Forgets them all (emergency wipe, restore replacing them). */
void meshcore_model_clear_aliases(meshcore_model_t *model);
/* The name to show for a node: the user's, else the advertised one (may be
 * ""). */
const char *meshcore_model_node_name(const meshcore_model_t *model, const meshcore_node_t *node);
/* The title of a conversation: for a DM or room, the user's name of its
 * node, else the node's advertised name, else the name it was made with;
 * a channel's own name. */
const char *meshcore_model_conversation_name(const meshcore_model_t *model, const meshcore_conversation_t *conversation);
/* A channel message's sender (a name only): the user's name of the node
 * that advertises that name, else the name itself. */
const char *meshcore_model_sender_name(const meshcore_model_t *model, const char *sender);
/* Provider clock. Stored on every call; listeners are notified only when it
 * crosses a 10 s step, enough for ages shown in minutes. */
bool meshcore_model_set_time(meshcore_model_t *model, uint32_t now_ms);
/* This node announced itself at time_ms. */
bool meshcore_model_set_self_advert(meshcore_model_t *model, uint32_t time_ms);

/* User actions. Requests are refused while the same action is queued or
 * running. The provider takes them, then reports the outcome. */
bool meshcore_model_request_advert(meshcore_model_t *model, meshcore_advert_scope_t scope);
bool meshcore_model_take_advert(meshcore_model_t *model, meshcore_advert_scope_t *scope);
/* Sent: records it as the last own advert (time and scope). */
bool meshcore_model_advert_result(meshcore_model_t *model, bool sent, uint32_t now_ms);
/* Starts a new discovery: the previous replies are forgotten. Allowed while
 * one runs (on the move, the user discovers again): it is queued anew and
 * the provider restarts it; refused only while one is already queued. */
bool meshcore_model_request_discovery(meshcore_model_t *model);
bool meshcore_model_take_discovery(meshcore_model_t *model, uint32_t now_ms);
/* A reply while running; name may be NULL or empty. A node replying again
 * updates its entry. Refused when the list is full. A node already known is
 * marked heard now, with this SNR (its RSSI is kept). An unknown one joins
 * the nodes, without a name until its advert arrives: as a contact when
 * auto-add allows its type (zero hop), as pending otherwise.
 * Only repeaters and sensors answer a discovery (simple_repeater and
 * simple_sensor firmwares); companions and room servers do not. */
bool meshcore_model_discovery_reply(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                    const char *name, meshcore_node_type_t type, int snr_tenth_db, uint32_t now_ms);
bool meshcore_model_end_discovery(meshcore_model_t *model, bool completed, uint32_t now_ms);
/* Number of configured channels, public channel included. */
bool meshcore_model_set_channel_count(meshcore_model_t *model, uint8_t channels);
/* Full public key of this node (SELF_INFO), for the contact QR code. */
bool meshcore_model_set_self_key(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE]);

/* Auto-add setting (Options): stored and queued for the provider, which
 * sends it to the radio. config keeps known bits only; max_hops <= 64. */
bool meshcore_model_set_autoadd(meshcore_model_t *model, const meshcore_autoadd_t *autoadd);
/* Provider side: false when nothing is queued. */
bool meshcore_model_take_autoadd(meshcore_model_t *model, meshcore_autoadd_t *autoadd);
/* What the radio does with a new node of this type heard over hops hops
 * (shouldAutoAddContactType + hop limit of the companion firmware). */
bool meshcore_model_autoadd_allows(const meshcore_model_t *model, meshcore_node_type_t type, unsigned int hops);

/* Channels. A request adds a channel to the radio (CMD_SET_CHANNEL) in the
 * lowest slot no channel conversation uses. Refused while one is queued or
 * running, for an invalid name (meshcore_channel_name_valid), an all-zero
 * secret, a secret already used by a channel, or when no conversation is
 * free. On success the channel conversation is added, with its secret. */
bool meshcore_model_request_channel(meshcore_model_t *model, const char *name,
                                    const uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET]);
bool meshcore_model_take_channel(meshcore_model_t *model, char name[MESHCORE_MODEL_NAME_SIZE],
                                 uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET], uint8_t *slot);
/* conversation (may be NULL) receives the new conversation on success. */
bool meshcore_model_channel_result(meshcore_model_t *model, bool added, size_t *conversation);
/* Contacts added by hand (a scanned QR code): the radio stores it with
 * CMD_ADD_UPDATE_CONTACT (full public key, type, name, no path yet). Refused
 * while one is queued or running, for an invalid or empty name, a type
 * outside CHAT..SENSOR, an all-zero key or this node's own key. On success
 * the node is in the list (a contact, not pending), named, marked heard at
 * now_ms; an existing one with the same key is updated. */
bool meshcore_model_request_contact(meshcore_model_t *model, const char *name,
                                    const uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE], meshcore_node_type_t type);
bool meshcore_model_take_contact(meshcore_model_t *model, char name[MESHCORE_MODEL_NAME_SIZE],
                                 uint8_t key[MESHCORE_MODEL_PUBLIC_KEY_SIZE], meshcore_node_type_t *type);
bool meshcore_model_contact_result(meshcore_model_t *model, bool added, uint32_t now_ms);
/* A node heard but not kept by the radio (pending: auto-add off for its
 * type) added to its contacts (0.8.2), through the same request: the
 * provider knows the full key from the advert. Refused for an unknown node,
 * one already a contact, one without a name yet, or while a contact
 * request is queued or running. */
bool meshcore_model_request_adopt(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
/* Provider: the request taken holds only the key prefix (an adoption). */
bool meshcore_model_contact_adopting(const meshcore_model_t *model);
meshcore_action_state_t meshcore_model_contact_state(const meshcore_model_t *model);
/* New name of this node, from Options: sent to the radio as
 * CMD_SET_ADVERT_NAME, carried by the next adverts. Refused while one is
 * queued or running, for an invalid or empty name, or the current name.
 * On success the model's own name becomes it (status bar, MON QR...). */
bool meshcore_model_request_name(meshcore_model_t *model, const char *name);
bool meshcore_model_take_name(meshcore_model_t *model, char name[MESHCORE_MODEL_NAME_SIZE]);
bool meshcore_model_name_result(meshcore_model_t *model, bool stored);
meshcore_action_state_t meshcore_model_name_state(const meshcore_model_t *model);
/* Radio settings from Options > Système > Radio et MeshCore, as the
 * companion protocol sends them: CMD_SET_RADIO_PARAMS (11: frequency,
 * bandwidth, spreading factor, coding rate) then CMD_SET_RADIO_TX_POWER
 * (12) when has_tx_power. Refused while one is queued or running, or for a
 * configuration meshcore_model_radio_valid() refuses. On success the
 * model's radio becomes it (home cards, Options). Every node of a mesh must
 * share frequency, bandwidth, SF and CR to hear each other. */
bool meshcore_model_request_radio(meshcore_model_t *model, const meshcore_radio_config_t *radio);
bool meshcore_model_take_radio(meshcore_model_t *model, meshcore_radio_config_t *radio);
bool meshcore_model_radio_result(meshcore_model_t *model, bool stored);
meshcore_action_state_t meshcore_model_radio_state(const meshcore_model_t *model);
/* Contacts not heard for at least age_ms: radio contacts (not pending)
 * without a conversation (a DM or a room keeps its contact). count: how
 * many now; request: the provider removes each one from the radio
 * (CMD_REMOVE_CONTACT), then the result takes them out of the list.
 * Refused while one is queued or running, or when there is none. */
size_t meshcore_model_purge_count(const meshcore_model_t *model, uint32_t age_ms, uint32_t now_ms);
bool meshcore_model_request_purge(meshcore_model_t *model, uint32_t age_ms, uint32_t now_ms);
/* Emergency wipe (0.9.21): every node, favourites and those with a
 * conversation included, through the same purge (the radio removes the
 * contacts it keeps; the others leave the model). False when there is none
 * or a purge already runs. */
bool meshcore_model_request_wipe(meshcore_model_t *model);
/* Provider side: the key prefixes to remove (at most max), their count. */
bool meshcore_model_take_purge(meshcore_model_t *model, uint8_t keys[][MESHCORE_MODEL_KEY_PREFIX], size_t max,
                               size_t *count);
bool meshcore_model_purge_result(meshcore_model_t *model, bool removed);
meshcore_action_state_t meshcore_model_purge_state(const meshcore_model_t *model);
/* Status of a repeater (CMD_SEND_STATUS_REQ) or telemetry of a sensor
 * (CMD_SEND_TELEMETRY_REQ), asked from its node sheet. Refused while one is
 * queued or running, or for a node that is neither. The answer replaces the
 * previous one (meshcore_model_node_status). */
bool meshcore_model_request_status(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
bool meshcore_model_take_status(meshcore_model_t *model, uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                meshcore_node_type_t *type);
bool meshcore_model_status_result(meshcore_model_t *model, const meshcore_node_status_t *status, uint32_t now_ms);
meshcore_action_state_t meshcore_model_status_state(const meshcore_model_t *model);
/* Provider: the running request failed for this reason (status_result with
 * NULL means MESHCORE_STATUS_FAIL_NO_ANSWER). */
bool meshcore_model_status_failed(meshcore_model_t *model, meshcore_status_failure_t reason);
meshcore_status_failure_t meshcore_model_status_failure(const meshcore_model_t *model);
/* Trace-route to a node of the radio's contacts (0.9.14), from its sheet.
 * Refused while one is queued or running. */
bool meshcore_model_request_trace(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
bool meshcore_model_take_trace(meshcore_model_t *model, uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
/* The hops a trace to node goes through (0.9.14): the route to it, the node
 * if it is a repeater (only repeaters pass a trace on), and the way back;
 * *hash_size 1 or 2 bytes per hop (a 3-byte route is cut to 2: they are key
 * prefixes either way). Returns the count, 0 with *failure set if none. */
size_t meshcore_model_trace_plan(const meshcore_node_t *node, uint8_t hashes[MESHCORE_MODEL_TRACE_HOPS][2],
                                 uint8_t *hash_size, meshcore_trace_failure_t *failure);
/* Provider: the answer (NULL: failed for that reason). */
bool meshcore_model_trace_result(meshcore_model_t *model, const meshcore_trace_t *trace,
                                 meshcore_trace_failure_t reason, uint32_t now_ms);
meshcore_action_state_t meshcore_model_trace_state(const meshcore_model_t *model);
meshcore_trace_failure_t meshcore_model_trace_failure(const meshcore_model_t *model);
/* Last trace of that node, NULL if none. */
const meshcore_trace_t *meshcore_model_node_trace(const meshcore_model_t *model,
                                                  const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
/* Provider: the route the radio keeps to a known node changed (0.9.14);
 * only the route fields of route are read. */
bool meshcore_model_set_node_route(meshcore_model_t *model, const meshcore_node_t *route);
/* Provider: this contact was just heard (advert, 0.9.14): its DMs that were
 * not received after every attempt are sent again, once. */
void meshcore_model_contact_heard(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                  uint32_t now_ms);
/* Last answer of that node, NULL if none. */
const meshcore_node_status_t *meshcore_model_node_status(const meshcore_model_t *model,
                                                         const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
/* Login to a room server (CMD_SEND_LOGIN): password of at most 15 bytes,
 * empty for the guest access. On success the conversation is logged in;
 * MeshCore rooms answer the login, refused passwords fail. */
bool meshcore_model_request_login(meshcore_model_t *model, size_t conversation, const char *password);
bool meshcore_model_take_login(meshcore_model_t *model, uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                               char password[MESHCORE_MODEL_PASSWORD_SIZE]);
bool meshcore_model_login_result(meshcore_model_t *model, bool accepted);
/* Login state known by the provider (a session kept by the radio). */
bool meshcore_model_set_logged_in(meshcore_model_t *model, size_t conversation, bool logged_in);
meshcore_action_state_t meshcore_model_login_state(const meshcore_model_t *model);
/* 1.2.0: remote administration (meshcore_admin_t). admin_login opens a
 * session on a repeater or a room server (another node ends the one before,
 * and its console lines); password of at most 15 bytes. admin_command sends
 * a console line once logged in (trimmed, 1 to 127 bytes, one line). Both
 * refused while one is queued or running. */
bool meshcore_model_admin_login(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                const char *password);
bool meshcore_model_admin_command(meshcore_model_t *model, const char *command);
/* Ends the session (the radio forgets nothing: the next login is asked again). */
void meshcore_model_admin_logout(meshcore_model_t *model);
const meshcore_admin_t *meshcore_model_admin(const meshcore_model_t *model);
/* Provider: what is asked (login: password filled, wiped in the model; else
 * command filled with the last line's). */
bool meshcore_model_take_admin(meshcore_model_t *model, uint8_t key[MESHCORE_MODEL_KEY_PREFIX], bool *login,
                               char password[MESHCORE_MODEL_PASSWORD_SIZE],
                               char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE]);
/* Provider: the login answered (admin: the rights are an admin's) or failed. */
bool meshcore_model_admin_login_result(meshcore_model_t *model, meshcore_admin_failure_t failure);
/* Provider: a console answer from key (a CLI text message), any time; it
 * answers the command waiting, else it is added as a line of its own. False
 * when key is not the node of the session. */
bool meshcore_model_admin_reply(meshcore_model_t *model, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX],
                                const char *text, uint32_t now_ms);
/* Provider: the command got no answer in time (or could not be sent). */
bool meshcore_model_admin_failed(meshcore_model_t *model, meshcore_admin_failure_t failure);

/* Conversation of a contact (DM for a client, room for a room server),
 * added when missing; false for other types or a full list. */
bool meshcore_model_contact_conversation(meshcore_model_t *model, const meshcore_node_t *node, size_t *conversation);
/* Deletes a conversation for good (long press in Messages):
 *   channel  → its slot is emptied on the radio (CMD_SET_CHANNEL, empty name,
 *              zero key);
 *   DM, room → the contact leaves the radio (CMD_REMOVE_CONTACT, full key
 *              found by the provider from the prefix) and the node list.
 * The conversation and its history go only when the radio confirms; it is
 * found again by its channel slot or contact key, indexes may have moved.
 * Refused while one is queued or running. */
bool meshcore_model_request_remove(meshcore_model_t *model, size_t conversation);
bool meshcore_model_take_remove(meshcore_model_t *model, meshcore_conversation_type_t *type,
                                uint8_t key[MESHCORE_MODEL_KEY_PREFIX], uint8_t *channel);
bool meshcore_model_remove_result(meshcore_model_t *model, bool removed);
meshcore_action_state_t meshcore_model_remove_state(const meshcore_model_t *model);
/* Key of a channel conversation the provider read from the radio. */
bool meshcore_model_set_channel_secret(meshcore_model_t *model, size_t conversation,
                                       const uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET]);
/* Marks every conversation as read. */
bool meshcore_model_mark_read(meshcore_model_t *model);
/* Records a message event about a known or unknown node (key may be NULL).
 * Event log only: messages themselves go through the functions below. */
bool meshcore_model_push_event(meshcore_model_t *model, meshcore_event_type_t type, const uint8_t *key,
                               uint32_t now_ms);

/* Conversations are never removed; their index is their identifier.
 * key is required for a DM or room (unique per contact) and ignored for a
 * channel, whose channel index must be unique. index may be NULL. */
bool meshcore_model_add_conversation(meshcore_model_t *model, meshcore_conversation_type_t type, const char *name,
                                     const uint8_t *key, uint8_t channel, size_t *index);
/* Incoming message: sender is required in a channel or room (who wrote it),
 * ignored in a DM. hops < 0 means unknown. Counts one unread message and
 * records MESHCORE_EVENT_MESSAGE_RECEIVED. When full, the oldest message of
 * the conversation is dropped. */
bool meshcore_model_receive_message(meshcore_model_t *model, size_t conversation, const char *sender,
                                    const char *text, int hops, uint32_t now_ms);
/* The same, with what the radio said of it (reception may be NULL); its id
 * in *id (may be NULL). 0.9.44. */
bool meshcore_model_receive_message_with(meshcore_model_t *model, size_t conversation, const char *sender,
                                         const char *text, int hops, const meshcore_reception_t *reception,
                                         uint32_t now_ms, uint32_t *id);
/* Provider (0.9.44): a copy of a received message's packet heard in the
 * radio's receive log: hash_count repeaters of hash_size bytes (0: heard
 * straight from the sender), SNR x 4, RSSI (dBm). Counts the copy, keeps a
 * path not kept yet (MESHCORE_MODEL_RELAY_PATHS at most), the packet hash
 * and the first RSSI. False for an unknown or outgoing message. */
bool meshcore_model_message_copy(meshcore_model_t *model, uint32_t id, uint32_t packet_hash, const uint8_t *path,
                                  uint8_t hash_size, uint8_t hash_count, int8_t snr_quarter_db, int8_t rssi);
/* Outgoing message typed by the user: validated against
 * meshcore_model_text_limit(), stored as pending and queued for the provider. */
bool meshcore_model_send_message(meshcore_model_t *model, size_t conversation, const char *text, uint32_t now_ms,
                                 uint32_t *id);
/* Provider side: takes the oldest queued message (clears its queued flag,
 * counts one attempt; no notification). False when nothing is queued. */
bool meshcore_model_take_outgoing(meshcore_model_t *model, uint32_t *id);
/* History (0.9.16, meshcore_history): messages of an earlier session put
 * back at the start of a conversation, oldest first, before the newer ones
 * it may already hold (the oldest dropped past MESHCORE_MODEL_MAX_MESSAGES).
 * Each keeps its status (an outgoing one still pending becomes FAILED), its
 * texts and its epoch; time_ms is computed from now_epoch when known (0:
 * marked undated, see meshcore_model_date_messages). New ids, marked
 * restored (no banner, no sound); no event; unread added to the
 * conversation's (the history passes 0 since 0.9.19). One notification. */
bool meshcore_model_restore_messages(meshcore_model_t *model, size_t conversation, const meshcore_message_t *messages,
                                     size_t count, uint16_t unread, uint32_t now_ms, uint32_t now_epoch);
/* Once the date is known: an epoch for the messages without one, and a
 * time_ms for the undated ones (24 days back at most: the age is kept in an
 * int32 of ms). Notifies only when a time shown changed. */
void meshcore_model_date_messages(meshcore_model_t *model, uint32_t now_ms, uint32_t now_epoch);
#define MESHCORE_MODEL_MAX_AGE_S (24U * 86400U)

/* Provider side, after take_outgoing. Allowed steps:
 *   PENDING -> SENT (transmitted) or FAILED, in any conversation;
 *   PENDING or SENT -> DELIVERED or FAILED, in a DM only (ack or timeout).
 * 0.9.14: a DM that fails before its MESHCORE_MODEL_DM_ATTEMPTS-th send is
 * queued again at once (no event); after the last, it is FAILED and
 * awaiting: meshcore_model_contact_heard sends it again.
 * MeshCore has no read receipt, so nothing goes past DELIVERED. Records
 * MESHCORE_EVENT_MESSAGE_SENT on the final success (SENT outside DMs,
 * DELIVERED in a DM) or MESHCORE_EVENT_MESSAGE_FAILED. */
bool meshcore_model_message_result(meshcore_model_t *model, uint32_t id, meshcore_message_status_t status,
                                   uint32_t now_ms);
/* User side: a FAILED outgoing message becomes pending and queued again,
 * with a full set of attempts (0.9.14).
 * MeshCore cannot edit or recall a message, so this is the only action. */
bool meshcore_model_resend_message(meshcore_model_t *model, uint32_t id, uint32_t now_ms);
/* Removes one message from its conversation (local history only: what the
 * radio sent stays sent). False when not found. */
bool meshcore_model_delete_message(meshcore_model_t *model, uint32_t id);
/* Provider: this outgoing channel message's relays will be recognised (its
 * relays and paths start again from none, at each send). */
bool meshcore_model_relay_tracking(meshcore_model_t *model, uint32_t id);
/* Provider: a relay of it was heard, with its path (hash_count repeaters of
 * hash_size bytes) and SNR x 4. A path already kept only counts. */
bool meshcore_model_relay_heard(meshcore_model_t *model, uint32_t id, const uint8_t *path, uint8_t hash_size,
                                uint8_t hash_count, int8_t snr_quarter_db);
bool meshcore_model_mark_conversation_read(meshcore_model_t *model, size_t conversation);
/* Erases the messages of a conversation on this device only (the other
 * members, and a room server, keep theirs). The conversation stays listed;
 * its unread count drops to 0. Messages still being sent are erased too:
 * the provider then finds no such id and gives up on them. */
bool meshcore_model_clear_conversation(meshcore_model_t *model, size_t conversation);

/* Readers. Pointers stay valid until the next write. */
uint32_t meshcore_model_revision(const meshcore_model_t *model);
bool meshcore_model_is_simulated(const meshcore_model_t *model);
meshcore_link_state_t meshcore_model_link(const meshcore_model_t *model);
const char *meshcore_model_self_name(const meshcore_model_t *model); /* "" if unknown */
/* Never NULL for a valid model; everything unknown after init. */
const meshcore_device_status_t *meshcore_model_device(const meshcore_model_t *model);
const meshcore_radio_config_t *meshcore_model_radio(const meshcore_model_t *model); /* NULL if unknown */
size_t meshcore_model_node_count(const meshcore_model_t *model);
const meshcore_node_t *meshcore_model_node(const meshcore_model_t *model, size_t index);
const meshcore_node_t *meshcore_model_find_node(const meshcore_model_t *model, const uint8_t *key);
size_t meshcore_model_heard_within(const meshcore_model_t *model, uint32_t window_ms, uint32_t now_ms);
/* Node heard most recently (by reception time) that carries signal data, or NULL. */
const meshcore_node_t *meshcore_model_last_signal(const meshcore_model_t *model);
size_t meshcore_model_event_count(const meshcore_model_t *model);
/* False until the provider gave a time. */
bool meshcore_model_now(const meshcore_model_t *model, uint32_t *now_ms);
/* False if this node never announced itself. */
bool meshcore_model_self_advert(const meshcore_model_t *model, uint32_t *time_ms);
/* Scope of the last advert, when the user asked for it; false if none was,
 * or if the device has advertised on its own since (set_self_advert). */
bool meshcore_model_self_advert_scope(const meshcore_model_t *model, meshcore_advert_scope_t *scope);
meshcore_action_state_t meshcore_model_advert_state(const meshcore_model_t *model);
meshcore_action_state_t meshcore_model_discovery_state(const meshcore_model_t *model);
/* True once a discovery has completed; started_ms of the last one (may be NULL). */
bool meshcore_model_discovery_done(const meshcore_model_t *model, uint32_t *started_ms);
size_t meshcore_model_discovered_count(const meshcore_model_t *model);
const meshcore_discovered_t *meshcore_model_discovered(const meshcore_model_t *model, size_t index);
/* Reply of this node in the last (or running) discovery, NULL if none. */
const meshcore_discovered_t *meshcore_model_find_discovered(const meshcore_model_t *model,
                                                            const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
const meshcore_autoadd_t *meshcore_model_autoadd(const meshcore_model_t *model); /* never NULL for a valid model */
const uint8_t *meshcore_model_self_key(const meshcore_model_t *model); /* NULL if unknown */
meshcore_action_state_t meshcore_model_channel_state(const meshcore_model_t *model);
/* Channel conversation using this secret, or false; index may be NULL. */
bool meshcore_model_find_channel(const meshcore_model_t *model, const uint8_t secret[MESHCORE_MODEL_CHANNEL_SECRET],
                                 size_t *index);
/* Unread messages over all conversations. */
unsigned int meshcore_model_unread(const meshcore_model_t *model);
size_t meshcore_model_conversation_count(const meshcore_model_t *model);
const meshcore_conversation_t *meshcore_model_conversation(const meshcore_model_t *model, size_t index);
/* Conversations of one type, and their unread messages. */
size_t meshcore_model_conversation_count_of(const meshcore_model_t *model, meshcore_conversation_type_t type);
unsigned int meshcore_model_unread_of(const meshcore_model_t *model, meshcore_conversation_type_t type);
/* index 0 is the oldest message kept. */
const meshcore_message_t *meshcore_model_message(const meshcore_model_t *model, size_t conversation, size_t index);
/* Finds a message by id; conversation may be NULL. */
const meshcore_message_t *meshcore_model_find_message(const meshcore_model_t *model, uint32_t id,
                                                      size_t *conversation);
/* Local time of day of a message, from the device clock and the provider
 * clock (meshcore_model_set_time); false while either is unknown. days_ago
 * (may be NULL) counts midnights since then: 0 today, 1 yesterday... */
bool meshcore_model_message_clock(const meshcore_model_t *model, const meshcore_message_t *message, uint8_t *hour,
                                  uint8_t *minute, uint32_t *days_ago);
/* Bytes of text the user may send in this conversation: 158 in a DM or room,
 * 160 minus "<own name>: " in a channel; 0 for an invalid conversation. */
size_t meshcore_model_text_limit(const meshcore_model_t *model, size_t conversation);
/* False while the channel count is unknown. */
bool meshcore_model_channel_count(const meshcore_model_t *model, unsigned int *channels);
/* Nodes heard within window_ms whose type is type. */
size_t meshcore_model_heard_type_within(const meshcore_model_t *model, meshcore_node_type_t type, uint32_t window_ms,
                                        uint32_t now_ms);
/* index 0 is the newest event. */
bool meshcore_model_event(const meshcore_model_t *model, size_t index, meshcore_event_t *output);

meshcore_freshness_t meshcore_model_freshness(const meshcore_node_t *node, uint32_t now_ms);
/* Validation helpers, also used by providers before writing. */
bool meshcore_model_radio_valid(const meshcore_radio_config_t *radio);
bool meshcore_model_device_valid(const meshcore_device_status_t *device);
/* Compares meaningful fields only; both must come from the model or be valid. */
bool meshcore_model_device_equal(const meshcore_device_status_t *a, const meshcore_device_status_t *b);
bool meshcore_model_name_valid(const char *name);
/* Message text: non-empty, at most MESHCORE_MODEL_TEXT_MAX bytes of strict UTF-8. */
bool meshcore_model_text_valid(const char *text);
#endif
