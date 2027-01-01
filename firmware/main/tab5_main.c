/* CORE5 on the M5Stack Tab5.
 *
 * The same screens as the simulator (src/ui, src/app) on the real panel and
 * touch, with real data only: the mesh comes from the Unit C6L on the Grove
 * port (MeshCore companion protocol, tab5_mesh); no Wi-Fi yet (the Tab5's
 * ESP32-C6 is not used). Also real: screen, touch, backlight, microSD
 * (Options, backups, logs, map tiles already on the card), and the GPS
 * module on the M5-Bus.
 *
 * Everything LVGL runs in this task (app_main), the C6L link included; the
 * GPS task only feeds the receiver, read by the screens through
 * meshcore_gps_link. */
#include "hal/usb_serial_jtag_ll.h" /* 1.1.7: is the USB log read */
#include "tab5_board.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_attr.h"
#include "tab5_display.h"
#include "tab5_gps.h"
#include "tab5_mesh.h"
#include "tab5_power.h"
#include "tab5_wifi.h"
#include "tab5_secrets.h"
#include "app/meshcore_keys_file.h"
#include "app/meshcore_admin_file.h"
#include "app/meshcore_storage_usage.h"
#include "ui/meshcore_cjk_font.h"
#include "ui/meshcore_emoji.h"
#include "tab5_romlog.h"
#include "tab5_ota.h"
#include "tab5_camera.h"
#include "tab5_audio.h"
#include "app/meshcore_keys.h"
#include "app/meshcore_history.h"
#include "app/meshcore_logbook.h"
#include "app/meshcore_model.h"
#include "app/meshcore_prefs.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_version.h"
#include "ui/meshcore_boot_screen.h"
#include "ui/meshcore_draw_guard.h"
#include "ui/meshcore_notify.h"
#include "app/meshcore_boot_guard.h"
#include "tab5_boot_guard.h"
#include "app/meshcore_weak_power.h"
#include "tab5_rtc.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_memory_view.h"
#include "ui/meshcore_gps_link.h"
#include "ui/meshcore_admin_sheet.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_motion.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_setup.h"
#include "app/meshcore_trace.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_pthread.h"
#include "esp_system.h"
#include <stdio.h>
#include "lvgl/lvgl.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <sys/time.h>
#include <time.h>

static const char *TAG = "core5";
#define SD_MOUNT "/sdcard"
/* The flash's own store (0.9.11), used when there is no microSD. */
#define FLASH_MOUNT "/flash"
static const char *store_root; /* SD_MOUNT, FLASH_MOUNT or NULL (RAM only) */
static bool store_internal;
#define VALID_EPOCH 1735689600LL /* 2025-01-01: before it, the clock was never set */

static bool time_set; /* the system clock holds a real time */
static bool radio_time_real; /* the radio was given a real time (GPS, network, or the Tab5 clock holding one) */

/* 0.9.51: the Tab5's own clock (RX8130CE) keeps each time that arrives, in
 * UTC, with where it came from; written only when off by 2 s or more. */
static void keep_in_tab5_clock(int64_t epoch, meshcore_rtc_source_t source)
{
    bool written = false;
    esp_err_t err = tab5_rtc_keep(epoch, source, &written);
    if (err != ESP_OK && tab5_rtc_present())
        ESP_LOGW(TAG, "Tab5 clock: not written (%s)", esp_err_to_name(err));
    else if (written)
        ESP_LOGI(TAG, "Tab5 clock set (%s): it keeps the time while the Tab5 is off",
                 meshcore_rtc_source_name(source));
}

/* At start-up, before anything needs the time: the Tab5's clock, if it
 * kept a plausible one. A time it got from the GPS or the network is real
 * and goes to the radio too; one set by hand only sets the Tab5. */
static void time_from_tab5_clock(void)
{
    if (tab5_rtc_start() != ESP_OK) {
        ESP_LOGW(TAG, "Tab5 clock: RX8130CE not found, the time waits for the GPS or the network");
        return;
    }
    int64_t epoch = 0;
    meshcore_rtc_source_t source = MESHCORE_RTC_SOURCE_UNKNOWN;
    esp_err_t err = tab5_rtc_read(&epoch, &source);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "Tab5 clock: no time kept (%s), it waits for the GPS or the network",
                 err == ESP_ERR_INVALID_STATE ? "never set, or lost with the battery" : esp_err_to_name(err));
        return;
    }
    if (!meshcore_rtc_plausible(epoch, VALID_EPOCH)) {
        ESP_LOGI(TAG, "Tab5 clock: %lld is before 2025, not used", (long long)epoch);
        return;
    }
    struct timeval tv = {.tv_sec = (time_t)epoch, .tv_usec = 0};
    settimeofday(&tv, NULL);
    time_set = true;
    if (source == MESHCORE_RTC_SOURCE_REAL) {
        tab5_mesh_sync_clock(epoch);
        radio_time_real = true;
    }
    struct tm utc;
    time_t t = (time_t)epoch;
    gmtime_r(&t, &utc);
    ESP_LOGI(TAG, "time from the Tab5 clock: %04d-%02d-%02d %02d:%02d:%02d UTC (%s)%s", utc.tm_year + 1900,
             utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec, meshcore_rtc_source_name(source),
             radio_time_real ? ", radio asked too" : "");
}

static uint32_t uptime_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void log_line(lv_log_level_t level, const char *line)
{
    char clean[192];
    size_t n = strlen(line);
    if (n >= sizeof(clean))
        n = sizeof(clean) - 1;
    memcpy(clean, line, n);
    while (n > 0 && (clean[n - 1] == '\n' || clean[n - 1] == '\r'))
        --n;
    clean[n] = '\0';
    if (level >= LV_LOG_LEVEL_ERROR)
        ESP_LOGE("lvgl", "%s", clean);
    else
        ESP_LOGW("lvgl", "%s", clean);
    meshcore_logbook_add("lvgl", clean);
}

/* The status bar clock follows the system clock (set by the GPS or by hand). */
static meshcore_model_t *clock_model;
static void follow_clock(void)
{
    if (clock_model == NULL || !time_set)
        return;
    time_t now = time(NULL);
    struct tm local;
    if (localtime_r(&now, &local) == NULL)
        return;
    meshcore_device_status_t d = *meshcore_model_device(clock_model);
    d.has_clock = true;
    d.hour = (uint8_t)local.tm_hour;
    d.minute = (uint8_t)local.tm_min;
    meshcore_model_set_device(clock_model, &d);
}

/* Options > Horloge et heure: the zone always; a time set by hand when the
 * time is not automatic (then the GPS does not move it). */
/* ---- Secrets on the microSD (map keys here, Wi-Fi in tab5_wifi.c) ---------- */
static meshcore_keys_memory_t key_memory;
static meshcore_keys_file_t key_file;
static meshcore_keys_t map_keys;
static bool keys_on_card;

static const char *store_name(void) { return store_internal ? "the Tab5 memory" : "the microSD"; }

