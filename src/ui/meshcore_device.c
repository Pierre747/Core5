#define _POSIX_C_SOURCE 200809L
#include "meshcore_device.h"
#include "meshcore_night.h"
#include "meshcore_map.h"
#include "app/meshcore_sun.h"
#include "app/meshcore_tiles.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_lang.h"
#include "app/meshcore_attr.h"
#include "app/meshcore_logbook.h"
#include "app/meshcore_backlight_test.h"
#include "app/meshcore_random.h"
#include "app/meshcore_seen.h"
#include "app/meshcore_quick_replies.h"
#include "app/meshcore_sha256.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_trace.h"
#include "app/meshcore_tzauto.h"
#include "meshcore_keyboard.h"
#include "meshcore_pinpad.h"
#include "meshcore_screensaver.h"
#include "meshcore_statusbar.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define TICK_MS 250U
#define DOUBLE_TOUCH_MS 450U
#define SAVER_PERCENT 10U /* backlight of the screensaver */
#define EPOCH_2026 1767225600LL /* before: the date is not known */
#define PIN_SALT 16U
#define PIN_ROUNDS 10000U       /* about 0.1 s on the Tab5 */
#define PIN_TRIES 5U            /* wrong codes before a wait */
#define PIN_WAIT_S 30U
#define PIN_WAIT_MAX_S 300U

static meshcore_battery_log_t battery_log MESHCORE_PSRAM_BSS;
static char battery_text[MESHCORE_BATTERY_LOG_SAMPLES * MESHCORE_BATTERY_LOG_LINE] MESHCORE_PSRAM_BSS;

static struct {
    meshcore_prefs_t prefs;
    bool ready;
    char root[MESHCORE_STORAGE_PATH_SIZE];
    lv_display_t *display;
    bool night_in_flush, night_drawn; /* 0.9.44 */
    lv_obj_t *night, *veil, *sleep, *lock, *lock_time, *lock_date, *saver;
    lv_timer_t *timer;
    bool asleep, locked;
    bool dark;          /* asleep, screen off (no screensaver, or its time is up) */
    uint32_t asleep_at; /* lv_tick of going to sleep */
    bool (*saver_source)(meshcore_screensaver_info_t *, void *);
    void *saver_context;
    uint32_t last_touch;
    void (*backlight)(unsigned int);
    bool (*backlight_test)(unsigned int, unsigned int); /* 1.1.7: frequency (Hz) and level */
    void (*time)(bool, const char *, int, int);
    bool (*secrets)(meshcore_card_secrets_t *);
    bool (*recover)(meshcore_card_secrets_t *);
    meshcore_bt_t bt;
    bool bt_ready;
    /* 0.9.8 */
    int64_t (*now)(void);
    int64_t dnd_snooze_until; /* the schedule set aside until then (switched off in its window) */
    bool dnd_was;             /* for the logbook: a change of state */
    /* 1.0.12, automatic night vision: what the schedule wanted last (-1
     * unknown), for which settings, and when it was last worked out. A
     * change by hand holds until the schedule's next turn. */
    int night_auto_last;
    uint32_t night_auto_key, night_auto_at;
    bool updating;            /* 0.9.22: an update downloads or waits for its restart */
    bool battery_loaded;      /* core5/battery.txt read (once the date is known) */
    bool pin_loaded, pin_has;
    uint8_t pin_salt[PIN_SALT], pin_hash[MESHCORE_SHA256_SIZE];
    unsigned int pin_fails;
    uint32_t pin_wait_until, pin_wait_ms; /* lv_tick; 0: no wait */
    bool pin_wait_shown;                  /* the keypad says to wait */
    lv_obj_t *pinpad, *lock_word, *lock_hint;
} dev MESHCORE_PSRAM_BSS;

static void ensure(void)
{
    if (!dev.ready) {
        meshcore_prefs_defaults(&dev.prefs);
        dev.ready = true;
    }
}

meshcore_bt_t *meshcore_device_bt(void)
{
    if (!dev.bt_ready) {
        meshcore_bt_init(&dev.bt, true);
        dev.bt_ready = true;
    }
    return &dev.bt;
}

static bool prefs_path(char *out, size_t size)
{
    int n = snprintf(out, size, "%s/core5/config/prefs.txt", dev.root);
    return dev.root[0] != '\0' && n > 0 && (size_t)n < size;
}

static void save(void)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 32], dir[MESHCORE_STORAGE_PATH_SIZE + 32], text[1024];
    if (!prefs_path(path, sizeof(path)) || !meshcore_storage_is_dir(dev.root))
        return;
    snprintf(dir, sizeof(dir), "%s/core5/config", dev.root);
    size_t n = meshcore_prefs_write(&dev.prefs, text, sizeof(text));
    if (n == 0 || !meshcore_storage_make_dirs(dir) || !meshcore_storage_write_atomic(path, text, n))
        LV_LOG_WARN("Options: settings not written to the microSD");
}

/* The backlight the settings and the sleep state ask for now. */
static unsigned int light_now(void)
{
    return !dev.asleep ? dev.prefs.backlight
           : dev.dark  ? 0U
                       : (dev.prefs.backlight < SAVER_PERCENT ? dev.prefs.backlight : SAVER_PERCENT);
}

/* What the settings do on screen. */
static void apply(void)
{
    meshcore_keyboard_set_letters(dev.prefs.layout);
    meshcore_screensaver_set_style(dev.saver, dev.prefs.saver_style); /* 1.0.9 */
    meshcore_statusbar_set_24h(dev.prefs.clock_24h);
    bool night = dev.prefs.theme == MESHCORE_THEME_NIGHT;
    if (dev.night != NULL) /* 0.9.44: the firmware's flush does it, the overlay stays hidden */
        lv_obj_set_hidden(dev.night, !night || dev.night_in_flush);
    if (dev.night_in_flush && night != dev.night_drawn && dev.display != NULL) {
        dev.night_drawn = night; /* everything again, in red or in colour */
        lv_obj_invalidate(lv_display_get_screen_active(dev.display));
    }
    unsigned int level = light_now();
    if (dev.backlight != NULL)
        dev.backlight(level);
    if (dev.veil != NULL) {
        /* No hardware: a black veil, 0 at 100 %, 200 at 10 %, 220 at 1 % (1.1.4). */
        unsigned int opa = dev.backlight != NULL ? 0U : (100U - dev.prefs.backlight) * 200U / 90U;
        lv_obj_set_style_bg_opa(dev.veil, (lv_opa_t)opa, 0);
        lv_obj_set_hidden(dev.veil, opa == 0);
    }
    meshcore_bt_t *bt = meshcore_device_bt();
    meshcore_bt_set_enabled(bt, dev.prefs.bluetooth, lv_tick_get());
    /* The zone always, automatic time or not (1.0.8, issue #8: with the
     * time set by hand, a new zone never reached the clock). */
    if (dev.time != NULL)
        dev.time(dev.prefs.time_auto, meshcore_prefs_timezone(dev.prefs.timezone)->posix, -1, -1);
}

