/* Wi-Fi of the Tab5 for meshcore_wifi (backend) and its remembered networks
 * in the encrypted NVS partition of the API keys (store).
 *
 * NOT BUILT NOR TESTED in this repository (no ESP-IDF target): to validate
 * on the Tab5. The Tab5's Wi-Fi goes through its ESP32-C6 companion
 * (esp_wifi_remote / esp_hosted over SDIO): the esp_wifi calls below are
 * the same API, served by that component.
 *
 * - Station mode only; scan, connect, disconnect; events turned into the
 *   report polled by meshcore_wifi_step (no work in the event task).
 * - ESP-IDF's own Wi-Fi credential storage is disabled
 *   (WIFI_STORAGE_RAM): passwords live only in the encrypted partition.
 * - Passwords never logged. Component: REQUIRES esp_wifi esp_event esp_netif
 *   nvs_flash (and esp_wifi_remote on the Tab5). */
#ifdef ESP_PLATFORM
#include "meshcore_net_esp.h"
#include "app/meshcore_attr.h"
#include "app/meshcore_keys.h"
#include "app/meshcore_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "core5_wifi";

typedef struct {
    SemaphoreHandle_t lock;
    bool started, connecting, connected, scan_done, have_ip;
    meshcore_wifi_error_t error;
    char ssid[MESHCORE_WIFI_SSID_SIZE];
} esp_state_t;

static esp_state_t st;

/* Channels seen by the last scan: a join starts on the right channel rather
 * than scanning from channel 1 (UI thread only). */
#define SEEN_MAX 20
static struct {
    char ssid[MESHCORE_WIFI_SSID_SIZE];
    uint8_t channel;
} seen[SEEN_MAX] MESHCORE_PSRAM_BSS;
static size_t seen_count;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    xSemaphoreTake(st.lock, portMAX_DELAY);
    if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        st.scan_done = true;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        bool was = st.connected;
        st.connected = st.have_ip = false;
        if (st.connecting || was) {
            st.error = !was && (d->reason == WIFI_REASON_AUTH_FAIL || d->reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                                d->reason == WIFI_REASON_HANDSHAKE_TIMEOUT)
                           ? MESHCORE_WIFI_ERROR_PASSWORD
                       : !was && d->reason == WIFI_REASON_NO_AP_FOUND ? MESHCORE_WIFI_ERROR_NOT_FOUND
                       : was                                         ? MESHCORE_WIFI_ERROR_LOST
                                                                     : MESHCORE_WIFI_ERROR_FAILED;
        }
        st.connecting = false;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        st.connected = st.have_ip = true; /* connected = associated and addressed */
        st.connecting = false;
        st.error = MESHCORE_WIFI_ERROR_NONE;
    }
    xSemaphoreGive(st.lock);
}

static bool esp_enable(void *context, bool on)
{
    (void)context;
    if (st.lock == NULL) {
        st.lock = xSemaphoreCreateMutex();
        if (st.lock == NULL || esp_netif_init() != ESP_OK)
            return false;
        esp_err_t e = esp_event_loop_create_default();
        if (e != ESP_OK && e != ESP_ERR_INVALID_STATE)
            return false;
        esp_netif_create_default_wifi_sta();
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        if (esp_wifi_init(&cfg) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
            esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL) != ESP_OK ||
            esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL) != ESP_OK ||
            esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK)
            return false;
    }
    esp_err_t err = on ? esp_wifi_start() : esp_wifi_stop();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "%s: %s", on ? "start" : "stop", esp_err_to_name(err));
        return false;
    }
    xSemaphoreTake(st.lock, portMAX_DELAY);
    st.started = on;
    st.connecting = st.connected = st.scan_done = false;
    xSemaphoreGive(st.lock);
    return true;
}

