#ifndef MESHCORE_DEVICE_H
#define MESHCORE_DEVICE_H
/* CORE5 device settings in force (meshcore_prefs) and what they do on the
 * screen, whatever page is shown:
 * - theme: Vision nocturne puts a red multiply filter over the whole
 *   screen (system layer), dark-adapted eyes keep their night vision;
 * - backlight: the platform hook (Tab5 PWM); without one (simulator) a
 *   black veil of the same strength;
 * - sleep: after the delay untouched, the screensaver (time, date, a
 *   summary; meshcore_screensaver) at a 10 % backlight, then after
 *   screen_off_s more the screen off (hook at 0 %); without the
 *   screensaver, off at once. The first touch only wakes it;
 * - lock: after the delay untouched, a lock screen (time, date); a double
 *   touch unlocks it, or the PIN code when one is set (0.9.8, also at
 *   start);
 * - Ne pas déranger: by hand, or every day in a time window (0.9.8);
 * - time zone: from the position when automatic (0.9.8, meshcore_tzauto);
 * - battery curve: a reading every 5 min, 24 h kept (0.9.8,
 *   core5/battery.txt);
 * - keyboard letters (meshcore_keyboard_set_letters), clock format
 *   (meshcore_statusbar_set_24h), time and time zone (platform hook);
 * - Bluetooth: the shared meshcore_bt_t, advanced by the module's timer.
 * Settings are kept in core5/config/prefs.txt on the microSD when there is
 * one (nothing secret in it).
 *
 * UI thread only. */
#include "lvgl/lvgl.h"
#include "app/meshcore_battery_log.h"
#include "app/meshcore_bt.h"
#include "app/meshcore_prefs.h"
#include "app/meshcore_sound.h"
#include "meshcore_screensaver.h"

/* Microsd root (copied, NULL none): prefs read from core5/config/prefs.txt
 * now and written there at each change. */
void meshcore_device_set_storage(const char *root);
const char *meshcore_device_storage(void);
/* 0.9.49: the Tab5's own memory (also with a microSD in use), for what is
 * kept there whatever the card: NULL unknown (then meshcore_device_storage). */
void meshcore_device_set_internal_storage(const char *root);
const char *meshcore_device_internal_storage(void);
/* The store is the Tab5's own flash, not a microSD (0.9.11): the same files,
 * but no map tiles, and texts that say so. */
void meshcore_device_set_storage_internal(bool internal);
bool meshcore_device_storage_internal(void);
/* The microSD pulled out (false) or put back (true) while running (0.9.12):
 * logged, the settings written again when it is back; pages that show the
 * card read it again when the generation changes. */
void meshcore_device_card_changed(bool present);
unsigned int meshcore_device_card_generation(void);
/* The language of the settings (0.9.9), once, after set_storage and before
 * any screen is built: English, or the pack core5/lang/<code>.lang of the
 * card (English if it is missing or unreadable). Texts already handed out
 * by _() die with a new pack: never call it once screens exist. True when
 * the language asked for is in use. */
bool meshcore_device_apply_language(void);
/* 0.9.26: Options > Device > Display > Text size, read from the options at
 * start, before anything shows text; false once fonts are in use (the
 * change then waits for a restart). */
bool meshcore_device_apply_text_size(void);
/* 1.0.7: the palette of Options for the screens built from now on (at
 * start, before any screen); a new choice waits for a restart. */
void meshcore_device_apply_palette(void);
/* Free and total memory (0.9.15, Options › Diagnostic), in bytes; a total
 * of 0: absent or unknown. The Tab5 sets the hook (heap_caps, FAT); without
 * one (simulator, tests): the LVGL pool as the RAM, nothing as the PSRAM
 * and the internal storage, statvfs of the store as the microSD. */
typedef struct {
    uint64_t free, total;
} meshcore_space_t;
typedef struct {
    meshcore_space_t ram;   /* internal RAM */
    uint64_t ram_lowest;    /* least free since start, 0: unknown */
    meshcore_space_t psram;
    meshcore_space_t flash; /* internal storage (0.9.11): mounted only without a microSD at start */
    meshcore_space_t card;  /* microSD */
} meshcore_device_memory_t;
typedef bool (*meshcore_device_memory_hook_t)(meshcore_device_memory_t *out);
void meshcore_device_set_memory_hook(meshcore_device_memory_hook_t hook);
/* Always fills out (zeros where unknown); false without out. */
bool meshcore_device_memory(meshcore_device_memory_t *out);
/* Restart of the program (0.9.9: a new language): the Tab5 sets it
 * (esp_restart); without a hook (simulator, tests) there is none. */
/* Installing a new CORE5 over Wi-Fi (0.9.20). The Tab5 sets the hooks
 * (tab5_ota.c): start() downloads the signed image from url into the free
 * application slot, in its own task, and returns at once; progress() is
 * polled by the Options. The image must be signed by the same key as the
 * running firmware, or it is refused. The simulator has no hooks: the
 * Options then offer no installation. */