const meshcore_prefs_t *meshcore_device_prefs(void)
{
    ensure();
    return &dev.prefs;
}

void meshcore_device_set_prefs(const meshcore_prefs_t *prefs)
{
    if (prefs == NULL)
        return;
    ensure();
    meshcore_prefs_t before = dev.prefs;
    dev.prefs = *prefs;
    meshcore_prefs_sanitize(&dev.prefs);
    if (memcmp(&before, &dev.prefs, sizeof(before)) == 0)
        return;
    apply();
    save();
    char line[96];
    snprintf(line, sizeof(line), "settings: theme %s, backlight %u %%, keyboard %s",
             meshcore_prefs_theme_name(dev.prefs.theme), dev.prefs.backlight, meshcore_prefs_layout_name(dev.prefs.layout));
    meshcore_logbook_add("options", line);
}

void meshcore_device_set_storage(const char *root)
{
    ensure();
    snprintf(dev.root, sizeof(dev.root), "%s", root != NULL ? root : "");
    meshcore_seen_set_storage(dev.root); /* nodes already announced (0.8.2) */
    meshcore_quick_replies_set_storage(dev.root); /* 0.9.44 */
    meshcore_battery_log_init(&battery_log); /* read again from this card once the date is known */
    dev.battery_loaded = false;
    dev.pin_loaded = false;
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    static uint8_t text[2048] MESHCORE_PSRAM_BSS;
    size_t size = 0;
    if (prefs_path(path, sizeof(path)) && meshcore_storage_read(path, text, sizeof(text) - 1, &size)) {
        text[size] = '\0';
        meshcore_prefs_read(&dev.prefs, (const char *)text);
    }
    apply();
}

static meshcore_device_memory_hook_t memory_hook;

void meshcore_device_set_memory_hook(meshcore_device_memory_hook_t hook) { memory_hook = hook; }

bool meshcore_device_memory(meshcore_device_memory_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    if (memory_hook != NULL) {
        (void)memory_hook(out); /* what it could not measure stays at zero */
        return true;
    }
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    out->ram.free = mon.free_size;
    out->ram.total = mon.total_size;
    if (mon.max_used <= mon.total_size)
        out->ram_lowest = mon.total_size - mon.max_used;
#ifndef ESP_PLATFORM
    const char *root = meshcore_device_storage();
    if (root != NULL && root[0] != '\0' && !meshcore_device_storage_internal())
        (void)meshcore_storage_space(root, &out->card.total, &out->card.free);
#endif
    return true;
}

static void (*restart_hook)(void);
static meshcore_install_hooks_t install_hooks;

void meshcore_device_set_install_hooks(const meshcore_install_hooks_t *hooks)
{
    if (hooks != NULL && hooks->start != NULL && hooks->progress != NULL)
        install_hooks = *hooks;
    else
        memset(&install_hooks, 0, sizeof(install_hooks));
}

bool meshcore_device_can_install(void) { return install_hooks.start != NULL; }

bool meshcore_device_install_start(const char *url, uint32_t size)
{
    return install_hooks.start != NULL && url != NULL && url[0] != '\0' && install_hooks.start(url, size);
}

meshcore_install_progress_t meshcore_device_install_progress(void)
{
    meshcore_install_progress_t p;
    memset(&p, 0, sizeof(p));
    if (install_hooks.progress != NULL)
        install_hooks.progress(&p);
    return p;
}

void meshcore_device_install_stop(void)
{
    if (install_hooks.stop != NULL)
        install_hooks.stop();
}

void meshcore_device_set_restart_hook(void (*hook)(void)) { restart_hook = hook; }

static const char *(*wipe_hook)(void);
void meshcore_device_set_wipe_hook(const char *(*prepare)(void)) { wipe_hook = prepare; }
const char *meshcore_device_wipe_prepare(void) { return wipe_hook != NULL ? wipe_hook() : NULL; }
bool meshcore_device_can_restart(void) { return restart_hook != NULL; }

bool meshcore_device_restart(const char *why)
{
    if (restart_hook == NULL)
        return false;
    char line[96];
    snprintf(line, sizeof(line), "restart asked: %s", why != NULL ? why : "?");
    meshcore_logbook_add("options", line);
    meshcore_notice("ui", "%s", line);
    restart_hook();
    return true;
}

bool meshcore_device_apply_language(void)
{
    ensure();
    meshcore_i18n_stats_t st;
    bool ok = meshcore_lang_apply(dev.root, dev.prefs.language, &st);
    char line[96];
    if (strcmp(dev.prefs.language, "en") == 0)
        snprintf(line, sizeof(line), "language: English (built in)");
    else if (ok)
        snprintf(line, sizeof(line), "language: %s pack%s, %u texts, %u set aside", dev.prefs.language,
                 meshcore_lang_from_builtin() ? " (built in)" : " (microSD)", st.taken, st.refused);
    else
        snprintf(line, sizeof(line), "language: %s pack missing or unreadable, English used", dev.prefs.language);
    meshcore_logbook_add("options", line);
    return ok;
}

bool meshcore_device_apply_text_size(void)
{
    ensure();
    bool ok = meshcore_typography_set_large(dev.prefs.text_large);
    meshcore_logbook_add("options", !ok ? "text size: fonts already in use, the new size waits for a restart"
                                    : dev.prefs.text_large ? "text size: large" : "text size: normal");
    return ok;
}

