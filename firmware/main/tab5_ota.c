/* Updates without a terminal (0.9.20): see tab5_ota.h.
 *
 * One download at a time, in its own task (internal stack, freed at the
 * end): esp_https_ota follows GitHub's redirect to its file store, checks
 * the certificate with the IDF bundle, writes the other slot 4 KB at a time
 * and, at the end, checks the RSA-3072 signature against the running
 * program's key. The screens read the progress through tab5_ota_progress
 * (meshcore_device_install_progress), under a lock: never LVGL from here. */
#include "tab5_ota.h"
#include "app/meshcore_http.h"
#include "app/meshcore_update.h"
#include "ui/meshcore_device.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "spi_flash_mmap.h"
#include "esp_image_format.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "update";

#define OTA_STACK 10240 /* TLS handshake included */
#define OTA_PROJECT "core5_tab5"

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static meshcore_install_progress_t now; /* under lock */
static bool running;                    /* under lock */
static char url[MESHCORE_UPDATE_URL_SIZE];
static uint32_t expected;

/* 0.9.22: no download chunk (network, flash erase and write) while LVGL
 * draws, and no drawing while a chunk runs. On the 0.9.21 test, the screen
 * flashed cyan (display underrun) at each new percent: the redraw went
 * through the PSRAM while the installation was busy with it. */
static SemaphoreHandle_t io_lock;
static volatile bool drawing, installing;
#define IO_WAIT_MS 200    /* a chunk waits at most that long for a drawing */
#define DRAW_WAIT_MS 150  /* a drawing waits at most that long for a chunk */

static void render_event(lv_event_t *e)
{
    if (!installing || io_lock == NULL)
        return;
    if (lv_event_get_code(e) == LV_EVENT_RENDER_START) {
        drawing = true;
        if (xSemaphoreTake(io_lock, pdMS_TO_TICKS(DRAW_WAIT_MS)) == pdTRUE) /* the chunk under way ends first */
            xSemaphoreGive(io_lock);
    } else {
        drawing = false;
    }
}

static void io_begin(void)
{
    TickType_t start = xTaskGetTickCount();
    for (;;) {
        while (drawing && xTaskGetTickCount() - start < pdMS_TO_TICKS(IO_WAIT_MS))
            vTaskDelay(1);
        xSemaphoreTake(io_lock, portMAX_DELAY);
        if (!drawing || xTaskGetTickCount() - start >= pdMS_TO_TICKS(IO_WAIT_MS))
            return;
        xSemaphoreGive(io_lock); /* a drawing began meanwhile: after it */
    }
}

static void io_end(void) { xSemaphoreGive(io_lock); }

static void set_state(meshcore_install_state_t state, meshcore_install_reason_t reason)
{
    taskENTER_CRITICAL(&lock);
    now.state = state;
    now.reason = reason;
    taskEXIT_CRITICAL(&lock);
}

static void set_bytes(uint32_t done, uint32_t total)
{
    taskENTER_CRITICAL(&lock);
    now.done = done;
    if (total != 0)
        now.total = total;
    taskEXIT_CRITICAL(&lock);
}

static const char *state_name(esp_ota_img_states_t s)
{
    switch (s) {
    case ESP_OTA_IMG_NEW: return "new";
    case ESP_OTA_IMG_PENDING_VERIFY: return "on trial";
    case ESP_OTA_IMG_VALID: return "kept";
    case ESP_OTA_IMG_INVALID: return "refused";
    case ESP_OTA_IMG_ABORTED: return "aborted";
    default: return "not set (installed over USB)";
    }
}

void tab5_ota_boot_report(void)
{
    const esp_partition_t *run = esp_ota_get_running_partition();
    const esp_app_desc_t *app = esp_app_get_description();
    esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
    if (run == NULL) {
        ESP_LOGW(TAG, "running slot unknown");
        return;
    }
    if (esp_ota_get_state_partition(run, &st) != ESP_OK)
        st = ESP_OTA_IMG_UNDEFINED;
    ESP_LOGI(TAG, "running from %s at 0x%lx (%s), build %s, %s", run->label, (unsigned long)run->address,
             state_name(st), app->version, esp_ota_get_next_update_partition(NULL) != NULL
                 ? "the other slot is free for updates" : "no slot for updates (old partition table)");
#if CONFIG_SPIRAM_XIP_FROM_PSRAM
    ESP_LOGI(TAG, "program in the PSRAM: flash writes keep the cache on (no screen cut, 0.9.24)");
#else
    ESP_LOGI(TAG, "program in the flash: each flash write suspends the cache");
#endif
    const esp_partition_t *bad = esp_ota_get_last_invalid_partition();
    if (bad != NULL) {
        esp_app_desc_t d;
        if (esp_ota_get_partition_description(bad, &d) == ESP_OK)
            ESP_LOGW(TAG, "%s was refused at start-up (build %s): back on the previous program", bad->label,
                     d.version);
        else
            ESP_LOGW(TAG, "%s was refused at start-up: back on the previous program", bad->label);
    }
}

