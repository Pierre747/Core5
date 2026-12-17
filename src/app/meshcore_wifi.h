#ifndef MESHCORE_WIFI_H
#define MESHCORE_WIFI_H
/* Wi-Fi manager, whatever the platform: radio on or off, scan, joining
 * open or secured networks, networks remembered (passwords in a secret
 * store: RAM in the simulator, encrypted NVS on the Tab5), automatic
 * reconnection, and a real check of Internet access, apart from the link.
 *
 * Backends (meshcore_wifi_backend_t):
 * - simulator: meshcore_wifi_sim (a few pretend networks; Internet itself
 *   is the computer's, checked for real when a real transport is set);
 * - Tab5: esp_wifi (src/platform/esp32/meshcore_wifi_esp.c).
 *
 * Internet: a probe (meshcore_wifi_probe_t) reaches the map providers'
 * own servers (no third party): any HTTP answer means Internet; DNS,
 * connection or TLS failure means none (captive portal, no uplink).
 *
 * meshcore_wifi_step() runs the state machine from the UI thread (a timer);
 * backends and probes never block it. Passwords never reach a log. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_WIFI_SSID_SIZE 33     /* 32 bytes + terminator */
#define MESHCORE_WIFI_PASSWORD_SIZE 64 /* WPA2 passphrase: 8..63 */
#define MESHCORE_WIFI_NETWORKS 16
#define MESHCORE_WIFI_KNOWN 8

typedef struct {
    char ssid[MESHCORE_WIFI_SSID_SIZE];
    int8_t rssi; /* dBm */
    bool secure;
    bool known;
} meshcore_wifi_network_t;

typedef enum {
    MESHCORE_WIFI_LINK_OFF = 0,
    MESHCORE_WIFI_LINK_IDLE,        /* on, not connected */
    MESHCORE_WIFI_LINK_CONNECTING,
    MESHCORE_WIFI_LINK_CONNECTED,
} meshcore_wifi_link_t;

typedef enum {
    MESHCORE_WIFI_ERROR_NONE = 0,
    MESHCORE_WIFI_ERROR_PASSWORD, /* authentication refused */
    MESHCORE_WIFI_ERROR_NOT_FOUND,
    MESHCORE_WIFI_ERROR_TIMEOUT,
    MESHCORE_WIFI_ERROR_FAILED,
    MESHCORE_WIFI_ERROR_LOST,     /* connection dropped */
} meshcore_wifi_error_t;

typedef enum {
    MESHCORE_INTERNET_UNKNOWN = 0,
    MESHCORE_INTERNET_CHECKING,
    MESHCORE_INTERNET_OK,
    MESHCORE_INTERNET_NONE,
} meshcore_internet_t;

/* What the backend reports at each poll. */
typedef struct {
    meshcore_wifi_link_t link;
    meshcore_wifi_error_t error; /* why the last attempt failed or the link dropped */
    char ssid[MESHCORE_WIFI_SSID_SIZE];
    int8_t rssi;
    bool scan_done;              /* results ready since the last scan_start */
} meshcore_wifi_report_t;

typedef struct {
    const char *name;
    bool (*enable)(void *context, bool on);
    bool (*scan_start)(void *context);
    size_t (*scan_results)(void *context, meshcore_wifi_network_t *out, size_t capacity);
    bool (*connect)(void *context, const char *ssid, const char *password);
    void (*disconnect)(void *context);
    void (*poll)(void *context, uint32_t now_ms, meshcore_wifi_report_t *report);
    void *context;
} meshcore_wifi_backend_t;

/* Remembered networks: index 0..MESHCORE_WIFI_KNOWN-1. */
typedef struct {
    const char *description; /* "mémoire vive", "NVS chiffrée de la Tab5" */
    bool persistent;
    bool (*load)(void *context, unsigned int index, char *ssid, char *password);
    bool (*save)(void *context, unsigned int index, const char *ssid, const char *password);
    bool (*erase)(void *context, unsigned int index);
    void *context;
} meshcore_wifi_store_t;

/* Internet check: start (non-blocking), then result until not CHECKING. */
typedef struct {
    bool (*start)(void *context);
    meshcore_internet_t (*result)(void *context);
    void *context;
} meshcore_wifi_probe_t;

typedef struct {
    bool enabled;
    meshcore_wifi_link_t link;
    char ssid[MESHCORE_WIFI_SSID_SIZE]; /* joined or being joined */
    int8_t rssi;
    meshcore_internet_t internet;
    meshcore_wifi_error_t error;
    bool scanning;
    meshcore_wifi_network_t networks[MESHCORE_WIFI_NETWORKS]; /* last scan, strongest first */
    size_t network_count;
    char known[MESHCORE_WIFI_KNOWN][MESHCORE_WIFI_SSID_SIZE];
    size_t known_count;
    bool auto_connect;  /* off after the user disconnects */
    uint32_t generation; /* changes with anything above */
} meshcore_wifi_status_t;

