#ifndef MESHCORE_DEVICE_SETTINGS_H
#define MESHCORE_DEVICE_SETTINGS_H
/* Sections of Options that belong to CORE5 itself (meshcore_device.h):
 * - display: Thème, Son, Clavier, Langue, Horloge et heure, Affichage
 *   (backlight slider), Veille et verrouillage;
 * - Bluetooth: switch, search, keyboards and mice found, paired, forgotten;
 * - tools: Outils (version, memory, uptime, reset), Sauvegardes (export and
 *   restore on the microSD, nothing secret), Journaux (logbook written to
 *   the microSD, nothing secret);
 * - update: installed version, check now, automatic checks, pre-releases
 *   (the GitHub Releases channel comes with step 2: simulated here).
 * Each create() adds a holder (a transparent column) to column and returns
 * it; everything is freed with it. UI thread only. */
#include "lvgl/lvgl.h"
#include "app/meshcore_prefs.h"
#include "app/meshcore_http.h"
#include "app/meshcore_model.h"

lv_obj_t *meshcore_display_settings_create(lv_obj_t *column, bool compact);
lv_obj_t *meshcore_bluetooth_settings_create(lv_obj_t *column, bool compact);
lv_obj_t *meshcore_tools_settings_create(lv_obj_t *column, bool compact);
lv_obj_t *meshcore_update_settings_create(lv_obj_t *column, bool compact);
/* Where the update check goes (copied; the same transport as the map's).
 * NULL or never set: RECHERCHER says there is no network. Once, before the
 * screens; later calls are ignored. */
void meshcore_update_settings_set_transport(const meshcore_http_transport_t *transport);
/* Automatic check (0.9.0, "Rechercher les mises à jour automatiquement"):
 * MESHCORE_UPDATE_AUTO_AFTER_NET_MS after Internet arrives (0.9.29; a
 * minute after the start before), then once a day; again after an hour
 * when GitHub could not answer. A newer version is announced once, through
 * notice (the navigation's banner). */
#define MESHCORE_UPDATE_AUTO_AFTER_NET_MS 3000U
#define MESHCORE_UPDATE_AUTO_EVERY_MS (24U * 3600U * 1000U)
#define MESHCORE_UPDATE_AUTO_RETRY_MS (3600U * 1000U)
void meshcore_update_settings_set_notice(void (*notice)(void *context, const char *version, bool beta), void *context);
void meshcore_update_settings_clear_notice(void *context);
/* 0.9.29: a newer version found by the last check that answered (automatic
 * or RECHERCHER), for the pastille in the top bar and on Options; tag gets
 * its name ("v0.9.29") when not NULL. Cleared by an answer "up to date".
 * Always false with the automatic check off, and for a beta with betas off. */
bool meshcore_update_settings_available(char *tag, size_t size);
/* Tests: as at the start (never checked, nothing announced). */
void meshcore_update_settings_auto_reset(void);
/* Tests: forgets an installation shown in the Update section (0.9.20). */
void meshcore_update_settings_reset_install(void);
/* Waits for a check in flight (end of program, tests). */
void meshcore_update_settings_shutdown(void);
/* Tools: the auto-add setting goes into backups and comes back from them. */
void meshcore_tools_settings_bind_model(lv_obj_t *tools, meshcore_model_t *model);
/* Texts again (from the settings in force, the Bluetooth state...). */
void meshcore_device_settings_update(lv_obj_t *holder);

typedef struct {
    /* display */
    lv_obj_t *palette[MESHCORE_PALETTE_COUNT], *palette_note, *palette_restart; /* 1.0.7 */
    lv_obj_t *saver_style[MESHCORE_SAVER_STYLES]; /* 1.0.9: CLOCK, RADAR, WATCH BOARD */
    lv_obj_t *night_auto[MESHCORE_NIGHT_AUTO_MODES], *night_from_more, *night_to_less; /* 1.0.12 */
    char night_note[256];
    lv_obj_t *theme[2], *sound, *volume, *touch_sound, *sound_test, *layout[3], *clock_24h, *zone_less, *zone_more,
        *time_auto, *hour_less, *hour_more, *minute_less, *minute_more, *set_time, *backlight, *sleep_less, *sleep_more,
        *lock_less, *lock_more, *saver, *off_less, *off_more, *animations, /* animations: 0.9.42 */
        *backlight_less, *backlight_more; /* 1.1.5 */
    char zone[64], time[16], backlight_text[16], sleep[24], lock[24], off[24];
    /* 0.9.9: languages (English, then the packs), their GET buttons, RESTART */
    lv_obj_t *language[8], *language_get[8], *restart;
    lv_obj_t *cjk_get; /* 1.0.9: GET CHINESE CHARACTERS */
    char language_code[8][9];
    unsigned int language_count;
    char language_note[640];
    /* 0.9.8 */
    lv_obj_t *tz_auto, *pin, *pin_change, *pin_pad; /* pin_pad: the open sheet's keypad, else NULL */
    char pin_note[256];
    lv_obj_t *wipe; /* 0.9.21: HOLD TO ERASE EVERYTHING */
    lv_obj_t *install_bar; /* 0.9.22: the bar under the installation text */
    lv_obj_t *logs_usb;    /* 0.9.22: SEND OVER USB */
    lv_obj_t *backup_usb;  /* 0.9.51: the backups, SEND OVER USB */
    lv_obj_t *report_qr;   /* 0.9.26: QR code of the report page */
    lv_obj_t *logs_erase;  /* 0.9.24: ERASE THE SENT LOGS (its row hidden until a send) */
    char wipe_note[320];
    lv_obj_t *text_size[2], *text_restart; /* 0.9.26: NORMAL / LARGE, RESTART when it waits */
    char text_note[160];
    /* Bluetooth */
    lv_obj_t *bt, *bt_scan, *bt_found[8], *bt_pair[8], *bt_paired[4], *bt_forget[4];
    unsigned int bt_found_rows, bt_paired_rows;
    char bt_status[128];
    /* tools */
    lv_obj_t *reset, *export_backup, *restore, *logs, *card_recover;
    char info[160], backup_status[200], logs_status[200], card_status[320];
    lv_obj_t *light_test, *light_sheet; /* 1.1.7: TEST THE BACKLIGHT, its sheet while it runs */
    char light_status[200], light_big[32];
    /* update */
    lv_obj_t *check, *auto_check, *beta;
    char update_status[160];
    lv_obj_t *install; /* INSTALL (0.9.20), hidden without an installable newer version */
    char install_status[200];
} meshcore_device_settings_snapshot_t;
bool meshcore_device_settings_snapshot(lv_obj_t *holder, meshcore_device_settings_snapshot_t *out);
#endif