void meshcore_device_apply_palette(void)
{
    ensure();
    meshcore_theme_use(dev.prefs.palette);
    meshcore_night_set_light(dev.prefs.palette == MESHCORE_PALETTE_DAY); /* 1.0.9 */
    meshcore_tiles_set_light_theme(dev.prefs.palette == MESHCORE_PALETTE_DAY); /* 1.0.11 */
    char line[64];
    snprintf(line, sizeof(line), "palette: %s", meshcore_prefs_palette_name(dev.prefs.palette));
    meshcore_logbook_add("options", line);
}

const char *meshcore_device_storage(void) { return dev.root; }

static char internal_root[64]; /* 0.9.49 */

void meshcore_device_set_internal_storage(const char *root)
{
    snprintf(internal_root, sizeof(internal_root), "%s", root != NULL ? root : "");
}

const char *meshcore_device_internal_storage(void)
{
    return internal_root[0] != '\0' ? internal_root : dev.root;
}

static bool storage_internal;
static unsigned int card_generation;

void meshcore_device_card_changed(bool present)
{
    ++card_generation;
    meshcore_logbook_add("options", present ? "microSD back: settings written to it again" : "microSD removed: settings kept in RAM");
    if (present)
        save(); /* what changed while it was out */
}

unsigned int meshcore_device_card_generation(void) { return card_generation; }
void meshcore_device_set_storage_internal(bool internal) { storage_internal = internal; }
bool meshcore_device_storage_internal(void) { return storage_internal && dev.root[0] != '\0'; }

void meshcore_device_set_backlight_hook(void (*hook)(unsigned int percent))
{
    dev.backlight = hook;
    apply();
}

void meshcore_device_set_backlight_test_hook(bool (*hook)(unsigned int hz, unsigned int percent))
{
    dev.backlight_test = hook;
}

bool meshcore_device_backlight_test(unsigned int hz, unsigned int percent)
{
    if (hz == 0U) { /* the test is over: the usual frequency, the settings' level */
        bool done = dev.backlight_test == NULL || dev.backlight_test(MESHCORE_BACKLIGHT_NORMAL_HZ, light_now());
        if (dev.backlight != NULL)
            dev.backlight(light_now());
        char line[96];
        snprintf(line, sizeof(line), "backlight test over: %u Hz, %u %% again", MESHCORE_BACKLIGHT_NORMAL_HZ, light_now());
        meshcore_logbook_add("options", line);
        meshcore_notice("options", "%s", line);
        return done;
    }
    bool set = dev.backlight_test != NULL && dev.backlight_test(hz, percent);
    char line[96];
    snprintf(line, sizeof(line), "backlight test: %u Hz at %u %%%s", hz, percent,
             set ? "" : (dev.backlight_test != NULL ? " (frequency refused)" : " (no backlight here)"));
    meshcore_logbook_add("options", line); /* with the time: compared with what was seen */
    meshcore_notice("options", "%s", line);
    return set;
}

void meshcore_device_set_time_hook(void (*hook)(bool, const char *, int, int))
{
    dev.time = hook;
    /* 1.0.8 (issue #8): the settings are read before the hook is set (the
     * storage comes first at start): their zone goes to the clock now, else
     * the clock showed UTC until a setting changed. */
    if (hook != NULL) {
        ensure();
        hook(dev.prefs.time_auto, meshcore_prefs_timezone(dev.prefs.timezone)->posix, -1, -1);
    }
}

static bool (*sound_hook)(meshcore_sound_t, unsigned int);
static unsigned int sounds;

void meshcore_device_set_sound_hook(bool (*hook)(meshcore_sound_t, unsigned int)) { sound_hook = hook; }

bool meshcore_device_play(meshcore_sound_t sound, bool force)
{
    if (!force && (!dev.prefs.sound || meshcore_device_dnd()))
        return false;
    if (dev.prefs.volume == 0 || sound >= MESHCORE_SOUND_COUNT)
        return false;
    ++sounds;
    return sound_hook != NULL && sound_hook(sound, dev.prefs.volume);
}

unsigned int meshcore_device_sounds(void) { return sounds; }

static unsigned int taps;

bool meshcore_device_taps_on(void)
{
    return dev.prefs.sound && dev.prefs.touch_sound && dev.prefs.volume > 0 && !meshcore_device_dnd();
}

bool meshcore_device_tap(void)
{
    if (!meshcore_device_taps_on())
        return false;
    ++taps;
    return sound_hook != NULL && sound_hook(MESHCORE_SOUND_CLICK, dev.prefs.volume);
}

unsigned int meshcore_device_taps(void) { return taps; }

void meshcore_device_set_card_secrets_hooks(bool (*describe)(meshcore_card_secrets_t *),
                                            bool (*recover)(meshcore_card_secrets_t *))
{
    dev.secrets = describe;
    dev.recover = recover;
}

bool meshcore_device_card_secrets_available(void) { return dev.secrets != NULL && dev.recover != NULL; }

bool meshcore_device_card_secrets(meshcore_card_secrets_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    return dev.secrets != NULL && dev.secrets(out);
}

bool meshcore_device_card_recover(meshcore_card_secrets_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    bool ok = dev.recover != NULL && dev.recover(out);
    meshcore_logbook_add("options", ok ? "keys and passwords read again from the microSD" : "could not read the microSD again");
    return ok;
}

void meshcore_device_set_time(int hour, int minute)
{
    if (dev.time != NULL && hour >= 0 && hour < 24 && minute >= 0 && minute < 60)
        dev.time(false, meshcore_prefs_timezone(meshcore_device_prefs()->timezone)->posix, hour, minute);
}

/* ---- Clock, Ne pas déranger, time zone, battery (0.9.8) ---------------------------------- */

void meshcore_device_set_clock_hook(int64_t (*now)(void)) { dev.now = now; }

int64_t meshcore_device_now(void)
{
    int64_t t = dev.now != NULL ? dev.now() : (int64_t)time(NULL);
    return t >= EPOCH_2026 ? t : 0;
}

/* Minute of the local day and seconds into that minute; false: no date. */
static bool local_minute(int64_t t, unsigned int *minute, unsigned int *second)
{
    time_t tt = (time_t)t;
    struct tm local;
    if (t < EPOCH_2026 || localtime_r(&tt, &local) == NULL)
        return false;
    *minute = (unsigned int)(local.tm_hour * 60 + local.tm_min) % 1440U;
    *second = (unsigned int)local.tm_sec % 60U;
    return true;
}

