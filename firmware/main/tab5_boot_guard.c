#include "tab5_boot_guard.h"
#include "app/meshcore_boot_guard.h"
#include "ui/meshcore_emoji.h"
#include "ui/meshcore_draw_guard.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "start-guard";

#define NVS_SPACE "core5guard"
#define PREFS_MAX 4096U

static char prefs_path[96], good_path[96], bad_path[96];
static char *boot_prefs;      /* prefs.txt as read at this start: the settings in effect */
static size_t boot_prefs_size;
static bool restored;
static uint32_t brownouts; /* 1.1.3: brown-outs in a row, this start included */
static atomic_bool good;
static atomic_uint_least32_t beat_ms;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static bool read_file(const char *path, char **out, size_t *size)
{
    *out = NULL;
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    char *buf = malloc(PREFS_MAX);
    size_t n = buf != NULL ? fread(buf, 1, PREFS_MAX, f) : 0;
    fclose(f);
    if (buf == NULL)
        return false;
    *out = buf;
    *size = n;
    return true;
}

static bool write_file(const char *path, const char *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL)
        return false;
    bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

static void save_count(uint32_t failed, uint8_t rolled)
{
    nvs_handle_t h;
    if (nvs_open(NVS_SPACE, NVS_READWRITE, &h) != ESP_OK)
        return;
    (void)nvs_set_u32(h, "failed", failed);
    (void)nvs_set_u8(h, "rolled", rolled);
    (void)nvs_set_u32(h, "brownouts", brownouts);
    (void)nvs_commit(h);
    nvs_close(h);
}

/* The program of the other slot, if one can start there. */
static const esp_partition_t *previous_program(void)
{
    const esp_partition_t *other = esp_ota_get_next_update_partition(NULL);
    esp_app_desc_t desc;
    if (other == NULL || esp_ota_get_partition_description(other, &desc) != ESP_OK)
        return NULL;
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(other, &state) == ESP_OK &&
        (state == ESP_OTA_IMG_INVALID || state == ESP_OTA_IMG_ABORTED))
        return NULL;
    return other;
}

static void restore_settings(void)
{
    if (prefs_path[0] == '\0')
        return;
    char *good_data = NULL;
    size_t good_size = 0;
    bool have_good = read_file(good_path, &good_data, &good_size) && good_size > 0;
    remove(bad_path);
    bool kept = rename(prefs_path, bad_path) == 0; /* the settings that did not start, for a report */
    if (have_good && write_file(prefs_path, good_data, good_size))
        ESP_LOGW(TAG, "settings of the last good start put back (the others: core5/config/prefs.bad.txt)");
    else
        ESP_LOGW(TAG, "no settings of a good start kept: default settings this time%s",
                 kept ? " (the others: core5/config/prefs.bad.txt)" : "");
    free(good_data);
    restored = true;
}

/* A start that draws nothing for MESHCORE_BOOT_GUARD_STUCK_MS restarts:
 * it then counts as a start that did not finish. */
static void watchdog(void *arg)
{
    (void)arg;
    while (!atomic_load(&good)) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!atomic_load(&good) && now_ms() - atomic_load(&beat_ms) > MESHCORE_BOOT_GUARD_STUCK_MS) {
            ESP_LOGE(TAG, "the start is stuck (nothing for %u s): restarting", MESHCORE_BOOT_GUARD_STUCK_MS / 1000U);
            /* 0.9.32: what the text drawing was looking for (14/12, large text). */
            uint32_t codes[24], count = 0;
            int32_t line = 0;
            size_t n = meshcore_emoji_trace(codes, 24, &count, &line);
            char list[24 * 9 + 1];
            size_t used = 0;
            list[0] = '\0';
            for (size_t i = 0; i < n && used + 10 < sizeof(list); ++i)
                used += (size_t)snprintf(list + used, sizeof(list) - used, " %04x", (unsigned)codes[i]);
            ESP_LOGE(TAG, "characters sent on to the emoji: %u in all; the last ones (font %d px):%s", (unsigned)count,
                     (int)line, list);
            char changed[160];
            if (meshcore_draw_guard_last(changed, sizeof(changed)) > 0)
                ESP_LOGE(TAG, "texts changed while drawn: %u, the last %s", (unsigned)meshcore_draw_guard_changed(),
                         changed);
            vTaskDelay(pdMS_TO_TICKS(100)); /* the line reaches the log */
            esp_restart();
        }
    }
    vTaskDelete(NULL);
}