typedef enum {
    MESHCORE_INSTALL_IDLE,
    MESHCORE_INSTALL_DOWNLOADING, /* done / total bytes written */
    MESHCORE_INSTALL_CHECKING,    /* the signature and the image are checked */
    MESHCORE_INSTALL_DONE,        /* will start at the next restart */
    MESHCORE_INSTALL_FAILED,      /* see reason; the running version stays */
} meshcore_install_state_t;
typedef enum {
    MESHCORE_INSTALL_OK,
    MESHCORE_INSTALL_NETWORK,   /* download failed or cut short */
    MESHCORE_INSTALL_SIGNATURE, /* not signed by the CORE5 key, or damaged */
    MESHCORE_INSTALL_NOT_CORE5, /* another program */
    MESHCORE_INSTALL_FLASH,     /* writing the slot failed */
    MESHCORE_INSTALL_NO_SLOT,   /* no free slot (partition table before 0.9.20) */
    MESHCORE_INSTALL_STOPPED,   /* 0.9.33: stopped on purpose (battery too low) */
} meshcore_install_reason_t;
typedef struct {
    meshcore_install_state_t state;
    meshcore_install_reason_t reason;
    uint32_t done, total; /* bytes */
} meshcore_install_progress_t;
typedef struct {
    bool (*start)(const char *url, uint32_t size); /* false: one already runs, or no slot */
    void (*progress)(meshcore_install_progress_t *out);
    void (*stop)(void); /* 0.9.33: stop the download cleanly (may be NULL) */
} meshcore_install_hooks_t;
void meshcore_device_set_install_hooks(const meshcore_install_hooks_t *hooks); /* NULL: none */
bool meshcore_device_can_install(void);
bool meshcore_device_install_start(const char *url, uint32_t size);
/* IDLE without hooks. */
meshcore_install_progress_t meshcore_device_install_progress(void);
/* 0.9.33: asks the running download to stop (nothing installed). */
void meshcore_device_install_stop(void);
void meshcore_device_set_restart_hook(void (*hook)(void));
/* Emergency wipe (0.9.21): the platform stops writing the message history
 * and returns another storage root to wipe too (the Tab5's internal storage
 * while the microSD is in use), or NULL. Called once, just before. */
void meshcore_device_set_wipe_hook(const char *(*prepare)(void));
const char *meshcore_device_wipe_prepare(void); /* NULL without a hook */
bool meshcore_device_can_restart(void);
/* Settings already saved: calls the hook; false without one. */
/* 0.9.27: why, for the serial log and the logbook (14/12: a restart in the
 * first 30 s of 0.9.26 sent the Tab5 back to 0.9.25; the log did not say
 * which button). False when there is no restart hook. */
bool meshcore_device_restart(const char *why);
const meshcore_prefs_t *meshcore_device_prefs(void);
/* Sanitized, applied, saved. */
void meshcore_device_set_prefs(const meshcore_prefs_t *prefs);

/* Overlays and timer on that display (once; again after the display
 * changes). */
bool meshcore_device_attach(lv_display_t *display);
/* 0.9.44: night vision done by the firmware's flush (each pixel to a red of
 * its brightness, meshcore_night.h) rather than by the multiply overlay,
 * which kept only the red part of each colour. meshcore_device_night():
 * whether the flush must turn the pixels red now. */
void meshcore_device_set_night_in_flush(bool on);
bool meshcore_device_night(void);
void meshcore_device_detach(void);

/* Platform hooks: backlight 0..100 % (NULL: veil); time: automatic (zone
 * POSIX string) or set by hand (hour, minute); hour < 0: the zone only,
 * given at once when the hook is set and at every change (1.0.8). */
void meshcore_device_set_backlight_hook(void (*hook)(unsigned int percent));
/* 1.1.7: the backlight test of Options › Diagnostic sets the PWM frequency
 * and the level itself (the hook: false when the frequency could not be
 * set). hz 0: the test is over, the usual frequency and the level of the
 * settings come back. False without a hook (simulator). */
void meshcore_device_set_backlight_test_hook(bool (*hook)(unsigned int hz, unsigned int percent));
bool meshcore_device_backlight_test(unsigned int hz, unsigned int percent);
void meshcore_device_set_time_hook(void (*hook)(bool automatic, const char *posix_zone, int hour, int minute));
/* Speaker (0.9.0): plays a sound at a volume 0..100; NULL (simulator): mute. */
void meshcore_device_set_sound_hook(bool (*hook)(meshcore_sound_t sound, unsigned int volume));
/* A notification sound, when Sons is on, the volume above 0 and Ne pas
 * déranger off; true when it was handed to the speaker. The test of
 * Options (ESSAYER) passes force: heard even in Ne pas déranger. */
bool meshcore_device_play(meshcore_sound_t sound, bool force);
/* 0.9.6: a key or a button touched (meshcore_input_watch_taps): the click,
 * when Sons and Clic à chaque toucher are on, the volume above 0 and (0.9.8,
 * Pierre's choice) Ne pas déranger off. True when handed to the speaker. */