/* 1.0.12: 1 night vision wanted, 0 not, -1 unknown (no date yet). SUN
 * without any position: the hours instead. */
static int night_auto_wanted(void)
{
    int64_t t = meshcore_device_now();
    unsigned int minute, second;
    if (dev.prefs.night_auto == MESHCORE_NIGHT_AUTO_OFF || t == 0)
        return -1;
    if (dev.prefs.night_auto == MESHCORE_NIGHT_AUTO_SUN) {
        meshcore_map_position_t pos;
        meshcore_map_position(&pos);
        bool down;
        if (pos.source != MESHCORE_MAP_POSITION_NONE &&
            meshcore_sun_down(pos.point.latitude, pos.point.longitude, (time_t)t, &down))
            return down ? 1 : 0;
    }
    if (!local_minute(t, &minute, &second))
        return -1;
    return meshcore_prefs_night_hours_at(&dev.prefs, minute) ? 1 : 0;
}

#define NIGHT_AUTO_EVERY_MS 20000U
static void night_auto_step(void)
{
    uint32_t key = (uint32_t)dev.prefs.night_auto << 24 | dev.prefs.night_from << 12 | dev.prefs.night_to;
    if (key != dev.night_auto_key) { /* new settings: worked out again now */
        dev.night_auto_key = key;
        dev.night_auto_last = -1;
    } else if (dev.night_auto_last >= 0 && lv_tick_elaps(dev.night_auto_at) < NIGHT_AUTO_EVERY_MS) {
        return;
    }
    dev.night_auto_at = lv_tick_get();
    int want = night_auto_wanted();
    if (want < 0 || want == dev.night_auto_last)
        return;
    dev.night_auto_last = want;
    bool night = dev.prefs.theme == MESHCORE_THEME_NIGHT;
    if (night == (want == 1))
        return;
    meshcore_prefs_t p = dev.prefs;
    p.theme = want == 1 ? MESHCORE_THEME_NIGHT : MESHCORE_THEME_VIOLET;
    meshcore_logbook_add("options", want == 1 ? "night vision: on by itself" : "night vision: off by itself");
    meshcore_device_set_prefs(&p);
    dev.night_auto_key = key; /* set_prefs keeps the same settings */
}

/* The schedule covers now (the snooze aside). */
static bool scheduled_now(int64_t t, unsigned int *minute, unsigned int *second)
{
    return dev.prefs.dnd_schedule && local_minute(t, minute, second) &&
           meshcore_prefs_dnd_scheduled_at(&dev.prefs, *minute);
}

bool meshcore_device_dnd(void)
{
    ensure();
    if (dev.prefs.dnd)
        return true;
    int64_t t = meshcore_device_now();
    unsigned int minute, second;
    return t != 0 && t >= dev.dnd_snooze_until && scheduled_now(t, &minute, &second);
}

void meshcore_device_set_dnd(bool on)
{
    ensure();
    meshcore_prefs_t p = dev.prefs;
    p.dnd = on;
    int64_t t = meshcore_device_now();
    unsigned int minute, second;
    if (on)
        dev.dnd_snooze_until = 0;
    else if (t != 0 && scheduled_now(t, &minute, &second)) /* off until the window ends */
        dev.dnd_snooze_until = t - second + (int64_t)((dev.prefs.dnd_to + 1440U - minute) % 1440U) * 60;
    meshcore_device_set_prefs(&p);
}

void meshcore_device_dnd_text(char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (!dev.prefs.dnd && meshcore_device_dnd()) {
        char hm[12];
        meshcore_statusbar_hm_text(dev.prefs.dnd_to / 60U, dev.prefs.dnd_to % 60U, hm, sizeof(hm));
        snprintf(out, size, _("scheduled, until %s"), hm);
    }
}

void meshcore_device_position(double latitude, double longitude)
{
    ensure();
    if (!dev.prefs.timezone_auto)
        return;
    int z = meshcore_tzauto_zone(latitude, longitude);
    if (z < 0 || (unsigned int)z == dev.prefs.timezone)
        return;
    meshcore_prefs_t p = dev.prefs;
    p.timezone = (unsigned int)z;
    meshcore_device_set_prefs(&p);
    char line[128];
    snprintf(line, sizeof(line), "time zone: %s, from the position", meshcore_prefs_timezone(p.timezone)->label);
    meshcore_logbook_add("options", line);
}

static bool battery_path(char *out, size_t size)
{
    int n = snprintf(out, size, "%s/core5/battery.txt", dev.root);
    return dev.root[0] != '\0' && n > 0 && (size_t)n < size;
}

static struct {
    bool known, cable;
    uint8_t level;
} power_now;

void meshcore_device_power(bool *known, uint8_t *level, bool *cable)
{
    if (known != NULL)
        *known = power_now.known;
    if (level != NULL)
        *level = power_now.level;
    if (cable != NULL)
        *cable = power_now.cable;
}

void meshcore_device_battery(bool has_battery, uint8_t level, bool charging, bool external)
{
    ensure();
    power_now.known = has_battery && level <= 100;
    power_now.level = power_now.known ? level : 0;
    power_now.cable = external || (has_battery && charging);
    int64_t t = meshcore_device_now();
    if (!has_battery || t == 0)
        return;
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    bool card = battery_path(path, sizeof(path)) && meshcore_storage_is_dir(dev.root);
    if (!dev.battery_loaded) { /* the day before this start, once the date is known */
        dev.battery_loaded = true;
        size_t size = 0;
        if (card && meshcore_storage_read(path, (uint8_t *)battery_text, sizeof(battery_text) - 1, &size)) {
            battery_text[size] = '\0';
            meshcore_battery_log_read(&battery_log, battery_text, t);
        }
    }
    if (!meshcore_battery_log_offer(&battery_log, t, level, charging, external) || !card)
        return;
    size_t n = meshcore_battery_log_write(&battery_log, battery_text, sizeof(battery_text));
    if (n == 0 || !meshcore_storage_write_atomic(path, battery_text, n))
        LV_LOG_WARN("Options: battery curve not written to the microSD");
}

const meshcore_battery_log_t *meshcore_device_battery_log(void) { return &battery_log; }

/* ---- PIN code (0.9.8) ------------------------------------------------------------------ */