bool tab5_ota_on_trial(void)
{
    esp_ota_img_states_t st;
    const esp_partition_t *run = esp_ota_get_running_partition();
    return run != NULL && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
}

void tab5_ota_confirm(void)
{
    if (!tab5_ota_on_trial())
        return;
    esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
    if (err == ESP_OK)
        ESP_LOGI(TAG, "new program kept: it will start next time too");
    else
        ESP_LOGE(TAG, "could not keep the new program (%s): the next start goes back to the previous one",
                 esp_err_to_name(err));
}

static meshcore_install_reason_t reason_of(esp_err_t err)
{
    switch (err) {
    case ESP_ERR_OTA_VALIDATE_FAILED:
    case ESP_ERR_IMAGE_INVALID:
        return MESHCORE_INSTALL_SIGNATURE;
    case ESP_ERR_FLASH_OP_FAIL:
    case ESP_ERR_FLASH_OP_TIMEOUT:
    case ESP_ERR_OTA_PARTITION_CONFLICT:
    case ESP_ERR_OTA_ROLLBACK_INVALID_STATE:
        return MESHCORE_INSTALL_FLASH;
    case ESP_ERR_NOT_FOUND:
        return MESHCORE_INSTALL_NO_SLOT;
    default:
        return MESHCORE_INSTALL_NETWORK;
    }
}

static void fail(esp_https_ota_handle_t h, meshcore_install_reason_t reason, const char *what, esp_err_t err)
{
    if (h != NULL)
        esp_https_ota_abort(h); /* the slot keeps no half image: it is not marked bootable */
    ESP_LOGE(TAG, "installation stopped: %s (%s)", what, esp_err_to_name(err));
    set_state(MESHCORE_INSTALL_FAILED, reason);
}

static volatile bool stop_wanted; /* 0.9.33: set by the screens, read by the download */