typedef struct {
    meshcore_wifi_backend_t backend;
    meshcore_wifi_store_t store;
    meshcore_wifi_probe_t probe;
    meshcore_wifi_status_t status;
    char pending_password[MESHCORE_WIFI_PASSWORD_SIZE]; /* during a connection only */
    bool pending_save;
    uint32_t now, connect_started, next_auto, next_probe, auto_backoff;
    bool probing;
    /* 0.6.10, faster joins of a remembered network:
     * - direct: the last network joined (known[0]) is asked at once, without
     *   a scan first, when the radio starts and after a loss; a scan follows
     *   only if it is not found or keeps failing;
     * - quick retries: a remembered network that fails (the first attempt
     *   after the C6 starts often does, reasons 2 and 202 in the logs) is
     *   asked again after MESHCORE_WIFI_QUICK_RETRY_MS, twice, still shown
     *   as "connecting", before the usual backoff. */
    bool direct_done;   /* the direct attempt of this round was made */
    bool remembered;    /* the attempt uses a remembered password */
    bool retry_pending; /* a quick retry waits for retry_at */
    uint8_t quick_left;
    uint32_t retry_at;
} meshcore_wifi_t;

#define MESHCORE_WIFI_QUICK_RETRIES 2
#define MESHCORE_WIFI_QUICK_RETRY_MS 1500U
/* 0.9.40: the first quick retry sooner: reasons 2 and 202 are a refusal
 * that comes back at once, asked again without waiting (logs of 17/12:
 * up to 2 x 1.5 s lost at each start). */
#define MESHCORE_WIFI_FIRST_RETRY_MS 300U

void meshcore_wifi_init(meshcore_wifi_t *wifi, const meshcore_wifi_backend_t *backend,
                        const meshcore_wifi_store_t *store, const meshcore_wifi_probe_t *probe);
void meshcore_wifi_deinit(meshcore_wifi_t *wifi);
void meshcore_wifi_step(meshcore_wifi_t *wifi, uint32_t now_ms);

bool meshcore_wifi_enable(meshcore_wifi_t *wifi, bool on);
bool meshcore_wifi_scan(meshcore_wifi_t *wifi);
/* password NULL: open network, or the remembered password. The network is
 * remembered once joined, first in the list (the next start asks it first). */
bool meshcore_wifi_connect(meshcore_wifi_t *wifi, const char *ssid, const char *password);
void meshcore_wifi_disconnect(meshcore_wifi_t *wifi);
bool meshcore_wifi_forget(meshcore_wifi_t *wifi, const char *ssid);
/* The store was read again (microSD): the known networks list follows. */
void meshcore_wifi_reload_known(meshcore_wifi_t *wifi);
/* Asks the probe again (e.g. after download failures). */
void meshcore_wifi_check_internet(meshcore_wifi_t *wifi);

const meshcore_wifi_status_t *meshcore_wifi_status(const meshcore_wifi_t *wifi);
bool meshcore_wifi_online(const meshcore_wifi_t *wifi);
/* 0..4 bars from an RSSI. */
unsigned int meshcore_wifi_bars(int rssi);
/* One line for the screen: "Connecté à X • Internet OK", "Mot de passe refusé"... */
void meshcore_wifi_status_text(const meshcore_wifi_status_t *status, char *out, size_t size);

/* RAM store (simulator, tests). */
typedef struct {
    char ssid[MESHCORE_WIFI_KNOWN][MESHCORE_WIFI_SSID_SIZE];
    char password[MESHCORE_WIFI_KNOWN][MESHCORE_WIFI_PASSWORD_SIZE];
    bool set[MESHCORE_WIFI_KNOWN];
} meshcore_wifi_memory_t;
meshcore_wifi_store_t meshcore_wifi_memory_store(meshcore_wifi_memory_t *memory);

/* Simulator backend: pretend networks, delays, wrong passwords, losses. */
typedef struct {
    bool on, scanning, scan_done, connecting, connected;
    uint32_t scan_until, connect_until, now;
    int target;
    bool wrong_password;
    meshcore_wifi_error_t error;
    int8_t drift;
} meshcore_wifi_sim_t;
meshcore_wifi_backend_t meshcore_wifi_sim_backend(meshcore_wifi_sim_t *sim);
/* Tests: the joined network goes away. */
void meshcore_wifi_sim_drop(meshcore_wifi_sim_t *sim);
/* Passwords of the pretend networks, for the demo and tests. */
#define MESHCORE_WIFI_SIM_PASSWORD "core5-demo"
#endif