static void keys_file_read(void)
{
    const meshcore_wifi_cipher_t cipher = tab5_secrets_cipher("C5KY");
    char path[64];
    snprintf(path, sizeof(path), "%s/core5/keys.bin", store_root != NULL ? store_root : SD_MOUNT);
    switch (meshcore_keys_file_open(&key_file, path, &cipher)) {
    case MESHCORE_KEYS_FILE_EMPTY:
        ESP_LOGI(TAG, "map keys: in %s (core5/keys.bin), none yet", store_name());
        break;
    case MESHCORE_KEYS_FILE_READ:
        ESP_LOGI(TAG, "map keys: %u read from %s", meshcore_keys_file_count(&key_file), store_name());
        if (tab5_secrets_legacy_opened())
            (void)meshcore_keys_file_resave(&key_file);
        break;
    case MESHCORE_KEYS_FILE_REFUSED:
        ESP_LOGW(TAG, "map keys: core5/keys.bin not readable with this Tab5's key (another Tab5, or damaged); "
                      "kept until a key is saved");
        break;
    }
}

static meshcore_key_backend_t map_keys_backend(void)
{
    keys_on_card = store_root != NULL && tab5_secrets_ready();
    if (!keys_on_card) {
        ESP_LOGW(TAG, "map keys: %s, kept in RAM until restart",
                 store_root != NULL ? "no sealing key" : "no microSD and no internal storage");
        return meshcore_keys_memory_backend(&key_memory);
    }
    keys_file_read();
    meshcore_key_backend_t b = meshcore_keys_file_backend(&key_file);
    if (store_internal)
        b.description = N_("Tab5 memory, encrypted for this Tab5");
    return b;
}

/* 1.2.0: admin passwords of repeaters, per repeater (core5/admin.bin),
 * sealed like the map keys; RAM only without storage or sealing key. */
static meshcore_admin_file_t admin_file;

static void admin_passwords_init(void)
{
    bool kept = store_root != NULL && tab5_secrets_ready();
    if (!kept) {
        (void)meshcore_admin_file_open(&admin_file, NULL, NULL);
        ESP_LOGW(TAG, "admin passwords: %s, kept in RAM until restart",
                 store_root != NULL ? "no sealing key" : "no microSD and no internal storage");
    } else {
        const meshcore_wifi_cipher_t cipher = tab5_secrets_cipher("C5AD");
        char path[64];
        snprintf(path, sizeof(path), "%s/core5/admin.bin", store_root);
        switch (meshcore_admin_file_open(&admin_file, path, &cipher)) {
        case MESHCORE_ADMIN_FILE_READ:
            ESP_LOGI(TAG, "admin passwords: %u repeater(s) read from %s", meshcore_admin_file_count(&admin_file),
                     store_name());
            if (tab5_secrets_legacy_opened())
                (void)meshcore_admin_file_resave(&admin_file);
            break;
        case MESHCORE_ADMIN_FILE_REFUSED:
            ESP_LOGW(TAG, "admin passwords: core5/admin.bin not readable with this Tab5's key (another Tab5, or "
                          "damaged); kept until a password is saved");
            break;
        default:
            ESP_LOGI(TAG, "admin passwords: in %s (core5/admin.bin), none yet", store_name());
            break;
        }
    }
    meshcore_admin_store_t store = meshcore_admin_file_store(&admin_file);
    meshcore_admin_sheet_set_store(&store);
}

/* Options > Outils > Données de la microSD. */
static bool card_secrets(meshcore_card_secrets_t *out)
{
    memset(out, 0, sizeof(*out));
    /* 0.9.12: the card can be pulled out while running (then unmounted). */
    out->card = keys_on_card && store_root != NULL && meshcore_storage_is_dir(store_root);
    out->keys = meshcore_keys_file_count(&key_file);
    out->keys_readable = key_file.state != MESHCORE_KEYS_FILE_REFUSED;
    bool wifi_readable = false;
    int networks = tab5_wifi_card_networks(&wifi_readable);
    out->wifi_known = networks >= 0;
    out->wifi_networks = networks > 0 ? (unsigned int)networks : 0;
    out->wifi_readable = wifi_readable;
    return out->card;
}

static bool card_recover(meshcore_card_secrets_t *out)
{
    if (keys_on_card) {
        keys_file_read();
        meshcore_key_backend_t b = meshcore_keys_file_backend(&key_file);
        meshcore_keys_deinit(&map_keys);
        meshcore_keys_init(&map_keys, &b, false);
        meshcore_map_keys_changed();
    }
    if (keys_on_card)
        admin_passwords_init(); /* 1.2.0 */
    bool wifi = tab5_wifi_card_reload();
    ESP_LOGI(TAG, "microSD secrets read again: %u map key(s), Wi-Fi %s", meshcore_keys_file_count(&key_file),
             wifi ? "read" : "not read");
    return card_secrets(out);
}

static void apply_time(bool automatic, const char *zone, int hour, int minute)
{
    if (zone != NULL && zone[0] != '\0') {
        setenv("TZ", zone, 1);
        tzset();
    }
    if (!automatic && hour >= 0 && minute >= 0) { /* hour < 0: the zone only (1.0.8) */
        time_t now = time(NULL);
        struct tm local;
        localtime_r(&now, &local);
        if (!time_set) { /* a date as good as any: the GPS or the user gives a real one */
            local.tm_year = 2026 - 1900;
            local.tm_mon = 0;
            local.tm_mday = 1;
        }
        local.tm_hour = hour;
        local.tm_min = minute;
        local.tm_sec = 0;
        local.tm_isdst = -1;
        struct timeval tv = {.tv_sec = mktime(&local), .tv_usec = 0};
        settimeofday(&tv, NULL);
        time_set = true;
        keep_in_tab5_clock((int64_t)tv.tv_sec, MESHCORE_RTC_SOURCE_HAND);
    }
    follow_clock();
}

/* UTC from the GPS module, at most once a minute. */
static void gps_time(int64_t epoch)
{
    if (epoch < VALID_EPOCH || !meshcore_device_prefs()->time_auto)
        return;
    struct timeval tv = {.tv_sec = (time_t)epoch, .tv_usec = 0};
    settimeofday(&tv, NULL);
    /* The radio gets real time only, never a time set by hand. The first GPS
     * time also sets the C6L's clock (it has no GPS and, without Wi-Fi, no
     * other source); later ones only keep the Tab5's reference (0.8.0). */
    if (!radio_time_real) {
        tab5_mesh_sync_clock(epoch);
        radio_time_real = true;
        ESP_LOGI(TAG, "time from the GPS module: Tab5 set, C6L asked");
    } else {
        tab5_mesh_set_time(epoch);
    }
    time_set = true;
    keep_in_tab5_clock(epoch, MESHCORE_RTC_SOURCE_REAL);
    follow_clock();
}

/* UTC from the network (NTP, after each Wi-Fi connection): the Tab5's
 * clock and the C6L's, unless the user sets the time by hand. */
static void network_time(int64_t epoch)
{
    if (epoch < VALID_EPOCH || !meshcore_device_prefs()->time_auto) {
        ESP_LOGI(TAG, "network time not applied (time set by hand)");
        return;
    }
    struct timeval tv = {.tv_sec = (time_t)epoch, .tv_usec = 0};
    settimeofday(&tv, NULL);
    tab5_mesh_sync_clock(epoch);
    radio_time_real = true;
    ESP_LOGI(TAG, "time from the network (NTP): Tab5 set, C6L asked");
    time_set = true;
    keep_in_tab5_clock(epoch, MESHCORE_RTC_SOURCE_REAL);
    follow_clock();
}

