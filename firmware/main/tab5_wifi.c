#include "tab5_wifi.h"
#include "tab5_board.h"
#include "app/meshcore_net_probe.h"
#include "app/meshcore_wifi.h"
#include "esp_heap_caps.h"
#include "esp_hosted.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl/lvgl.h"
#include "nvs_flash.h"
#include "platform/esp32/meshcore_net_esp.h"
#include "ui/meshcore_connectivity.h"
#include "ui/meshcore_map.h"

static const char *TAG = "wifi";

#define POWER_SETTLE_MS 200

static meshcore_model_t *model;
static volatile int state; /* 0: starting, 1: C6 ready, -1: failed */

/* NVS of esp_wifi (calibration data): passwords are not kept there
 * (WIFI_STORAGE_RAM in the backend). */
static esp_err_t nvs_ready(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS reformatted (%s)", esp_err_to_name(err));
        if (nvs_flash_erase() == ESP_OK)
            err = nvs_flash_init();
    }
    return err;
}

static void bring_up(void *arg)
{
    (void)arg;
    int ok = -1;
    if (tab5_board_wifi_power(true) != ESP_OK) {
        ESP_LOGE(TAG, "the ESP32-C6 could not be powered (expander 0x44)");
    } else {
        vTaskDelay(pdMS_TO_TICKS(POWER_SETTLE_MS));
        int err = esp_hosted_init();
        if (err != 0) {
            ESP_LOGE(TAG, "ESP-Hosted did not start (%d)", err);
        } else if ((err = esp_hosted_connect_to_slave()) != 0) {
            ESP_LOGE(TAG, "the ESP32-C6 did not answer over SDIO (%d): its firmware may not be ESP-Hosted", err);
        } else {
            esp_hosted_coprocessor_fwver_t v = {0};
            if (esp_hosted_get_coprocessor_fwversion(&v) == 0)
                ESP_LOGI(TAG, "ESP32-C6 answers: ESP-Hosted %lu.%lu.%lu on the C6, %d.%d.%d on the Tab5",
                         (unsigned long)v.major1, (unsigned long)v.minor1, (unsigned long)v.patch1,
                         ESP_HOSTED_VERSION_MAJOR_1, ESP_HOSTED_VERSION_MINOR_1, ESP_HOSTED_VERSION_PATCH_1);
            else
                ESP_LOGW(TAG, "ESP32-C6 answers, firmware version unknown (old ESP-Hosted on the C6?)");
            ok = 1;
        }
    }
    state = ok;
    vTaskDelete(NULL);
}

/* In the LVGL thread once the C6 answered: the Wi-Fi manager and its users. */
static void wait_ready(lv_timer_t *t)
{
    if (state == 0)
        return;
    lv_timer_delete(t);
    if (state < 0) {
        ESP_LOGW(TAG, "no Wi-Fi in this session (see above); the status bar shows it off");
        return;
    }
    static meshcore_http_transport_t transport;
    static meshcore_net_probe_t probe;
    static meshcore_wifi_memory_t memory;
    static meshcore_wifi_t wifi;
    bool http = meshcore_http_esp_transport(&transport);
    if (http)
        meshcore_map_set_transport(&transport); /* map tiles and key checks, once online */
    meshcore_wifi_probe_t probe_interface;
    bool has_probe = http && meshcore_net_probe_init(&probe, &transport);
    if (has_probe)
        probe_interface = meshcore_net_probe_interface(&probe);
    meshcore_wifi_backend_t backend = meshcore_wifi_esp_backend();
    meshcore_wifi_store_t store = meshcore_wifi_memory_store(&memory);
    meshcore_wifi_init(&wifi, &backend, &store, has_probe ? &probe_interface : NULL);
    bool on = meshcore_wifi_enable(&wifi, true);
    if (!meshcore_connectivity_start(&wifi, model)) {
        ESP_LOGE(TAG, "Wi-Fi manager not started");
        return;
    }
    ESP_LOGI(TAG, "Wi-Fi %s; Internet check %s; HTTPS for the map %s; passwords in RAM only (this beta)",
             on ? "on" : "NOT started", has_probe ? "on" : "off", http ? "on" : "off");
    ESP_LOGI(TAG, "memory left: internal %u KB (largest block %u KB), PSRAM %u KB",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

esp_err_t tab5_wifi_start(meshcore_model_t *m)
{
    if (m == NULL)
        return ESP_ERR_INVALID_ARG;
    model = m;
    esp_err_t err = nvs_ready();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS: %s", esp_err_to_name(err));
        return err;
    }
    state = 0;
    if (xTaskCreate(bring_up, "wifi_up", 4096, NULL, 4, NULL) != pdPASS)
        return ESP_ERR_NO_MEM;
    return lv_timer_create(wait_ready, 200, NULL) != NULL ? ESP_OK : ESP_ERR_NO_MEM;
}