static bool esp_scan(void *context)
{
    (void)context;
    xSemaphoreTake(st.lock, portMAX_DELAY);
    st.scan_done = false;
    xSemaphoreGive(st.lock);
    return esp_wifi_scan_start(NULL, false) == ESP_OK; /* non-blocking: WIFI_EVENT_SCAN_DONE */
}

static size_t esp_results(void *context, meshcore_wifi_network_t *out, size_t capacity)
{
    (void)context;
    uint16_t n = (uint16_t)(capacity > 20 ? 20 : capacity);
    wifi_ap_record_t records[20];
    if (esp_wifi_scan_get_ap_records(&n, records) != ESP_OK)
        return 0;
    size_t k = 0;
    seen_count = 0;
    for (uint16_t i = 0; i < n && seen_count < SEEN_MAX; ++i)
        if (records[i].ssid[0] != '\0') {
            snprintf(seen[seen_count].ssid, sizeof(seen[0].ssid), "%s", (const char *)records[i].ssid);
            seen[seen_count++].channel = records[i].primary;
        }
    for (uint16_t i = 0; i < n && k < capacity; ++i) {
        if (records[i].ssid[0] == '\0')
            continue; /* hidden networks are not listed */
        bool seen = false; /* one line per name (strongest kept: the list is sorted) */
        for (size_t j = 0; j < k && !seen; ++j)
            seen = strcmp(out[j].ssid, (const char *)records[i].ssid) == 0;
        if (seen)
            continue;
        memset(&out[k], 0, sizeof(out[k]));
        snprintf(out[k].ssid, sizeof(out[k].ssid), "%s", (const char *)records[i].ssid);
        out[k].rssi = records[i].rssi;
        out[k].secure = records[i].authmode != WIFI_AUTH_OPEN;
        ++k;
    }
    return k;
}

static bool esp_connect(void *context, const char *ssid, const char *password)
{
    (void)context;
    wifi_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf((char *)cfg.sta.ssid, sizeof(cfg.sta.ssid), "%s", ssid);
    snprintf((char *)cfg.sta.password, sizeof(cfg.sta.password), "%s", password);
    cfg.sta.threshold.authmode = password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    cfg.sta.pmf_cfg.capable = true;
    cfg.sta.scan_method = WIFI_FAST_SCAN; /* stops at the first access point of that name */
    for (size_t i = 0; i < seen_count; ++i)
        if (strcmp(seen[i].ssid, ssid) == 0) { /* the strongest first: records are sorted */
            cfg.sta.channel = seen[i].channel; /* scanned from this channel on */
            break;
        }
    if (cfg.sta.channel)
        ESP_LOGI(TAG, "join asked, channel %u from the scan", (unsigned)cfg.sta.channel);
    else
        ESP_LOGI(TAG, "join asked, channel unknown (the C6 looks for it)");
    esp_wifi_disconnect();
    bool ok = esp_wifi_set_config(WIFI_IF_STA, &cfg) == ESP_OK && esp_wifi_connect() == ESP_OK;
    meshcore_keys_wipe(&cfg, sizeof(cfg));
    xSemaphoreTake(st.lock, portMAX_DELAY);
    st.connecting = ok;
    st.connected = false;
    st.error = MESHCORE_WIFI_ERROR_NONE;
    snprintf(st.ssid, sizeof(st.ssid), "%s", ssid);
    xSemaphoreGive(st.lock);
    return ok;
}

static void esp_disconnect(void *context)
{
    (void)context;
    xSemaphoreTake(st.lock, portMAX_DELAY);
    st.connecting = false; /* the DISCONNECTED event is then no error */
    st.connected = false;
    xSemaphoreGive(st.lock);
    esp_wifi_disconnect();
}

#define RSSI_EVERY_MS 3000U