static void clock_tick(lv_timer_t *t)
{
    (void)t;
    follow_clock();
}

/* Message history (0.9.16): <store>/core5/history, sealed with this
 * chip's key; written a few seconds after the last change. */
static meshcore_history_t history MESHCORE_PSRAM_BSS;
static meshcore_model_t *history_model;

/* Unix seconds, 0 while the clock is not set (NTP or GPS). */
static uint32_t epoch_now(void)
{
    time_t t = time(NULL);
    return t > 1700000000 ? (uint32_t)t : 0U;
}

static void history_tick(lv_timer_t *t)
{
    (void)t;
    unsigned int written = history.written, failed = history.failed, loaded = history.loaded;
    meshcore_history_tick(&history, history_model, uptime_ms(), epoch_now());
    if (history.loaded != loaded) /* a channel listed by the radio: its messages are back */
        ESP_LOGI(TAG, "history: %u channel(s) back, %u still waiting for the radio", history.loaded - loaded,
                 (unsigned)history.pending_count);
    if (history.failed != failed)
        ESP_LOGW(TAG, "history: a conversation could not be written to %s, tried again later", store_name());
    else if (history.written != written)
        ESP_LOGI(TAG, "history: %u conversation(s) written to %s", history.written - written, store_name());
}

/* 0.9.42: light animations (prefs animations): fades of the backlight by
 * the LEDC, the screen drawn once (docs/CONTRAINTES_TAB5.md). */
#define LIGHT_UP_MS 500U     /* first light, on the start-up screen */
#define REVEAL_OUT_MS 140U   /* start-up screen to Home: down... */
#define REVEAL_IN_MS 260U    /* ...Home drawn in the dark, then up */
#define CLOSE_FADE_MS 400U   /* restart: the closing screen fades to black */

static lv_obj_t *main_navigation; /* 0.9.53: its learned nodes, written before a restart */

/* Options > Language > RESTART (0.9.9): settings are already on the card. */
static void restart_now(void)
{
    ESP_LOGI(TAG, "restart asked by the Options (language, update or emergency wipe)");
    /* 0.9.27: a program on trial that the user drives as far as RESTART is
     * good. Before, a restart in its first 30 s (14/12: a new language
     * pack, 24 s after the start of 0.9.26) counted as a failure, and the
     * bootloader went back to the previous version. */
    tab5_ota_confirm();
    tab5_boot_guard_good(); /* driven as far as RESTART: the start went well */
    if (main_navigation != NULL) /* 0.9.53: written every 30 s otherwise */
        meshcore_navigation_save_now(main_navigation);
    if (history_model != NULL) {
        unsigned int written = history.written;
        if (!meshcore_history_flush(&history, history_model, uptime_ms(), epoch_now()))
            ESP_LOGW(TAG, "history: not all written before the restart");
        else
            ESP_LOGI(TAG, "history: kept before the restart (%u conversation(s) written now, %u kept in all)",
                     history.written - written, (unsigned)history.known_count);
    }
    /* Light off first: without it, the panel shows a cyan screen while the
     * chip resets, which looks like a crash (0.9.9 log). 0.9.42: with the
     * light animations, the closing screen drawn once, then a fade to black
     * by the LEDC (no redraw). */
    if (meshcore_motion_light()) {
        lv_obj_t *bye = meshcore_boot_screen_farewell(lv_layer_sys(), false, _("CORE5 restarts…"));
        if (bye != NULL)
            lv_refr_now(NULL);
        ESP_LOGI(TAG, "closing: fade to black (%u ms)", (unsigned)CLOSE_FADE_MS);
        tab5_board_backlight_fade(0, CLOSE_FADE_MS);
        vTaskDelay(pdMS_TO_TICKS(CLOSE_FADE_MS + 60U));
    }
    tab5_board_backlight(0);
    vTaskDelay(pdMS_TO_TICKS(200)); /* the serial log gets out, the light fades */
    esp_restart();
}

/* Emergency wipe (0.9.21, meshcore_wipe_sheet): nothing more written to the
 * history, not even at the restart; with a microSD in use, the internal
 * storage is wiped too (it may hold what was kept before the card). */
static const char *wipe_prepare(void)
{
    history_model = NULL;
    ESP_LOGW(TAG, "emergency wipe: history writes stopped");
    if (!store_internal && store_root != NULL && tab5_board_internal_storage(FLASH_MOUNT) == ESP_OK)
        return FLASH_MOUNT;
    return NULL;
}

/* 1.1.3 (issues #8 and #9): the careful start after brown-outs. */
static meshcore_weak_power_t weak = {100U, MESHCORE_WEAK_WIFI_NOW};
static unsigned int light_pref_at_start;
static unsigned int light_level(unsigned int wanted)
{
    bool moved = meshcore_device_prefs()->backlight != light_pref_at_start;
    return meshcore_weak_power_light(&weak, wanted, moved);
}

static void backlight(unsigned int percent) { tab5_board_backlight(light_level(percent)); }

/* AFTER_RADIO: Wi-Fi once the radio is ready, or after a while. */
static meshcore_model_t *wifi_model;
static uint32_t wifi_wait_from;
static void wifi_later(lv_timer_t *timer)
{
    bool radio = wifi_model != NULL && meshcore_model_link(wifi_model) == MESHCORE_LINK_CONNECTED;
    uint32_t waited = uptime_ms() - wifi_wait_from;
    if (!meshcore_weak_power_wifi_may_start(&weak, radio, waited))
        return;
    lv_timer_delete(timer);
    ESP_LOGI(TAG, "power: Wi-Fi started now (%s, %u s after start-up)", radio ? "the radio is ready" : "waited long enough",
             (unsigned)(waited / 1000U));
    if (wifi_model != NULL && tab5_wifi_start(wifi_model) != ESP_OK)
        ESP_LOGW(TAG, "Wi-Fi: not started");
}

static bool play_sound(meshcore_sound_t sound, unsigned int volume) { return tab5_audio_play(sound, volume); }

/* Free space on the microSD or the internal store (FAT has no statvfs here). */
static uint64_t card_free(const char *path)
{
    uint64_t total = 0, free_bytes = 0;
    const char *mount = path != NULL && strncmp(path, FLASH_MOUNT, strlen(FLASH_MOUNT)) == 0 ? FLASH_MOUNT : SD_MOUNT;
    return esp_vfs_fat_info(mount, &total, &free_bytes) == ESP_OK ? free_bytes : 0;
}

/* 0.9.53 (issue #6): the Tab5's memory more than half full: what takes it,
 * in the log (a 4 MB volume: a quick walk); 1.0.1: with or without a
 * microSD, and the files at its root too. */
/* 1.0.1: what a file or folder takes on the Tab5's FAT (4 KB blocks,
 * one per folder), recursively, 6 levels at most. */
static void disk_use(const char *path, int depth, uint64_t *bytes, unsigned *files)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return;
    if (!S_ISDIR(st.st_mode)) {
        *bytes += ((uint64_t)st.st_size + 4095U) / 4096U * 4096U;
        ++*files;
        return;
    }
    *bytes += 4096U;
    DIR *d = depth < 6 ? opendir(path) : NULL;
    if (d == NULL)
        return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        char sub[256];
        if ((size_t)snprintf(sub, sizeof(sub), "%.150s/%.100s", path, e->d_name) < sizeof(sub))
            disk_use(sub, depth + 1, bytes, files);
    }
    closedir(d);
}