static bool pin_path(char *out, size_t size)
{
    int n = snprintf(out, size, "%s/core5/config/pin.txt", dev.root);
    return dev.root[0] != '\0' && n > 0 && (size_t)n < size;
}

static bool pin_valid(const char *pin)
{
    size_t n = pin != NULL ? strlen(pin) : 0;
    if (n < MESHCORE_PIN_MIN || n > MESHCORE_PIN_MAX)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (pin[i] < '0' || pin[i] > '9')
            return false;
    return true;
}

/* SHA-256 of salt and code, then PIN_ROUNDS - 1 times of the previous
 * digest, salt and code: a lookup of every code costs that much more. */
static void pin_derive(const char *pin, const uint8_t salt[PIN_SALT], uint8_t out[MESHCORE_SHA256_SIZE])
{
    uint8_t buf[MESHCORE_SHA256_SIZE + PIN_SALT + MESHCORE_PIN_MAX];
    size_t n = strlen(pin);
    memcpy(buf + MESHCORE_SHA256_SIZE, salt, PIN_SALT);
    memcpy(buf + MESHCORE_SHA256_SIZE + PIN_SALT, pin, n);
    meshcore_sha256(buf + MESHCORE_SHA256_SIZE, PIN_SALT + n, out);
    for (unsigned int i = 1; i < PIN_ROUNDS; ++i) {
        memcpy(buf, out, MESHCORE_SHA256_SIZE);
        meshcore_sha256(buf, sizeof(buf) - MESHCORE_PIN_MAX + n, out);
    }
    volatile uint8_t *v = buf;
    for (size_t i = 0; i < sizeof(buf); ++i)
        v[i] = 0;
}

static void hex(const uint8_t *data, size_t n, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < n; ++i) {
        out[2 * i] = digits[data[i] >> 4];
        out[2 * i + 1] = digits[data[i] & 15];
    }
    out[2 * n] = '\0';
}

static bool unhex(const char *text, size_t len, uint8_t *out, size_t n)
{
    if (len != 2 * n)
        return false;
    for (size_t i = 0; i < 2 * n; ++i) {
        char c = text[i];
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0)
            return false;
        out[i / 2] = (uint8_t)(i % 2 == 0 ? v << 4 : (out[i / 2] | v));
    }
    return true;
}

/* core5/config/pin.txt: "salt=<32 hex>" and "hash=<64 hex>"; anything
 * else, or a damaged file: no code (the screen stays usable). */
static void pin_load(void)
{
    if (dev.pin_loaded)
        return;
    dev.pin_loaded = true;
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    uint8_t text[256];
    size_t size = 0;
    if (!pin_path(path, sizeof(path)) || !meshcore_storage_read(path, text, sizeof(text) - 1, &size)) {
        if (dev.root[0] != '\0')
            dev.pin_has = false; /* a card without the file: no code */
        return;
    }
    text[size] = '\0';
    if (size == 0) { /* emptied when the code was removed */
        dev.pin_has = false;
        return;
    }
    const char *salt = strstr((const char *)text, "salt="), *hash = strstr((const char *)text, "hash=");
    dev.pin_has = salt != NULL && hash != NULL && unhex(salt + 5, strcspn(salt + 5, "\r\n"), dev.pin_salt, PIN_SALT) &&
                  unhex(hash + 5, strcspn(hash + 5, "\r\n"), dev.pin_hash, MESHCORE_SHA256_SIZE);
    if (!dev.pin_has)
        LV_LOG_WARN("Options: PIN file unreadable, no code");
}

bool meshcore_device_pin_set(void)
{
    ensure();
    pin_load();
    return dev.pin_has;
}

bool meshcore_device_pin_change(const char *new_pin)
{
    ensure();
    pin_load();
    char path[MESHCORE_STORAGE_PATH_SIZE + 32], dir[MESHCORE_STORAGE_PATH_SIZE + 32];
    bool card = pin_path(path, sizeof(path)) && meshcore_storage_is_dir(dev.root);
    snprintf(dir, sizeof(dir), "%s/core5/config", dev.root);
    if (new_pin == NULL || new_pin[0] == '\0') {
        if (card && meshcore_storage_is_file(path) && !meshcore_storage_write_atomic(path, "", 0))
            return false;
        dev.pin_has = false;
        dev.pin_fails = 0;
        dev.pin_wait_until = dev.pin_wait_ms = 0;
        meshcore_logbook_add("options", "PIN code removed");
        return true;
    }
    uint8_t salt[PIN_SALT], hash[MESHCORE_SHA256_SIZE];
    if (!pin_valid(new_pin) || !meshcore_random_fill(salt, sizeof(salt)))
        return false;
    pin_derive(new_pin, salt, hash);
    if (card) {
        char text[16 + 2 * PIN_SALT + 2 * MESHCORE_SHA256_SIZE], s[2 * PIN_SALT + 1], h[2 * MESHCORE_SHA256_SIZE + 1];
        hex(salt, PIN_SALT, s);
        hex(hash, MESHCORE_SHA256_SIZE, h);
        int n = snprintf(text, sizeof(text), "salt=%s\nhash=%s\n", s, h);
        if (n <= 0 || (size_t)n >= sizeof(text) || !meshcore_storage_make_dirs(dir) ||
            !meshcore_storage_write_atomic(path, text, (size_t)n))
            return false;
    }
    memcpy(dev.pin_salt, salt, PIN_SALT);
    memcpy(dev.pin_hash, hash, MESHCORE_SHA256_SIZE);
    dev.pin_has = true;
    dev.pin_fails = 0;
    dev.pin_wait_until = dev.pin_wait_ms = 0;
    meshcore_logbook_add("options", card ? "PIN code set (kept on the microSD)" : "PIN code set (no microSD: until the next restart)");
    return true;
}

unsigned int meshcore_device_pin_wait(void)
{
    if (dev.pin_wait_ms == 0)
        return 0;
    uint32_t gone = lv_tick_elaps(dev.pin_wait_until);
    if (gone >= dev.pin_wait_ms) {
        dev.pin_wait_ms = 0;
        return 0;
    }
    return (dev.pin_wait_ms - gone + 999U) / 1000U;
}