bool meshcore_device_tap(void);
/* Whether a touch would click now (the speaker can get ready at the press). */
bool meshcore_device_taps_on(void);
/* Taps that asked for a click since start (tests). */
unsigned int meshcore_device_taps(void);
/* Sounds asked of the speaker since the start (tests). */
unsigned int meshcore_device_sounds(void);
/* Secrets on the microSD (Tab5: map API keys and Wi-Fi passwords, sealed
 * for this Tab5): what the card holds, and reading it again (Options >
 * Outils > Données de la microSD). Without hooks (simulator): nothing. */
typedef struct {
    bool card;              /* the files are used (a card, and a key to seal them) */
    unsigned int keys;      /* map API keys in core5/keys.bin */
    bool keys_readable;     /* by this Tab5's key */
    bool wifi_known;        /* the Wi-Fi file is in use (Wi-Fi started) */
    unsigned int wifi_networks;
    bool wifi_readable;
} meshcore_card_secrets_t;
void meshcore_device_set_card_secrets_hooks(bool (*describe)(meshcore_card_secrets_t *out),
                                            bool (*recover)(meshcore_card_secrets_t *out));
/* False when there is no hook or nothing on the card; out is filled anyway. */
bool meshcore_device_card_secrets(meshcore_card_secrets_t *out);
bool meshcore_device_card_recover(meshcore_card_secrets_t *out);
bool meshcore_device_card_secrets_available(void);

/* A time set by hand (Options > Horloge et heure). */
void meshcore_device_set_time(int hour, int minute);

/* 0.9.8: Ne pas déranger in force now: the switch, or the schedule (when
 * the date is known). Everything that would sound or show a banner asks
 * this, never prefs->dnd. */
bool meshcore_device_dnd(void);
/* The switch of Options and of the quick settings. Off during the
 * scheduled window: off until the window ends (the schedule stays). */
void meshcore_device_set_dnd(bool on);
/* "jusqu'à 07:00" while the schedule holds it, else "". */
void meshcore_device_dnd_text(char *out, size_t size);
/* Clock of the module (tests): seconds since 1970; NULL: time(). */
void meshcore_device_set_clock_hook(int64_t (*now)(void));

/* 0.9.8: where the Tab5 is (GPS, fixed, pointed or approximate position),
 * from the navigation; with the automatic time zone, the zone follows it. */
void meshcore_device_position(double latitude, double longitude);

/* 0.9.8: battery level from the model, every second from the navigation;
 * one reading kept every 5 min once the date is known. */
void meshcore_device_battery(bool has_battery, uint8_t level, bool charging, bool external);
/* 0.9.33: the last reading (INSTALL and the battery): known level, level, cable. */
void meshcore_device_power(bool *known, uint8_t *level, bool *cable);
/* The 24 h of readings, never NULL. */
const meshcore_battery_log_t *meshcore_device_battery_log(void);
/* Now, as the module's clock sees it (0 when the date is not known). */
int64_t meshcore_device_now(void);

/* 0.9.8: PIN code of the lock screen, 4 to 6 digits, kept as a salted,
 * stretched SHA-256 in core5/config/pin.txt (only in RAM without a card).
 * It guards the screen, not the microSD: whoever removes the card can
 * delete the file. Wrong codes: after 5 in a row, a wait of 30 s, doubled
 * at each further 5 (5 min at most). */
bool meshcore_device_pin_set(void);
/* new_pin "" or NULL: no code. False if the code is not 4 to 6 digits or
 * cannot be kept. */
bool meshcore_device_pin_change(const char *new_pin);
bool meshcore_device_pin_check(const char *pin);
/* Seconds left before a code may be tried again (0: now). */
unsigned int meshcore_device_pin_wait(void);

/* Shared Bluetooth state (simulated unless meshcore_device_set_bt_simulated(false)). */
meshcore_bt_t *meshcore_device_bt(void);

typedef struct {
    bool night;           /* red filter shown */
    unsigned int veil;    /* opacity of the backlight veil, 0 none */
    bool asleep, locked;
    bool dark;              /* asleep with the screen off */
    lv_obj_t *sleep, *lock; /* for tests: touch them to wake / unlock */
    lv_obj_t *saver;        /* the screensaver while shown, else NULL */
    lv_obj_t *pinpad;       /* on the lock screen when a PIN is set, else NULL */
} meshcore_device_snapshot_t;
bool meshcore_device_snapshot(meshcore_device_snapshot_t *out);
/* False while the sleep screen or the lock hides the app: it is then left
 * out of the drawing (0.9.47). */
bool meshcore_device_app_drawn(void);
/* 1.1.2 (diagnostic): how many times the screensaver drew a new time; the
 * display glue logs the refresh that follows a change. */
uint32_t meshcore_device_saver_minutes(void);
/* What the screensaver summarizes (the navigation, which has the model);
 * false: unknown. Cleared only by the same context. */
void meshcore_device_set_saver_source(bool (*source)(meshcore_screensaver_info_t *out, void *context), void *context);
void meshcore_device_clear_saver_source(void *context);
/* Tests: go to sleep or lock now. */
void meshcore_device_sleep_now(void);
void meshcore_device_lock_now(void);
#endif