static void tell_internal_use(void)
{
    uint64_t total = 0, free_bytes = 0;
    if (esp_vfs_fat_info(FLASH_MOUNT, &total, &free_bytes) != ESP_OK || total == 0 || free_bytes * 2U >= total)
        return;
    static meshcore_usage_t use MESHCORE_PSRAM_BSS;
    if (!meshcore_usage_scan(FLASH_MOUNT, &use, NULL)) {
        ESP_LOGW(TAG, "internal storage: %llu KB used, no core5 folder", (unsigned long long)((total - free_bytes) / 1024));
        return;
    }
    char line[256];
    size_t n = 0;
    uint64_t known = 0;
    for (int k = 0; k < MESHCORE_USAGE_COUNT; ++k) {
        known += use.bytes[k];
        if (use.files[k] > 0 && n < sizeof(line))
            n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s %llu KB (%u)", n ? ", " : "",
                                  meshcore_usage_name((meshcore_usage_kind_t)k),
                                  (unsigned long long)(use.bytes[k] / 1024), (unsigned)use.files[k]);
    }
    ESP_LOGW(TAG, "internal storage over half full: %s; %llu KB in nothing CORE5 lists", n ? line : "no files",
             (unsigned long long)((total - free_bytes - known) / 1024));
    /* 1.0.1: what each entry of the root and of core5/ takes, files counted
     * as the FAT holds them (4 KB at least); the rest is lost clusters. */
    static const char *const roots[] = {FLASH_MOUNT, FLASH_MOUNT "/core5"};
    uint64_t seen = 0;
    for (size_t r = 0; r < sizeof(roots) / sizeof(roots[0]); ++r) {
        DIR *d = opendir(roots[r]);
        if (d == NULL)
            continue;
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.' || (r == 0 && strcmp(e->d_name, "core5") == 0))
                continue;
            char path[160];
            if ((size_t)snprintf(path, sizeof(path), "%s/%.100s", roots[r], e->d_name) >= sizeof(path))
                continue;
            uint64_t bytes = 0;
            unsigned files = 0;
            disk_use(path, 0, &bytes, &files);
            seen += bytes;
            ESP_LOGW(TAG, "internal storage: %s %llu KB on disk (%u file(s))", path + strlen(FLASH_MOUNT) + 1,
                     (unsigned long long)(bytes / 1024), files);
        }
        closedir(d);
    }
    uint64_t used = total - free_bytes;
    ESP_LOGW(TAG, "internal storage: %llu KB used, %llu KB in files, %llu KB in no file (lost clusters?)",
             (unsigned long long)(used / 1024), (unsigned long long)(seen / 1024),
             (unsigned long long)(used > seen ? (used - seen) / 1024 : 0));
}

/* Options › Diagnostic › Memory (0.9.15): the heaps and both FAT volumes.
 * esp_vfs_fat_info fails at once on a volume not mounted (card pulled out,
 * internal storage unused while a microSD is in). */
static bool read_memory(meshcore_device_memory_t *out)
{
    out->ram.free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    out->ram.total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    out->ram_lowest = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    out->psram.free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    out->psram.total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    if (store_internal && esp_vfs_fat_info(FLASH_MOUNT, &out->flash.total, &out->flash.free) != ESP_OK)
        out->flash.total = out->flash.free = 0;
    if (esp_vfs_fat_info(SD_MOUNT, &out->card.total, &out->card.free) != ESP_OK)
        out->card.total = out->card.free = 0;
    return true;
}

/* Start-up screen (0.9.19): one line per step, drawn at once (the start runs
 * in this task, nothing else draws meanwhile); gone a little after "ready". */
static lv_obj_t *boot;

static void boot_step(int step, meshcore_boot_state_t state, const char *detail)
{
    tab5_boot_guard_beat();
    if (boot != NULL && meshcore_boot_screen_set(boot, step, state, detail))
        lv_refr_now(NULL);
}

static void boot_done_now(void);

/* 0.9.20: the first start after an update is "on trial". Still running
 * 30 s after "ready" (screens drawn, touch read, main loop turning): the
 * new program is kept. A crash or a freeze before (watchdog) and the
 * bootloader starts the previous one again. */
static void keep_new_program(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    tab5_ota_confirm();
}
/* 0.9.31: 30 s after "ready", this start went well. */
/* 0.9.34: a label's text changed while a draw thread was drawing it (the
 * large-text start-up freeze of 14/12): drawn from a copy now, and said in
 * the log to find who changes it. */
static void draw_guard_watch(lv_timer_t *timer)
{
    (void)timer;
    static uint32_t told;
    uint32_t changed = meshcore_draw_guard_changed();
    if (changed == told)
        return;
    char last[160];
    meshcore_draw_guard_last(last, sizeof(last));
    ESP_LOGW(TAG, "text changed while it was being drawn (%u in all, drawn from its copy): the last %s",
             (unsigned)changed, last);
    told = changed;
}

static void start_went_well(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    tab5_boot_guard_good();
}
static lv_obj_t *guard_notify; /* the navigation's banner */
static void tell_restored(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    /* 1.1.1: silent too when the starts failed on brown-outs (issue #9). */
    void (*show)(lv_obj_t *, const char *, const char *) =
        tab5_boot_guard_brownouts() > 0 ? meshcore_notify_show_system_silent : meshcore_notify_show_system;
    if (guard_notify != NULL)
        show(guard_notify, _("Safe start"),
             _("CORE5 did not finish starting twice in a row: the settings of the last good "
               "start are back (the others are kept in core5/config/prefs.bad.txt)."));
}
/* 1.0.9: the last run ended on a brown-out (the supply dropped): said on
 * screen, since it looks like a crash of CORE5 from the outside (issue #8:
 * a Tab5 with no battery on a computer's USB port). 1.1.1 (issue #9): with
 * no sound, the speaker's peak made a weak supply drop once more. */
static void tell_brownout(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    if (guard_notify == NULL)
        return;
    /* 1.1.3: what the careful start does, said. */
    static char text[512];
    snprintf(text, sizeof(text),
             weak.wifi == MESHCORE_WEAK_WIFI_HELD
                 ? _("The power supply dropped twice in a row. For this session: screen at %u %% and Wi-Fi off. "
                     "Without the battery, a computer's USB port is not enough: use a wall charger of at least 2 A, "
                     "or the battery.")
                 : _("The Tab5 restarted because its power supply dropped. For this session: screen at %u %% and "
                     "Wi-Fi after the radio. Without the battery, a computer's USB port may not be enough: use a wall "
                     "charger or the battery."),
             weak.light_max);
    meshcore_notify_show_system_silent(guard_notify, _("Power too weak"), text);
}
/* 0.9.42: the first light fades in from black once (the start-up screen);
 * without the light animations, or later, it just comes on. */
static bool lit;
static void light_up(void)
{
    unsigned int level = light_level(meshcore_device_prefs()->backlight);
    if (!lit && meshcore_motion_light())
        tab5_board_backlight_fade(level, LIGHT_UP_MS);
    else if (!lit)
        tab5_board_backlight(level);
    lit = true;
}