bool meshcore_device_pin_check(const char *pin)
{
    ensure();
    pin_load();
    if (!dev.pin_has)
        return true;
    if (meshcore_device_pin_wait() > 0 || !pin_valid(pin))
        return false;
    uint8_t hash[MESHCORE_SHA256_SIZE];
    pin_derive(pin, dev.pin_salt, hash);
    uint8_t diff = 0;
    for (size_t i = 0; i < MESHCORE_SHA256_SIZE; ++i) /* the same time whatever matches */
        diff |= (uint8_t)(hash[i] ^ dev.pin_hash[i]);
    if (diff == 0) {
        dev.pin_fails = 0;
        return true;
    }
    ++dev.pin_fails;
    if (dev.pin_fails % PIN_TRIES == 0) {
        unsigned int s = PIN_WAIT_S;
        for (unsigned int k = dev.pin_fails / PIN_TRIES; k > 1 && s < PIN_WAIT_MAX_S; --k)
            s *= 2;
        dev.pin_wait_ms = (s > PIN_WAIT_MAX_S ? PIN_WAIT_MAX_S : s) * 1000U;
        dev.pin_wait_until = lv_tick_get();
    }
    char line[64];
    snprintf(line, sizeof(line), "wrong PIN code (%u in a row)", dev.pin_fails);
    meshcore_logbook_add("options", line);
    return false;
}

/* ---- Overlays ------------------------------------------------------------------------- */

static bool detaching;
static lv_obj_t *covered_screen; /* the app screen left out of the drawing (cover_app) */

/* The display (and its system layer) going away: forget everything. */
static void overlay_deleted(lv_event_t *e)
{
    if (detaching)
        return;
    lv_obj_t *o = lv_event_get_current_target(e);
    if (o == dev.veil || o == dev.night || o == dev.lock || o == dev.sleep) {
        if (dev.timer != NULL)
            lv_timer_delete(dev.timer);
        dev.timer = NULL;
        dev.veil = dev.night = dev.lock = dev.sleep = dev.lock_time = dev.lock_date = dev.saver = NULL;
        dev.pinpad = dev.lock_word = dev.lock_hint = NULL;
        dev.display = NULL;
        dev.asleep = dev.locked = dev.dark = false;
        covered_screen = NULL; /* the display goes, its screens with it */
    }
}