static void esp_poll(void *context, uint32_t now, meshcore_wifi_report_t *r)
{
    (void)context;
    xSemaphoreTake(st.lock, portMAX_DELAY);
    r->link = !st.started ? MESHCORE_WIFI_LINK_OFF
              : st.connected ? MESHCORE_WIFI_LINK_CONNECTED
              : st.connecting ? MESHCORE_WIFI_LINK_CONNECTING
                              : MESHCORE_WIFI_LINK_IDLE;
    r->error = st.error;
    r->scan_done = st.scan_done;
    st.scan_done = false;
    snprintf(r->ssid, sizeof(r->ssid), "%s", st.ssid);
    xSemaphoreGive(st.lock);
    /* The signal level is a request to the ESP32-C6 (RPC over SDIO): asked
     * every few seconds, not at every step (200 ms). */
    static uint32_t asked_at;
    static int8_t rssi;
    static bool asked;
    if (r->link != MESHCORE_WIFI_LINK_CONNECTED) {
        asked = false;
    } else if (!asked || now - asked_at >= RSSI_EVERY_MS) {
        wifi_ap_record_t ap;
        asked = true;
        asked_at = now;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK)
            rssi = ap.rssi;
    }
    r->rssi = rssi;
}

meshcore_wifi_backend_t meshcore_wifi_esp_backend(void)
{
    meshcore_wifi_backend_t b = {"esp_wifi", esp_enable, esp_scan, esp_results, esp_connect, esp_disconnect, esp_poll, NULL};
    return b;
}

/* ---- Remembered networks in the encrypted partition of meshcore_keys_nvs ---------------- */

#define PARTITION "core5_keys"
#define NAMESPACE "wifi"

static bool nvs_load(void *context, unsigned int i, char *ssid, char *password)
{
    (void)context;
    char k_ssid[8], k_pass[8];
    snprintf(k_ssid, sizeof(k_ssid), "s%u", i);
    snprintf(k_pass, sizeof(k_pass), "p%u", i);
    nvs_handle_t h;
    if (nvs_open_from_partition(PARTITION, NAMESPACE, NVS_READONLY, &h) != ESP_OK)
        return false;
    size_t a = MESHCORE_WIFI_SSID_SIZE, b = MESHCORE_WIFI_PASSWORD_SIZE;
    bool ok = nvs_get_str(h, k_ssid, ssid, &a) == ESP_OK && nvs_get_str(h, k_pass, password, &b) == ESP_OK;
    nvs_close(h);
    if (!ok)
        meshcore_keys_wipe(password, MESHCORE_WIFI_PASSWORD_SIZE);
    return ok;
}

static bool nvs_store(void *context, unsigned int i, const char *ssid, const char *password)
{
    (void)context;
    char k_ssid[8], k_pass[8];
    snprintf(k_ssid, sizeof(k_ssid), "s%u", i);
    snprintf(k_pass, sizeof(k_pass), "p%u", i);
    nvs_handle_t h;
    if (nvs_open_from_partition(PARTITION, NAMESPACE, NVS_READWRITE, &h) != ESP_OK)
        return false;
    bool ok = nvs_set_str(h, k_ssid, ssid) == ESP_OK && nvs_set_str(h, k_pass, password) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

static bool nvs_remove(void *context, unsigned int i)
{
    (void)context;
    char k_ssid[8], k_pass[8];
    snprintf(k_ssid, sizeof(k_ssid), "s%u", i);
    snprintf(k_pass, sizeof(k_pass), "p%u", i);
    nvs_handle_t h;
    if (nvs_open_from_partition(PARTITION, NAMESPACE, NVS_READWRITE, &h) != ESP_OK)
        return false;
    nvs_erase_key(h, k_ssid);
    nvs_erase_key(h, k_pass);
    bool ok = nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

/* Valid once meshcore_keys_nvs_backend() initialised the partition. */
meshcore_wifi_store_t meshcore_wifi_nvs_store(void)
{
    meshcore_wifi_store_t s = {"NVS chiffrée de la Tab5", true, nvs_load, nvs_store, nvs_remove, NULL};
    return s;
}
#endif /* ESP_PLATFORM */