/* 0.9.42: Home is drawn while the light is down (its first full frame,
 * ~0.3 s, is not seen), then the light comes back. */
static void boot_reveal(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    boot_done_now();
    lv_refr_now(NULL);
    tab5_board_backlight_fade(light_level(meshcore_device_prefs()->backlight), REVEAL_IN_MS);
}

static void boot_done(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    if (meshcore_motion_light() && lv_timer_create(boot_reveal, REVEAL_OUT_MS + 20U, NULL) != NULL) {
        tab5_board_backlight_fade(0, REVEAL_OUT_MS);
        return;
    }
    boot_done_now();
}

static meshcore_model_t *setup_model; /* 0.9.21: the set-up assistant's radio */

static void boot_done_now(void)
{
    if (boot != NULL)
        lv_obj_delete(boot);
    boot = NULL;
    /* First start (no settings yet): the set-up assistant over the screens. */
    if (setup_model != NULL && meshcore_setup_needed()) {
        ESP_LOGI(TAG, "first start: set-up assistant");
        if (meshcore_setup_open(setup_model, false) == NULL)
            ESP_LOGW(TAG, "set-up assistant: could not open");
    }
    setup_model = NULL;
}

static void halt(const char *why)
{
    ESP_LOGE(TAG, "%s", why);
    for (;;)
        vTaskDelay(pdMS_TO_TICKS(1000));
}

/* Why the chip started: a crash or a brown-out shows here after the fact. */
static const char *reset_reason(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "CRASH (panic) - the previous run ended on an error";
    case ESP_RST_INT_WDT: return "CRASH (interrupt watchdog)";
    case ESP_RST_TASK_WDT: return "CRASH (task watchdog)";
    case ESP_RST_WDT: return "CRASH (watchdog)";
    case ESP_RST_BROWNOUT: return "BROWN-OUT (supply voltage dropped)";
    case ESP_RST_DEEPSLEEP: return "wake from deep sleep";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    default: return "other";
    }
}

/* CPU share of the busiest tasks since the last call (FreeRTOS run-time
 * stats): a task that hogs a core shows here. */
static void log_tasks(void)
{
#if CONFIG_FREERTOS_USE_TRACE_FACILITY && CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    enum { MAX_TASKS = 32 };
    static TaskStatus_t now[MAX_TASKS] MESHCORE_PSRAM_BSS;
    static struct { TaskHandle_t handle; configRUN_TIME_COUNTER_TYPE runtime; } last[MAX_TASKS];
    static unsigned int last_count;
    static configRUN_TIME_COUNTER_TYPE last_total;
    configRUN_TIME_COUNTER_TYPE total = 0;
    UBaseType_t n = uxTaskGetSystemState(now, MAX_TASKS, &total);
    configRUN_TIME_COUNTER_TYPE span = total - last_total;
    char line[200];
    int used = 0;
    if (last_total != 0 && span != 0) {
        /* the five busiest, CPU % of one core (two cores: up to 200 %) */
        bool shown[MAX_TASKS] = {false};
        for (int k = 0; k < 5; ++k) {
            int best = -1;
            configRUN_TIME_COUNTER_TYPE best_delta = 0;
            for (UBaseType_t i = 0; i < n; ++i) {
                configRUN_TIME_COUNTER_TYPE before = 0;
                for (unsigned int j = 0; j < last_count; ++j)
                    if (last[j].handle == now[i].xHandle)
                        before = last[j].runtime;
                /* A task ended and a new one took its handle (pthread of
                 * the network: "pthread 42936 %" in 0.5.3): count from 0. */
                configRUN_TIME_COUNTER_TYPE delta =
                    now[i].ulRunTimeCounter >= before ? now[i].ulRunTimeCounter - before : now[i].ulRunTimeCounter;
                if (delta > span)
                    delta = span;
                if (!shown[i] && (best < 0 || delta > best_delta)) {
                    best = (int)i;
                    best_delta = delta;
                }
            }
            if (best < 0)
                break;
            shown[best] = true;
            used += snprintf(line + used, sizeof(line) - (size_t)used, "%s%s %u%%", k ? ", " : "",
                             now[best].pcTaskName, (unsigned)((uint64_t)best_delta * 100 / span));
            if (used >= (int)sizeof(line))
                break;
        }
        ESP_LOGI(TAG, "tasks: %s", line);
    }
    last_count = 0;
    for (UBaseType_t i = 0; i < n && i < MAX_TASKS; ++i) {
        last[i].handle = now[i].xHandle;
        last[i].runtime = now[i].ulRunTimeCounter;
        last_count = (unsigned int)i + 1;
    }
    last_total = total;
#endif
}

/* Internal RAM low (0.9.3): said once every 30 s under 70 KB, with the
 * largest block. (0.9.2 named the tasks holding it with ESP-IDF's heap
 * task tracking, which crashed the Tab5 in a loop at start: removed.) */
static void log_ram_holders(void)
{
    static int64_t told;
    size_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    int64_t now = esp_timer_get_time();
    if (free_internal >= 70U * 1024U || (told != 0 && now - told < 30000000))
        return;
    told = now;
    ESP_LOGW(TAG, "internal RAM low: %u KB free, DMA-capable %u KB (largest block %u KB)",
             (unsigned)(free_internal / 1024U),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) / 1024U),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) / 1024U));
}

/* Notices of the portable code (settings read or saved...) in the log. */
static void notice_to_log(const char *area, const char *message)
{
    ESP_LOGI("core5", "%s: %s", area, message);
}