static lv_obj_t *overlay(lv_obj_t *layer, uint32_t colour, bool clickable)
{
    lv_obj_t *o = lv_obj_create(layer);
    if (o == NULL)
        return NULL;
    if (lv_obj_add_event_cb(o, overlay_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_delete(o);
        return NULL;
    }
    meshcore_ui_surface(o);
    lv_obj_set_size(o, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(o, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_clickable(o, clickable);
    lv_obj_set_hidden(o, true);
    return o;
}

static void refresh_lock_time(void)
{
    if (dev.lock_time == NULL)
        return;
    time_t now = time(NULL);
    struct tm local;
    char hm[16] = "--:--", date[48] = "";
    if (localtime_r(&now, &local) != NULL) {
        if (dev.prefs.clock_24h)
            strftime(hm, sizeof(hm), "%H:%M", &local);
        else
            snprintf(hm, sizeof(hm), "%d:%02d %s", local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12, local.tm_min,
                     local.tm_hour < 12 ? "AM" : "PM");
        meshcore_i18n_date(date, sizeof(date), &local); /* "SATURDAY 12/12/2026", as the language writes it */
    }
    if (strcmp(lv_label_get_text(dev.lock_time), hm) != 0)
        lv_label_set_text(dev.lock_time, hm);
    if (strcmp(lv_label_get_text(dev.lock_date), date) != 0)
        lv_label_set_text(dev.lock_date, date);
}

/* 1.1.2 (cyan-flash diagnostic): minutes the screensaver drew. */
static uint32_t saver_minutes;

static void refresh_saver(void)
{
    if (dev.saver == NULL || lv_obj_is_hidden(dev.saver))
        return;
    meshcore_screensaver_info_t info;
    memset(&info, 0, sizeof(info));
    bool known = dev.saver_source != NULL && dev.saver_source(&info, dev.saver_context);
    if (meshcore_screensaver_refresh(dev.saver, known ? &info : NULL, dev.prefs.clock_24h, time(NULL)))
        ++saver_minutes;
}

uint32_t meshcore_device_saver_minutes(void) { return saver_minutes; }

/* Asleep, the screen off: the screensaver hidden, backlight 0. */
static void set_dark(bool dark)
{
    if (dev.dark == dark)
        return;
    dev.dark = dark;
    if (dev.saver != NULL)
        lv_obj_set_hidden(dev.saver, dark || !dev.asleep);
    apply();
    if (dark && dev.asleep)
        meshcore_logbook_add("options", "screen off");
}

/* 0.9.47 (Tab5, 18/12: a white flash on the screensaver at each minute):
 * LVGL draws the active screen under the system layer even when an opaque
 * overlay hides it all, so the clock's minute redrew the app beneath, the
 * map and its tiles included, for nothing. While the sleep screen or the
 * lock covers everything, the app is left out of the drawing (its layered
 * opacity 0: lv_obj_refr skips it and its children); it keeps working and
 * is drawn again in one pass when uncovered. */

static void cover_app(void)
{
    lv_obj_t *screen = dev.display != NULL ? lv_display_get_screen_active(dev.display) : NULL;
    bool covered = screen != NULL && (dev.asleep || dev.locked);
    if (covered_screen != NULL && covered_screen != screen) /* another screen came: give the old one back */
        lv_obj_remove_local_style_prop(covered_screen, LV_STYLE_OPA_LAYERED, 0);
    if (covered && covered_screen != screen) {
        lv_obj_set_style_opa_layered(screen, LV_OPA_TRANSP, 0);
        covered_screen = screen;
    } else if (!covered && covered_screen != NULL) {
        if (covered_screen == screen) {
            lv_obj_remove_local_style_prop(covered_screen, LV_STYLE_OPA_LAYERED, 0);
            lv_obj_invalidate(covered_screen); /* drawn again whole */
        }
        covered_screen = NULL;
    }
}

bool meshcore_device_app_drawn(void) { return covered_screen == NULL; }

/* Over everything, the night filter over it (dark-adapted eyes stay so). */
static void sleep_to_front(void)
{
    lv_obj_move_foreground(dev.sleep);
    if (dev.night != NULL)
        lv_obj_move_foreground(dev.night);
}

static void set_asleep(bool asleep)
{
    if (dev.asleep == asleep)
        return;
    dev.asleep = asleep;
    dev.dark = asleep && !dev.prefs.screensaver;
    dev.asleep_at = lv_tick_get();
    if (dev.saver != NULL)
        lv_obj_set_hidden(dev.saver, !asleep || dev.dark);
    if (dev.sleep != NULL) {
        lv_obj_set_hidden(dev.sleep, !asleep);
        if (asleep)
            sleep_to_front();
    }
    refresh_saver();
    apply();
    cover_app();
    meshcore_logbook_add("options", !asleep ? "screen woken up" : dev.dark ? "screen asleep (off)"
                                                                          : "screen asleep (clock)");
}

/* The lock screen with or without the PIN keypad: the clock alone in the
 * middle, or the clock on the left (on top in a narrow screen) and the
 * keypad on the right (below). */
static void lock_layout(void)
{
    if (dev.lock == NULL || dev.lock_word == NULL)
        return;
    bool pin = meshcore_device_pin_set() && dev.pinpad != NULL;
    bool compact = dev.display != NULL && lv_display_get_horizontal_resolution(dev.display) < 640;
    if (dev.pinpad != NULL) {
        lv_obj_set_hidden(dev.pinpad, !pin);
        meshcore_pinpad_clear(dev.pinpad);
        meshcore_pinpad_set_title(dev.pinpad, _("PIN CODE"));
        meshcore_pinpad_set_message(dev.pinpad, "", false);
    }
    int32_t x = pin && !compact ? -300 : 0, y = pin && compact ? -150 : 0;
    lv_obj_align(dev.lock_word, LV_ALIGN_CENTER, x, y + (compact ? -70 : -110));
    lv_obj_align(dev.lock_time, LV_ALIGN_CENTER, x, y + (compact ? -30 : -45));
    lv_obj_align(dev.lock_date, LV_ALIGN_CENTER, x, y + (compact ? 10 : 20));
    if (pin)
        lv_obj_align(dev.pinpad, compact ? LV_ALIGN_BOTTOM_MID : LV_ALIGN_RIGHT_MID, compact ? 0 : -160, compact ? -16 : 0);
    lv_obj_set_hidden(dev.lock_hint, pin && compact);
    lv_label_set_text(dev.lock_hint, pin ? _("Enter your PIN code") : _("Double-tap to unlock"));
    lv_obj_align(dev.lock_hint, pin ? LV_ALIGN_CENTER : LV_ALIGN_BOTTOM_MID, x, pin ? 90 : (compact ? -30 : -60));
}

static void set_locked(bool locked)
{
    if (dev.locked == locked)
        return;
    dev.locked = locked;
    if (locked)
        lock_layout();
    if (dev.lock != NULL) {
        refresh_lock_time();
        lv_obj_set_hidden(dev.lock, !locked);
        if (locked) { /* over the screen, under the veil and the night filter */
            lv_obj_move_foreground(dev.lock);
            lv_obj_move_foreground(dev.veil);
            lv_obj_move_foreground(dev.night);
            if (dev.sleep != NULL && dev.asleep)
                sleep_to_front();
        }
    }
    cover_app();
}

void meshcore_device_sleep_now(void) { set_asleep(true); }
void meshcore_device_lock_now(void) { set_locked(true); }

static void sleep_pressed(lv_event_t *e)
{
    (void)e;
    set_asleep(false); /* the touch only wakes */
    if (dev.display != NULL)
        lv_display_trigger_activity(dev.display);
}

static void lock_clicked(lv_event_t *e)
{
    (void)e;
    if (meshcore_device_pin_set()) /* the keypad unlocks, not a double touch */
        return;
    uint32_t now = lv_tick_get();
    if (dev.last_touch != 0 && lv_tick_diff(now, dev.last_touch) <= DOUBLE_TOUCH_MS) {
        dev.last_touch = 0;
        set_locked(false);
    } else {
        dev.last_touch = now;
    }
}

static void pin_entered(lv_obj_t *pad, const char *pin, void *user_data)
{
    (void)user_data;
    if (meshcore_device_pin_check(pin)) {
        meshcore_pinpad_set_message(pad, "", false);
        set_locked(false);
        return;
    }
    unsigned int wait = meshcore_device_pin_wait();
    char text[64];
    if (wait > 0)
        snprintf(text, sizeof(text), _("Too many tries: wait %u s"), wait);
    else
        snprintf(text, sizeof(text), "%s", _("Wrong code"));
    meshcore_pinpad_set_message(pad, text, true);
}

/* While locked with a code: the keys wait out the delay after wrong codes. */
static void refresh_pin_wait(void)
{
    if (!dev.locked || dev.pinpad == NULL || lv_obj_is_hidden(dev.pinpad))
        return;
    unsigned int wait = meshcore_device_pin_wait();
    meshcore_pinpad_set_enabled(dev.pinpad, wait == 0);
    if (wait > 0) {
        char text[64];
        snprintf(text, sizeof(text), _("Too many tries: wait %u s"), wait);
        meshcore_pinpad_set_message(dev.pinpad, text, true);
        dev.pin_wait_shown = true;
    } else if (dev.pin_wait_shown) { /* the wait is over: its message goes */
        dev.pin_wait_shown = false;
        meshcore_pinpad_set_message(dev.pinpad, "", false);
    }
}

static void tick(lv_timer_t *timer)
{
    (void)timer;
    if (dev.display == NULL)
        return;
    night_auto_step(); /* 1.0.12 */
    bool dnd = meshcore_device_dnd();
    if (dnd != dev.dnd_was) {
        dev.dnd_was = dnd;
        meshcore_logbook_add("options", dnd ? "Do not disturb: on" : "Do not disturb: over");
    }
    /* 0.9.22: while an update downloads, is checked or waits for its
     * restart, the screen stays on, at its brightness, without the
     * screensaver or the lock: the progress stays in sight. After it, the
     * delays count again from the end. */
    meshcore_install_state_t install = meshcore_device_install_progress().state;
    bool updating = install == MESHCORE_INSTALL_DOWNLOADING || install == MESHCORE_INSTALL_CHECKING ||
                    install == MESHCORE_INSTALL_DONE;
    if (updating != dev.updating) {
        dev.updating = updating;
        meshcore_logbook_add("options", updating ? "update running: screen kept on" : "update over: sleep and lock as set");
    }
    if (updating) {
        lv_display_trigger_activity(dev.display);
        set_asleep(false);
    }
    uint32_t idle = lv_display_get_inactive_time(dev.display);
    if (dev.prefs.lock_s != 0 && !dev.locked && idle >= dev.prefs.lock_s * 1000U)
        set_locked(true);
    if (dev.prefs.sleep_s != 0 && !dev.asleep && idle >= dev.prefs.sleep_s * 1000U)
        set_asleep(true);
    if (dev.asleep && !dev.dark) {
        if (!dev.prefs.screensaver ||
            (dev.prefs.screen_off_s != 0 && lv_tick_elaps(dev.asleep_at) >= dev.prefs.screen_off_s * 1000U))
            set_dark(true);
        else
            refresh_saver();
    }
    if (dev.locked) {
        refresh_lock_time();
        refresh_pin_wait();
    }
    meshcore_bt_advance(meshcore_device_bt(), lv_tick_get());
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, int32_t letter)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_obj_set_style_text_letter_space(l, letter, 0);
    return l;
}

bool meshcore_device_attach(lv_display_t *display)
{
    ensure();
    if (display == NULL)
        return false;
    if (dev.display == display && dev.timer != NULL)
        return true;
    meshcore_device_detach();
    lv_obj_t *layer = lv_display_get_layer_sys(display);
    if (layer == NULL)
        return false;
    dev.display = display;
    dev.veil = overlay(layer, 0x000000, false);
    dev.night = dev.veil ? overlay(layer, 0xFF3C3C, false) : NULL;
    dev.lock = dev.night ? overlay(layer, 0x07060C, true) : NULL;
    dev.sleep = dev.lock ? overlay(layer, 0x000000, true) : NULL;
    bool compact = lv_display_get_horizontal_resolution(display) < 640;
    lv_obj_t *word = dev.lock ? label(dev.lock, meshcore_typography_controls(), 0xC4A1FF, 4) : NULL;
    dev.lock_time = word ? label(dev.lock, meshcore_typography_value(false), 0xF0E8FF, 2) : NULL;
    dev.lock_date = dev.lock_time ? label(dev.lock, compact ? meshcore_typography_micro() : meshcore_typography_mono(),
                                          0xCBB8EA, 2)
                                  : NULL;
    lv_obj_t *hint = dev.lock_date ? label(dev.lock, compact ? meshcore_typography_micro() : meshcore_typography_mono(),
                                           0x8A7FA3, 1)
                                   : NULL;
    dev.pinpad = hint ? meshcore_pinpad_create(dev.lock, compact, pin_entered, NULL) : NULL;
    dev.saver = dev.pinpad ? meshcore_screensaver_create(dev.sleep, compact) : NULL;
    dev.timer = dev.saver ? lv_timer_create(tick, TICK_MS, NULL) : NULL;
    if (dev.timer == NULL || lv_obj_add_event_cb(dev.sleep, sleep_pressed, LV_EVENT_PRESSED, NULL) == NULL ||
        lv_obj_add_event_cb(dev.lock, lock_clicked, LV_EVENT_CLICKED, NULL) == NULL) {
        LV_LOG_ERROR("Options: cannot build the display overlays");
        meshcore_device_detach();
        return false;
    }
    /* The night filter multiplies every pixel by a red: dark stays dark,
     * violet turns to deep red. */
    lv_obj_set_style_blend_mode(dev.night, LV_BLEND_MODE_MULTIPLY, 0);
    lv_label_set_text(word, _("CORE5 • LOCKED"));
    dev.lock_word = word;
    dev.lock_hint = hint;
    lock_layout();
    lv_obj_set_style_border_width(dev.lock, 0, 0);
    lv_obj_set_hidden(dev.saver, true);
    apply();
    if (meshcore_device_pin_set()) /* a code: asked from the start (0.9.8) */
        set_locked(true);
    return true;
}

void meshcore_device_detach(void)
{
    detaching = true;
    dev.asleep = dev.locked = false;
    cover_app(); /* the app drawn again */
    covered_screen = NULL;
    if (dev.timer != NULL)
        lv_timer_delete(dev.timer);
    lv_obj_t *objs[] = {dev.veil, dev.night, dev.lock, dev.sleep};
    for (size_t i = 0; i < 4; ++i)
        if (objs[i] != NULL)
            lv_obj_delete(objs[i]);
    dev.timer = NULL;
    dev.veil = dev.night = dev.lock = dev.sleep = dev.lock_time = dev.lock_date = dev.saver = NULL;
    dev.pinpad = dev.lock_word = dev.lock_hint = NULL;
    dev.display = NULL;
    dev.asleep = dev.locked = dev.dark = false;
    detaching = false;
}

bool meshcore_device_snapshot(meshcore_device_snapshot_t *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->night = dev.night != NULL && !lv_obj_is_hidden(dev.night);
    out->veil = dev.veil != NULL && !lv_obj_is_hidden(dev.veil) ? lv_obj_get_style_bg_opa(dev.veil, 0) : 0;
    out->asleep = dev.asleep;
    out->locked = dev.locked;
    out->sleep = dev.sleep;
    out->lock = dev.lock;
    out->dark = dev.asleep && dev.dark;
    out->saver = dev.saver != NULL && !lv_obj_is_hidden(dev.saver) && dev.asleep ? dev.saver : NULL;
    out->pinpad = dev.pinpad != NULL && !lv_obj_is_hidden(dev.pinpad) ? dev.pinpad : NULL;
    return true;
}

void meshcore_device_set_saver_source(bool (*source)(meshcore_screensaver_info_t *out, void *context), void *context)
{
    dev.saver_source = source;
    dev.saver_context = context;
}

void meshcore_device_clear_saver_source(void *context)
{
    if (dev.saver_context == context) {
        dev.saver_source = NULL;
        dev.saver_context = NULL;
    }
}

void meshcore_device_set_night_in_flush(bool on)
{
    dev.night_in_flush = on;
    dev.night_drawn = false;
    apply();
}

bool meshcore_device_night(void) { return dev.night_in_flush && dev.prefs.theme == MESHCORE_THEME_NIGHT; }
