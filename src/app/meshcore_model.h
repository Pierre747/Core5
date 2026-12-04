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
#define MESHCORE_MODEL_MAX_NODES 32U
#define MESHCORE_MODEL_MAX_EVENTS 16U
#define MESHCORE_MODEL_MAX_LISTENERS 4U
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
} meshcore_node_t;

typedef enum {
    MESHCORE_EVENT_ADVERT,
    MESHCORE_EVENT_MESSAGE_RECEIVED,
    MESHCORE_EVENT_MESSAGE_SENT,
    MESHCORE_EVENT_MESSAGE_FAILED,
    MESHCORE_EVENT_LINK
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
    uint32_t now_ms;          /* provider clock, for ages shown in the UI */
    bool has_now;
    uint32_t self_advert_ms;  /* last advert sent by this node */
    bool has_self_advert;
    uint16_t unread;          /* received messages not yet read */
    uint8_t channels;         /* configured channels, public one included */
    bool has_channels;
    meshcore_node_t nodes[MESHCORE_MODEL_MAX_NODES];
    uint32_t heard_order[MESHCORE_MODEL_MAX_NODES]; /* wrap-free recency */
    uint32_t heard_counter;
    size_t node_count;
    meshcore_event_t events[MESHCORE_MODEL_MAX_EVENTS];
    size_t event_next, event_count;
    struct {
        meshcore_model_listener_t callback;
        void *user_data;
    } listeners[MESHCORE_MODEL_MAX_LISTENERS];
    unsigned int notify_depth;
};

/* Empty model: disconnected, no radio configuration, no nodes, not simulated. */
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
/* Records a MESHCORE_EVENT_LINK when the state actually changes. */
bool meshcore_model_set_link(meshcore_model_t *model, meshcore_link_state_t link, uint32_t now_ms);
/* Inserts or updates a node by key and records an advert event. When full,
 * the node with the oldest reception time is replaced. */
bool meshcore_model_heard_node(meshcore_model_t *model, const meshcore_node_t *node);
/* Provider clock. Stored on every call; listeners are notified only when it
 * crosses a 10 s step, enough for ages shown in minutes. */
bool meshcore_model_set_time(meshcore_model_t *model, uint32_t now_ms);
/* This node announced itself at time_ms. */
bool meshcore_model_set_self_advert(meshcore_model_t *model, uint32_t time_ms);
/* Number of configured channels, public channel included. */
bool meshcore_model_set_channel_count(meshcore_model_t *model, uint8_t channels);
/* Clears the unread counter (the Messages screen will call it). */
bool meshcore_model_mark_read(meshcore_model_t *model);
/* Records a message event about a known or unknown node (key may be NULL).
 * MESHCORE_EVENT_MESSAGE_RECEIVED also counts one unread message. */
bool meshcore_model_push_event(meshcore_model_t *model, meshcore_event_type_t type, const uint8_t *key,
                               uint32_t now_ms);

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
unsigned int meshcore_model_unread(const meshcore_model_t *model);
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
#endif