void app_main(void)
{
    meshcore_notice_set_sink(notice_to_log);
    tab5_romlog_start(); /* ROM messages (display underruns) into the USB log too */
    tab5_ota_boot_report(); /* 0.9.20: which slot, and a program refused at start-up */
    /* 0.9.2: the screen before the background work. This task runs LVGL;
     * it was at priority 1 under the map's download and decoding threads
     * (pthreads at 5): while tiles came, the screen waited (0.9.1 log:
     * pthreads 42 % and 30 %, about 2 images a second). Now LVGL runs at 3
     * (as its drawing threads), and the threads this task starts (tiles,
     * downloads, checks) at 2, their stacks in PSRAM: 24 KB of internal RAM
     * each given back (they never touch the flash). */
    vTaskPrioritySet(NULL, 3);
    esp_pthread_cfg_t threads = esp_pthread_get_default_config();
    threads.prio = 2;
    threads.stack_alloc_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    threads.inherit_cfg = false;
    if (esp_pthread_set_cfg(&threads) != ESP_OK)
        ESP_LOGW(TAG, "background threads: default settings kept");
    ESP_LOGI(TAG, "CORE5 %s (MeshCore par un compagnon USB, Bluetooth ou le Unit C6L, Wi-Fi par l'ESP32-C6)",
             MESHCORE_CORE5_VERSION);
    ESP_LOGI(TAG, "start: %s", reset_reason());
    if (tab5_board_init() != ESP_OK)
        halt("board: I2C, I/O expanders or screen not found");
    time_from_tab5_clock(); /* 0.9.51: the right time from the first screen */
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_touch_handle_t touch = NULL;
    if (tab5_board_display(&panel) != ESP_OK)
        halt("screen: the panel did not start");
    if (tab5_board_touch(&touch) != ESP_OK) {
        ESP_LOGW(TAG, "touch: not started, the screen will not answer fingers");
        touch = NULL;
    }
    bool card = tab5_board_sdcard(SD_MOUNT) == ESP_OK;
    /* No card (0.9.11): the settings go to the flash's own store. */
    store_internal = !card && tab5_board_internal_storage(FLASH_MOUNT) == ESP_OK;
    store_root = card ? SD_MOUNT : store_internal ? FLASH_MOUNT : NULL;
    /* 0.9.31: two starts in a row that did not finish put back the settings
     * of the last good start; four, the previous program. Before anything
     * reads the settings. */
    tab5_boot_guard_begin(store_root);
    /* The ESP32-C6 (Wi-Fi) powered early, as M5Stack's firmware does: it has
     * booted long before ESP-Hosted looks for it. 1.1.3: not after a
     * brown-out (the careful start powers it later, if at all); 1.1.5: after
     * the guard, which knows a USB reset during brown-outs too. */
    if (tab5_boot_guard_brownouts() == 0 && tab5_board_wifi_power(true) != ESP_OK)
        ESP_LOGW(TAG, "ESP32-C6 (Wi-Fi): could not be powered");

    lv_init();
    lv_tick_set_cb(uptime_ms);
    lv_log_register_print_cb(log_line);
    meshcore_logbook_set_clock(uptime_ms);
    lv_display_t *display = tab5_display_start(panel, touch);
    if (display == NULL)
        halt("LVGL: no memory for the display");

    /* microSD: Options (core5/config/prefs.txt), backups, logs, map tiles.
     * Without it, the internal store keeps everything but the map tiles. */
    if (store_root != NULL)
        meshcore_storage_set_free_hook(card_free);
    meshcore_map_set_internal_storage(store_internal ? FLASH_MOUNT : NULL);
    meshcore_map_set_storage(card ? SD_MOUNT : NULL);
    meshcore_device_set_storage(store_root);
    meshcore_device_set_storage_internal(store_internal);
    /* 1.1.3: the settings are read: the careful start's plan. */
    weak = meshcore_weak_power_plan(tab5_boot_guard_brownouts());
    light_pref_at_start = meshcore_device_prefs()->backlight;
    if (weak.light_max < 100U)
        ESP_LOGW(TAG, "power: careful start after %u brown-out(s) in a row: backlight at most %u %%, Wi-Fi %s",
                 (unsigned)tab5_boot_guard_brownouts(), weak.light_max,
                 weak.wifi == MESHCORE_WEAK_WIFI_HELD ? "off for this run" : "once the radio is ready");
    /* 0.9.49: what is learned of the repeaters (nodes.txt) stays in the
     * Tab5's own memory, card or not (mounted here also with a card). */
    meshcore_device_set_internal_storage(store_internal || tab5_board_internal_storage(FLASH_MOUNT) == ESP_OK ? FLASH_MOUNT
                                                                                                              : NULL);
    /* 1.0.1: with a microSD too (issue #6 log: 1 MB free). 1.0.2: here, once
     * the internal store is mounted: with a card it is mounted just above,
     * and 1.0.1 asked too early and said nothing (ArtGateOne's 1.0.1 log). */
    tell_internal_use();
    tab5_wifi_set_store(store_root, store_internal);
    /* Language (0.9.9): before anything shows text, the Wi-Fi notes
     * included; English unless core5/lang/<code>.lang says otherwise. */
    meshcore_device_apply_language();
    meshcore_device_apply_text_size(); /* 0.9.26: normal or large, before any text */
    /* 1.0.9: the full set of Chinese characters, when it was downloaded. */
    if (meshcore_cjk_font_load(store_root))
        ESP_LOGI(TAG, "Chinese characters: %u more from core5/fonts", (unsigned)meshcore_cjk_font_chars());
    meshcore_device_apply_palette(); /* 1.0.7: the colours, before any screen */
    meshcore_device_set_restart_hook(restart_now);
    tab5_ota_attach(display); /* 0.9.20: Options > Device > Update > INSTALL */
    meshcore_device_set_wipe_hook(wipe_prepare);
    meshcore_device_set_memory_hook(read_memory);
    meshcore_device_set_backlight_hook(backlight); /* before attach: no black veil */
    /* Speaker (0.9.0): notification chimes; without it, silent banners. */
    bool speaker = tab5_audio_init() == ESP_OK;
    if (speaker)
        meshcore_device_set_sound_hook(play_sound);
    meshcore_device_attach(display);
    meshcore_device_set_night_in_flush(true); /* 0.9.44: night vision in the flush */

    /* 0.9.19: the start-up screen, lit as soon as it is drawn (before, the
     * light came on with the screens, about 6 s after power-on). */
    boot = meshcore_boot_screen_create(lv_layer_top(), false, MESHCORE_CORE5_VERSION);
    int step_screen = meshcore_boot_screen_add(boot, _("Screen")), step_store = meshcore_boot_screen_add(boot, _("Storage"));
    int step_speaker = meshcore_boot_screen_add(boot, _("Speaker")), step_keys = meshcore_boot_screen_add(boot, _("Keys"));
    int step_wifi = meshcore_boot_screen_add(boot, _("Wi-Fi module")), step_screens = meshcore_boot_screen_add(boot, _("Screens"));
    int step_history = meshcore_boot_screen_add(boot, _("Message history")), step_gps = meshcore_boot_screen_add(boot, _("GPS"));
    int step_radio = meshcore_boot_screen_add(boot, _("LoRa radio"));
    if (boot == NULL)
        ESP_LOGW(TAG, "start-up screen: not enough memory, the light comes on with the screens");
    meshcore_boot_screen_set(boot, step_screen, MESHCORE_BOOT_DONE, tab5_board_screen_name());
    {
        char detail[MESHCORE_BOOT_TEXT_SIZE], size[24];
        uint64_t total = 0, free_bytes = 0;
        if (card && esp_vfs_fat_info(SD_MOUNT, &total, &free_bytes) == ESP_OK) {
            meshcore_memory_view_size(total, size, sizeof(size));
            snprintf(detail, sizeof(detail), _("microSD, %s"), size);
        } else {
            snprintf(detail, sizeof(detail), "%s", card ? _("microSD") : store_internal ? _("no microSD: Tab5 memory") : _("none: nothing kept"));
        }
        meshcore_boot_screen_set(boot, step_store, card ? MESHCORE_BOOT_DONE : MESHCORE_BOOT_WARNING, detail);
    }
    meshcore_boot_screen_set(boot, step_speaker, speaker ? MESHCORE_BOOT_DONE : MESHCORE_BOOT_WARNING,
                             speaker ? "ES8388" : _("not found: silent banners"));
    if (boot != NULL) {
        lv_refr_now(display);
        light_up();
    }

    /* Map API keys: on the microSD, sealed with this chip's key
     * (core5/keys.bin, tab5_secrets.c), so they survive restarts and updates;
     * RAM only without a card. No pretend answers to key checks. */
    meshcore_key_backend_t key_backend = map_keys_backend();
    meshcore_keys_init(&map_keys, &key_backend, false);
    meshcore_map_set_keys(&map_keys);
    admin_passwords_init(); /* 1.2.0 */
    meshcore_device_set_card_secrets_hooks(card_secrets, card_recover);
    boot_step(step_keys, store_root != NULL ? MESHCORE_BOOT_DONE : MESHCORE_BOOT_WARNING,
              card ? _("on the microSD") : store_internal ? _("in the Tab5 memory") : _("until the next restart"));

    /* The moving Vector field repaints the whole screen 25 times a second:
     * too much for software rendering at 1280 x 720. Still on the Tab5; the
     * touch rings remain. */
    meshcore_motion_set_animated(false);

    /* Real data only: no simulated mesh on the Tab5. The model is filled by
     * the Unit C6L on the Grove port (tab5_mesh, started below); without it
     * the screens stay empty ("AUCUN MODULE") and nothing goes on air. */
    static meshcore_model_t model MESHCORE_PSRAM_BSS; /* about 110 KB (500 nodes, 0.9.14) */
    meshcore_model_init(&model);
    setup_model = &model;
    /* Wi-Fi off until the C6 answers (crossed out, not an unknown state
     * that looked like full signal); the Wi-Fi manager then takes over.
     * Started before the screens are built (0.6.10): waking the C6 takes
     * about 2 s of waiting in its own task, building the screens about 4 s;
     * the Wi-Fi manager itself starts with the first LVGL loop. */
    meshcore_model_set_wifi(&model, MESHCORE_WIFI_OFF, false, 0);
    bool wifi;
    if (weak.wifi == MESHCORE_WEAK_WIFI_NOW) {
        wifi = tab5_wifi_start(&model) == ESP_OK;
        if (!wifi)
            ESP_LOGW(TAG, "Wi-Fi: not started");
        boot_step(step_wifi, wifi ? MESHCORE_BOOT_DONE : MESHCORE_BOOT_WARNING,
                  wifi ? _("ESP32-C6 waking up, it goes on by itself") : _("not started"));
    } else if (weak.wifi == MESHCORE_WEAK_WIFI_HELD) {
        wifi = tab5_wifi_hold(&model, _("Wi-Fi off for this session: the power supply dropped twice in a row. "
                                        "The Wi-Fi switch starts it.")) == ESP_OK;
        boot_step(step_wifi, MESHCORE_BOOT_WARNING, _("off: power supply too weak"));
    } else {
        wifi = tab5_wifi_hold(&model, _("Wi-Fi starts once the radio is ready (the power supply dropped).")) == ESP_OK;
        wifi_model = &model;
        wifi_wait_from = uptime_ms();
        if (lv_timer_create(wifi_later, 500, NULL) == NULL)
            (void)tab5_wifi_start(&model); /* no timer: now rather than never */
        boot_step(step_wifi, MESHCORE_BOOT_DONE, _("after the radio (power supply too weak)"));
    }
    boot_step(step_screens, MESHCORE_BOOT_RUNNING, NULL);

    lv_obj_t *navigation = meshcore_navigation_create(lv_screen_active());
    if (navigation == NULL)
        halt("screens: not enough memory");
    main_navigation = navigation;
    if (!meshcore_navigation_bind_model(navigation, &model))
        halt("model: could not bind the screens");
    boot_step(step_screens, MESHCORE_BOOT_DONE, NULL);
    /* History (0.9.16): the conversations of the last session, before the
     * C6L lists its contacts and channels (channels come back as listed). */
    if (store_root != NULL && tab5_secrets_ready()) {
        const meshcore_wifi_cipher_t cipher = tab5_secrets_cipher("C5HI");
        if (meshcore_history_start(&history, store_root, &cipher)) {
            history_model = &model;
            size_t n = meshcore_history_load(&history, &model, uptime_ms(), epoch_now());
            ESP_LOGI(TAG, "history: %u message(s) back from %s (%u conversation(s)%s), %u channel(s) waiting for the radio",
                     (unsigned)n, store_name(), history.loaded, history.refused ? ", some unreadable" : "",
                     (unsigned)history.pending_count);
            lv_timer_create(history_tick, 1000, NULL);
            char detail[MESHCORE_BOOT_TEXT_SIZE];
            snprintf(detail, sizeof(detail), _("%u message(s) back"), (unsigned)n);
            boot_step(step_history, MESHCORE_BOOT_DONE, detail);
        }
    } else {
        ESP_LOGW(TAG, "history: not kept (%s)", store_root == NULL ? "no microSD and no internal storage" : "no sealing key");
    }
    if (history_model == NULL)
        boot_step(step_history, MESHCORE_BOOT_WARNING, _("not kept"));
    meshcore_navigation_set_deferred(navigation, 100); /* one refresh per burst of radio frames */
    /* Battery: charging enabled, level and cable in the status bar. */
    if (tab5_power_start(&model) != ESP_OK)
        ESP_LOGW(TAG, "battery: power monitor not started, level unknown");
    clock_model = &model;
    meshcore_device_set_time_hook(apply_time);
    lv_timer_create(clock_tick, 30000, NULL);

    /* GPS module on the M5-Bus or a Unit GPS on the Grove port (0.9.51),
     * 5 V on since tab5_board_init; its speed is found by tab5_gps. */
    meshcore_gps_link_set_hint(_("Check the GPS: switches 2 and 7 ON on the GPS v2 module (another module: its TX on M5-Bus "
                                 "pin 15, RX on pin 16), or a Unit GPS on the Grove port. The speed is found by itself."));
    meshcore_gps_link_set_time_hook(gps_time);
    tab5_wifi_set_time_hook(network_time);
    /* Front camera for the QR code scanner: set up on its first use. */
    if (tab5_camera_attach() != ESP_OK)
        ESP_LOGW(TAG, "camera: scanner hooks not set");
    bool gps = tab5_gps_start() == ESP_OK;
    if (!gps)
        ESP_LOGW(TAG, "GPS: serial port not started");
    boot_step(step_gps, gps ? MESHCORE_BOOT_DONE : MESHCORE_BOOT_WARNING, gps ? _("listening") : _("not started"));
    meshcore_gps_link_start();

    /* Unit C6L (MeshCore companion) on the Grove port: start-up check, then
     * contacts, channels, messages and the actions of the screens. */
    bool mesh = tab5_mesh_start(&model) == ESP_OK;
    if (!mesh)
        ESP_LOGW(TAG, "C6L: Grove serial port not started");
    boot_step(step_radio, mesh ? MESHCORE_BOOT_RUNNING : MESHCORE_BOOT_WARNING,
              mesh ? _("looking for the radio module, it goes on by itself") : _("not started"));
    if (boot != NULL && lv_timer_create(boot_done, 700, NULL) == NULL)
        boot_done_now();

    lv_refr_now(display); /* a first frame before the light comes on */
    light_up();
    ESP_LOGI(TAG, "ready: %s, microSD %s%s", tab5_board_screen_name(), card ? "mounted" : "absent",
             store_internal ? ", settings in the internal storage" : "");
    draw_guard_watch(NULL); /* the start-up screen's */
    if (lv_timer_create(draw_guard_watch, 2000, NULL) == NULL)
        ESP_LOGW(TAG, "texts changed while drawn: not watched (no memory)");
    if (lv_timer_create(start_went_well, MESHCORE_BOOT_GUARD_GOOD_MS, NULL) == NULL)
        tab5_boot_guard_good();
    if (tab5_boot_guard_restored()) {
        guard_notify = meshcore_navigation_get_notify(navigation);
        (void)lv_timer_create(tell_restored, 2500, NULL); /* once the start-up screen is gone */
    }
    if (tab5_boot_guard_brownouts() > 0) { /* 1.1.5: a USB reset during brown-outs too */
        guard_notify = meshcore_navigation_get_notify(navigation);
        meshcore_logbook_add("power", "the last run ended on a brown-out: the supply dropped");
        /* After the safe-start note when both show (a banner at a time). */
        (void)lv_timer_create(tell_brownout, tab5_boot_guard_restored() ? 2500 + MESHCORE_NOTIFY_WARN_MS + 500 : 2500, NULL);
    }
    if (tab5_ota_on_trial()) {
        ESP_LOGI(TAG, "first start of this program after an update: kept in 30 s if all goes well");
        if (lv_timer_create(keep_new_program, 30000, NULL) == NULL)
            tab5_ota_confirm(); /* no timer: keep it rather than lose it at the next start */
    }
    ESP_LOGI(TAG, "memory left: internal %u KB (largest block %u KB), PSRAM %u KB",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));

    /* Every 10 s in the serial log: refreshes per second, pixels drawn, how
     * busy LVGL is, and the touch counters (beta measurements). */
    uint32_t window_start = uptime_ms(), busy_ms = 0;
    tab5_display_stats_t before;
    tab5_display_stats(&before);
    uint32_t card_check_at = uptime_ms();
    bool card_gone = false;
    for (;;) {
        uint32_t t0 = uptime_ms();
        tab5_boot_guard_beat();
        tab5_display_watch(); /* 1.1.2: late panel frames, MIPI-DSI errors (cyan-flash diagnostic) */
        /* microSD pulled out or put back (0.9.12): checked once a second with
         * a card in, every 5 s while the slot is empty. */
        if (t0 - card_check_at >= (card_gone ? 5000U : 1000U)) {
            card_check_at = t0;
            int change = tab5_board_sdcard_watch();
            if (change != 0) {
                card_gone = change < 0;
                meshcore_device_card_changed(change > 0);
            }
        }
        uint32_t wait = lv_timer_handler();
        tab5_romlog_drain();
        uint32_t t1 = uptime_ms();
        busy_ms += t1 - t0;
        if (t1 - window_start >= 10000) {
            tab5_display_stats_t st;
            tab5_display_stats(&st);
            uint32_t span = t1 - window_start;
            uint32_t frames = st.frames - before.frames;
            ESP_LOGI(TAG,
                     "perf: %u.%u frames/s, %u kpx/s, LVGL busy %u %% (refresh %u ms/s: layout %u, drawing %u, "
                     "turning %u; %u ms per frame), touch: %u presses, %u read errors, %u stuck, lost transfers %u",
                     (unsigned)(frames * 1000 / span), (unsigned)(frames * 10000 / span % 10),
                     (unsigned)((st.pixels - before.pixels) / span), (unsigned)(busy_ms * 100 / span),
                     (unsigned)((st.refresh_us - before.refresh_us) / span),
                     (unsigned)((st.layout_us - before.layout_us) / span),
                     (unsigned)((st.render_us - before.render_us) / span),
                     (unsigned)((st.flush_us - before.flush_us) / span),
                     (unsigned)(frames ? (st.refresh_us - before.refresh_us) / 1000 / frames : 0),
                     (unsigned)st.presses, (unsigned)st.touch_errors, (unsigned)st.touch_stuck,
                     (unsigned)st.lost);
            if (st.cpu_areas != before.cpu_areas) /* 1.0.8: kept from the PPA */
                ESP_LOGI(TAG, "display: %u thin area(s) turned by the CPU, not the PPA",
                         (unsigned)(st.cpu_areas - before.cpu_areas));
            if (st.night_us != before.night_us) /* 0.9.44: what the night vision costs */
                ESP_LOGI(TAG, "night vision: %u ms/s in the flush",
                         (unsigned)((st.night_us - before.night_us) / span));
            static bool capture_told;
            if (!capture_told && !tab5_romlog_checked())
                ESP_LOGW(TAG, "ROM messages do NOT reach this log: a screen flash (underrun) would not show here");
            capture_told = true;
            static unsigned int underruns_before;
            unsigned int underruns = tab5_romlog_underruns(true);
            if (underruns != underruns_before)
                ESP_LOGW(TAG, "display underruns: %u in 10 s (%u since start)", underruns - underruns_before,
                         underruns);
            underruns_before = underruns;
            /* 1.1.7: is the computer still reading the USB log? The cyan
             * flashes Pierre sees on the clock screensaver come only after
             * SEND OVER USB; this tells, in the logbook, when the USB log
             * stopped being read (its FIFO stays full) and when it came back. */
            static int usb_read_before = -1;
            int usb_read = usb_serial_jtag_ll_txfifo_writable() ? 1 : 0;
            if (usb_read != usb_read_before && usb_read_before >= 0)
                meshcore_logbook_add("usb", usb_read ? "USB log read again by the computer"
                                                     : "USB log no longer read (cable to a computer, nothing reading)");
            usb_read_before = usb_read;
            char power[96];
            tab5_power_describe(power, sizeof(power));
            static uint32_t mesh_before;
            uint32_t mesh_us = tab5_mesh_busy_us();
            ESP_LOGI(TAG, "battery: %s; time in the loop: radio link %u ms/s, touch reads %u ms/s", power,
                     (unsigned)((mesh_us - mesh_before) / span), (unsigned)((st.touch_us - before.touch_us) / span));
            mesh_before = mesh_us;
            /* Internal RAM: the microSD, the C6 link and TLS draw on it
             * (0.6.8: exhausted during tile downloads). */
            ESP_LOGI(TAG, "memory: internal %u KB free (lowest %u KB, largest block %u KB), PSRAM %u KB",
                     (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                     (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
                     (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
                     (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
            /* 1.0.1 (issue #5: "gaps in some usernames"): characters no
             * font could draw, told when new ones appear. */
            static size_t missing_told;
            uint32_t missing[32];
            size_t missing_n = meshcore_emoji_missing(missing, 32);
            if (missing_n > missing_told) {
                char codes[32 * 9 + 1];
                size_t at = 0;
                for (size_t k = 0; k < missing_n && k < 32 && at < sizeof(codes); ++k)
                    at += (size_t)snprintf(codes + at, sizeof(codes) - at, " %04lX", (unsigned long)missing[k]);
                ESP_LOGW(TAG, "text: no glyph for%s%s", codes, missing_n >= 32 ? " (32 first)" : "");
                missing_told = missing_n;
            }
            uint32_t polls = st.int_polls - before.int_polls;
            if (polls > 0)
                ESP_LOGI(TAG, "touch INT: low in %u %% of polls; polls with a finger: %u with INT low, %u with INT high",
                         (unsigned)((st.int_low - before.int_low) * 100U / polls),
                         (unsigned)(st.touch_int_low - before.touch_int_low),
                         (unsigned)(st.touch_int_high - before.touch_int_high));
            log_tasks();
            log_ram_holders();
            before = st;
            busy_ms = 0;
            window_start = t1;
        }
        if (wait == LV_NO_TIMER_READY || wait > 33)
            wait = 33;
        vTaskDelay(pdMS_TO_TICKS(wait > 0 ? wait : 1));
    }
}
