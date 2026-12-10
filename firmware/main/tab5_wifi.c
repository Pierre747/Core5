#include "tab5_wifi.h"
#include "tab5_board.h"
#include "app/meshcore_net_probe.h"
#include "app/meshcore_wifi.h"
#include "driver/gpio.h"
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

/* Reset line of the ESP32-C6 (its EN pin): HIGH runs it, LOW holds it in
 * reset, as ESP-Hosted, ESPHome (active_high: true) and M5Stack's factory
 * firmware drive it. 0.5.1 had it the other way round: wrong. CORE5 keeps
 * its own reset (-Wl,--wrap in CMakeLists.txt) to log what the C6 does
 * around it: power pin read back and SDIO line levels. */
#define C6_RESET_GPIO GPIO_NUM_15
#define C6_RESET_PULSE_MS 50
#define C6_BOOT_MS 1500 /* ESP-Hosted's own settle time after a reset */
#define START_PATIENCE_MS 25000U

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

static const gpio_num_t sdio_lines[] = {GPIO_NUM_13, GPIO_NUM_11, GPIO_NUM_10, GPIO_NUM_9, GPIO_NUM_8};
static const char *const sdio_names[] = {"CMD", "D0", "D1", "D2", "D3"};

/* Levels on the SDIO lines. A running C6 holds them high with its pull-ups;
 * an unpowered C6 or one held in reset leaves them low or floating. */
static void log_lines(const char *when)
{
    char text[64];
    size_t used = 0;
    for (size_t i = 0; i < sizeof(sdio_lines) / sizeof(sdio_lines[0]) && used < sizeof(text); ++i)
        used += (size_t)snprintf(text + used, sizeof(text) - used, "%s%s=%d", i ? " " : "", sdio_names[i],
                                 gpio_get_level(sdio_lines[i]));
    ESP_LOGI(TAG, "C6 check %s: power pin %d, reset line %d, SDIO %s", when, tab5_board_wifi_power_level(),
             gpio_get_level(C6_RESET_GPIO), text);
}

/* Replaces eh_host_port_reset_slave() of ESP-Hosted: same contract.
 * Returns EH_HOST_PORT_OK (0) or EH_HOST_PORT_ERR (-1). */
int __wrap_eh_host_port_reset_slave(void);
int __wrap_eh_host_port_reset_slave(void)
{
    const gpio_config_t io = {
        .pin_bit_mask = 1ULL << C6_RESET_GPIO,
        .mode = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    log_lines("before reset");
    if (gpio_config(&io) != ESP_OK) {
        ESP_LOGE(TAG, "C6 reset line (GPIO %d) not usable", C6_RESET_GPIO);
        return -1;
    }
    gpio_set_level(C6_RESET_GPIO, 0); /* hold the C6 in reset */
    vTaskDelay(pdMS_TO_TICKS(C6_RESET_PULSE_MS));
    log_lines("in reset");
    gpio_set_level(C6_RESET_GPIO, 1); /* release: the C6 boots */
    vTaskDelay(pdMS_TO_TICKS(C6_BOOT_MS));
    ESP_LOGI(TAG, "ESP32-C6 reset (GPIO %d low %d ms, then high)", C6_RESET_GPIO, C6_RESET_PULSE_MS);
    log_lines("after reset");
    return 0;
}

static bool hosted_started; /* esp_hosted_init done once; never deinit (it hung in 0.5.1) */

static void bring_up(void *arg)
{
    bool cycle = arg != NULL; /* a retry: power the C6 off and on first */
    int ok = -1;
    if (cycle) {
        tab5_board_wifi_power(false);
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    if (tab5_board_wifi_power_level() != 1 && tab5_board_wifi_power(true) != ESP_OK) {
        ESP_LOGE(TAG, "the ESP32-C6 could not be powered (expander 0x44)");
    } else {
        vTaskDelay(pdMS_TO_TICKS(POWER_SETTLE_MS));
        int err = 0;
        if (!hosted_started) {
            err = esp_hosted_init();
            hosted_started = err == 0;
        }
        if (err != 0) {
            ESP_LOGE(TAG, "ESP-Hosted did not start (%d)", err);
        } else if ((err = esp_hosted_connect_to_slave()) != 0) {
            ESP_LOGE(TAG, "the ESP32-C6 did not answer over SDIO (%d)", err);
            log_lines("after the failure");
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

static void retry(void *user);
static esp_err_t launch(const char *reason, bool cycle);

/* In the LVGL thread once the C6 answered: the Wi-Fi manager and its users. */
static uint32_t started_ms;
static bool told_slow;

static void wait_ready(lv_timer_t *t)
{
    if (state == 0) {
        if (!told_slow && lv_tick_elaps(started_ms) > START_PATIENCE_MS) {
            told_slow = true; /* ESP-Hosted is stuck somewhere: say so rather than "starting" forever */
            ESP_LOGW(TAG, "ESP-Hosted still busy after %u s", (unsigned)(START_PATIENCE_MS / 1000U));
            meshcore_connectivity_set_absent("Le module Wi-Fi ESP32-C6 ne répond pas. Redémarre la Tab5 pour réessayer.",
                                             NULL, NULL);
        }
        return;
    }
    lv_timer_delete(t);
    if (state < 0) {
        ESP_LOGW(TAG, "no Wi-Fi for now (see above); turning Wi-Fi on in Options tries again");
        meshcore_connectivity_set_absent("Le module Wi-Fi ESP32-C6 ne répond pas (détails dans le journal série). "
                                         "Active le Wi-Fi pour réessayer.",
                                         retry, NULL);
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
    if (on && !meshcore_wifi_scan(&wifi))
        ESP_LOGW(TAG, "first scan not started");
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
    return launch("Démarrage du Wi-Fi (ESP32-C6)…", false);
}

/* Starts one bring-up attempt (LVGL thread): task, then wait_ready. */
static esp_err_t launch(const char *reason, bool cycle)
{
    state = 0;
    started_ms = lv_tick_get();
    told_slow = false;
    meshcore_connectivity_set_absent(reason, NULL, NULL); /* no retry while one runs */
    static int cycle_marker;
    if (xTaskCreate(bring_up, "wifi_up", 4096, cycle ? &cycle_marker : NULL, 4, NULL) != pdPASS) {
        state = -1;
        meshcore_connectivity_set_absent("Wi-Fi non démarré : mémoire insuffisante.", retry, NULL);
        return ESP_ERR_NO_MEM;
    }
    if (lv_timer_create(wait_ready, 200, NULL) == NULL) {
        ESP_LOGE(TAG, "no timer to follow the Wi-Fi start");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

/* The Wi-Fi switch in Options, while the C6 has not answered. */
static void retry(void *user)
{
    (void)user;
    if (state == 0)
        return;
    ESP_LOGI(TAG, "Wi-Fi: new attempt asked from Options");
    launch("Nouvel essai du Wi-Fi (ESP32-C6)…", true);
}