void tab5_boot_guard_begin(const char *root)
{
    atomic_store(&beat_ms, now_ms());
    if (root != NULL) {
        snprintf(prefs_path, sizeof(prefs_path), "%s/core5/config/prefs.txt", root);
        snprintf(good_path, sizeof(good_path), "%s/core5/config/prefs.good.txt", root);
        snprintf(bad_path, sizeof(bad_path), "%s/core5/config/prefs.bad.txt", root);
    }
    uint32_t failed = 0, brownouts_before = 0;
    uint8_t rolled = 0;
    esp_err_t err = nvs_flash_init(); /* ESP_OK when already done */
    nvs_handle_t h;
    if (err == ESP_OK && nvs_open(NVS_SPACE, NVS_READONLY, &h) == ESP_OK) {
        (void)nvs_get_u32(h, "failed", &failed);
        (void)nvs_get_u8(h, "rolled", &rolled);
        (void)nvs_get_u32(h, "brownouts", &brownouts_before);
        nvs_close(h);
    }
    /* 1.1.3 (issue #9): the run a brown-out ended did not fail by itself.
     * 1.1.5: nor one a USB reset ended during brown-outs (the weak port);
     * 1.1.6: nor one a USB reset ended before the start was good. */
    esp_reset_reason_t why = esp_reset_reason();
    bool after_brownout =
        meshcore_boot_guard_power_reset(why == ESP_RST_BROWNOUT, why == ESP_RST_USB, brownouts_before, failed);
    if (after_brownout && why == ESP_RST_USB)
        ESP_LOGW(TAG, "USB reset before the start was good or during brown-outs: counted as a power drop (the supply "
                      "dropped the USB link first)");
    failed = meshcore_boot_guard_own_failures(failed, after_brownout);
    brownouts = meshcore_boot_guard_brownouts(brownouts_before, after_brownout);
    if (brownouts > 0)
        ESP_LOGW(TAG, "%u brown-out(s) in a row: not counted as starts that failed", (unsigned)brownouts);
    const esp_partition_t *previous = previous_program();
    meshcore_boot_guard_action_t action = meshcore_boot_guard_decide(failed, previous != NULL, rolled != 0);
    if (failed > 0)
        ESP_LOGW(TAG, "%u start(s) in a row did not finish", (unsigned)failed);
    if (action == MESHCORE_BOOT_GUARD_PREVIOUS_VERSION) {
        esp_app_desc_t desc;
        (void)esp_ota_get_partition_description(previous, &desc);
        ESP_LOGE(TAG, "the start failed %u times in a row: back to the previous program (%s, build %s)",
                 (unsigned)failed, previous->label, desc.version);
        save_count(0, 1); /* the previous program gets its own chances; only once */
        if (esp_ota_set_boot_partition(previous) == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_restart();
        }
        ESP_LOGE(TAG, "the previous program could not be chosen: this one starts again");
    } else if (action == MESHCORE_BOOT_GUARD_RESTORE_SETTINGS) {
        restore_settings();
    }
    save_count(failed + 1, rolled); /* back to 0 when this start is good */
    /* The settings this start runs with: the good ones if it goes well. */
    if (prefs_path[0] != '\0' && !read_file(prefs_path, &boot_prefs, &boot_prefs_size))
        boot_prefs_size = 0;
    if (xTaskCreatePinnedToCoreWithCaps(watchdog, "start_guard", 2560, NULL, 10, NULL, 1,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS)
        ESP_LOGW(TAG, "start-up watchdog not started");
}

void tab5_boot_guard_beat(void) { atomic_store(&beat_ms, now_ms()); }

void tab5_boot_guard_good(void)
{
    if (atomic_exchange(&good, true))
        return;
    brownouts = 0; /* 1.1.3: the supply held this time */
    save_count(0, 0);
    if (boot_prefs != NULL && boot_prefs_size > 0 && good_path[0] != '\0' &&
        !write_file(good_path, boot_prefs, boot_prefs_size))
        ESP_LOGW(TAG, "settings of this good start not kept aside");
    free(boot_prefs);
    boot_prefs = NULL;
    ESP_LOGI(TAG, "start finished well: these settings are the good ones now");
}

bool tab5_boot_guard_restored(void) { return restored; }

uint32_t tab5_boot_guard_brownouts(void) { return brownouts; }