static void ota_task(void *arg)
{
    (void)arg;
    esp_http_client_config_t http = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 20000,
        .buffer_size = 4096,    /* GitHub's redirect headers are long */
        .buffer_size_tx = 2048,
        .keep_alive_enable = true,
        .user_agent = MESHCORE_HTTP_USER_AGENT,
        .max_redirection_count = 3,
    };
    esp_https_ota_config_t cfg = {.http_config = &http};
    esp_https_ota_handle_t h = NULL;
    ESP_LOGI(TAG, "installation: download of %lu bytes starts", (unsigned long)expected);
    io_begin();
    esp_err_t err = esp_https_ota_begin(&cfg, &h);
    io_end();
    if (err != ESP_OK) {
        fail(NULL, reason_of(err), "could not start", err);
        goto out;
    }
    esp_app_desc_t desc;
    io_begin();
    err = esp_https_ota_get_img_desc(h, &desc);
    io_end();
    if (err != ESP_OK) {
        fail(h, MESHCORE_INSTALL_NOT_CORE5, "no program header", err);
        goto out;
    }
    desc.project_name[sizeof(desc.project_name) - 1] = '\0';
    desc.version[sizeof(desc.version) - 1] = '\0';
    if (strcmp(desc.project_name, OTA_PROJECT) != 0) {
        ESP_LOGE(TAG, "the file is \"%s\", not CORE5", desc.project_name);
        fail(h, MESHCORE_INSTALL_NOT_CORE5, "another program", ESP_ERR_INVALID_VERSION);
        goto out;
    }
    int size = esp_https_ota_get_image_size(h);
    if (size > 0 && expected != 0 && (uint32_t)size != expected)
        ESP_LOGW(TAG, "size %d, the Release said %lu", size, (unsigned long)expected);
    ESP_LOGI(TAG, "installation: CORE5 build %s, %d bytes", desc.version, size);
    set_bytes(0, size > 0 ? (uint32_t)size : expected);
    int logged = 0;
    for (;;) {
        io_begin();
        err = esp_https_ota_perform(h);
        io_end();
        int read = esp_https_ota_get_image_len_read(h);
        if (read > 0)
            set_bytes((uint32_t)read, 0);
        if (size > 0 && read * 4 / size > logged) { /* every quarter in the log */
            logged = read * 4 / size;
            ESP_LOGI(TAG, "installation: %d %%", logged * 25);
        }
        if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS)
            break;
        if (stop_wanted) { /* 0.9.33: the battery, without the cable */
            fail(h, MESHCORE_INSTALL_STOPPED, "stopped: battery too low without the cable", ESP_ERR_INVALID_STATE);
            goto out;
        }
    }
    if (err != ESP_OK) {
        fail(h, reason_of(err), "download", err);
        goto out;
    }
    if (!esp_https_ota_is_complete_data_received(h)) {
        fail(h, MESHCORE_INSTALL_NETWORK, "download cut short", ESP_ERR_INVALID_SIZE);
        goto out;
    }
    set_state(MESHCORE_INSTALL_CHECKING, MESHCORE_INSTALL_OK);
    io_begin();
    err = esp_https_ota_finish(h); /* checks the signature, then sets the next start */
    io_end();
    if (err != ESP_OK) {
        /* finish frees the handle, even on error */
        ESP_LOGE(TAG, "installation refused: %s", esp_err_to_name(err));
        set_state(MESHCORE_INSTALL_FAILED, reason_of(err));
        goto out;
    }
    ESP_LOGI(TAG, "installation done: build %s starts on trial at the next start", desc.version);
    set_state(MESHCORE_INSTALL_DONE, MESHCORE_INSTALL_OK);
out:
    installing = false;
    drawing = false;
    taskENTER_CRITICAL(&lock);
    running = false;
    taskEXIT_CRITICAL(&lock);
    vTaskDelete(NULL);
}

static bool ota_start(const char *address, uint32_t size)
{
    if (address == NULL || strlen(address) >= sizeof(url) || strncmp(address, "https://", 8) != 0)
        return false;
    if (esp_ota_get_next_update_partition(NULL) == NULL) {
        ESP_LOGE(TAG, "no slot for updates: flash 0.9.20 once over USB");
        return false;
    }
    taskENTER_CRITICAL(&lock);
    bool busy = running;
    if (!busy) {
        running = true;
        now = (meshcore_install_progress_t){.state = MESHCORE_INSTALL_DOWNLOADING, .total = size};
    }
    taskEXIT_CRITICAL(&lock);
    if (busy)
        return false;
    /* A program on trial that the user already drives far enough to install
     * is good: the IDF would refuse to write while it is still on trial. */
    tab5_ota_confirm();
    strcpy(url, address);
    expected = size;
    stop_wanted = false;
    installing = true;
    if (xTaskCreate(ota_task, "core5_update", OTA_STACK, NULL, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "no memory for the installation task");
        installing = false;
        taskENTER_CRITICAL(&lock);
        running = false;
        now.state = MESHCORE_INSTALL_IDLE;
        taskEXIT_CRITICAL(&lock);
        return false;
    }
    return true;
}

static void ota_stop(void) { stop_wanted = true; }

static void ota_progress(meshcore_install_progress_t *out)
{
    taskENTER_CRITICAL(&lock);
    *out = now;
    taskEXIT_CRITICAL(&lock);
}

void tab5_ota_attach(lv_display_t *display)
{
    if (esp_ota_get_next_update_partition(NULL) == NULL)
        return; /* the screens say "by USB" */
    io_lock = xSemaphoreCreateMutex();
    if (io_lock == NULL || display == NULL || lv_display_add_event_cb(display, render_event, LV_EVENT_RENDER_START, NULL) == NULL ||
        lv_display_add_event_cb(display, render_event, LV_EVENT_RENDER_READY, NULL) == NULL) {
        ESP_LOGE(TAG, "no lock between installation and drawing: INSTALL not offered");
        return;
    }
    static const meshcore_install_hooks_t hooks = {ota_start, ota_progress, ota_stop};
    meshcore_device_set_install_hooks(&hooks);
}
