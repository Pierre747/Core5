#ifndef MESHCORE_PREFS_H
#define MESHCORE_PREFS_H
/* Device preferences of Options (Affichage et verrouillage, Système, Mise
 * à jour) that belong to CORE5 itself, not to the radio: theme, sound,
 * on-screen keyboard, language, clock, backlight, sleep and lock,
 * Bluetooth, update checks. No LVGL.
 *
 * Kept as "key=value" lines (meshcore_prefs_write / _read): the file of the
 * microSD (core5/config/prefs.txt) and the backups use the same text.
 * Nothing secret is ever in it. Unknown keys and bad values are ignored,
 * so an older or newer file never breaks anything. */
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_PREFS_BLE_OTHERS 3U /* 0.9.40: with the one used, the 4 bonds kept */

/* Night vision on (NIGHT) or off (VIOLET, the name of 0.6). */
#define MESHCORE_PREFS_BACKLIGHT_MIN 1U /* 1.1.4 (issue #8); 10 before */

typedef enum { MESHCORE_THEME_VIOLET = 0, MESHCORE_THEME_NIGHT, MESHCORE_THEME_COUNT } meshcore_theme_t;
/* 1.0.7: the colours of the screens, taken at start (night vision is a
 * filter over any of them): violet, amber, glacier blue, day (light). */
/* 1.0.9: what the screensaver shows ("saver_style="): the clock (A), a
 * radar of the nodes heard (B), a watch board (C). */
typedef enum {
    MESHCORE_SAVER_CLOCK = 0,
    MESHCORE_SAVER_RADAR,
    MESHCORE_SAVER_BOARD,
    MESHCORE_SAVER_STYLES
} meshcore_saver_style_t;
/* 1.0.12: night vision switched by itself ("night_auto="), never by
 * default: at set hours (night_from..night_to, minutes of the local day),
 * or from sunset to sunrise where the Tab5 is. */
typedef enum {
    MESHCORE_NIGHT_AUTO_OFF = 0,
    MESHCORE_NIGHT_AUTO_HOURS,
    MESHCORE_NIGHT_AUTO_SUN,
    MESHCORE_NIGHT_AUTO_MODES
} meshcore_night_auto_t;
typedef enum {
    MESHCORE_PALETTE_VIOLET = 0,
    MESHCORE_PALETTE_AMBER,
    MESHCORE_PALETTE_GLACIER,
    MESHCORE_PALETTE_DAY,
    MESHCORE_PALETTE_COUNT
} meshcore_palette_t;
typedef enum {
    MESHCORE_LAYOUT_AZERTY = 0,
    MESHCORE_LAYOUT_QWERTY,
    MESHCORE_LAYOUT_QWERTZ,
    MESHCORE_LAYOUT_COUNT
} meshcore_layout_t;
#define MESHCORE_PREFS_LANGUAGE_SIZE 9 /* a language code: "en", "fr", "pt-br" (meshcore_lang) */

/* Position put in this node's adverts: none, rounded to 0.01 degree
 * (about 1 km), or as the GPS / the fixed position gives it. */
typedef enum {
    MESHCORE_ADVERT_POSITION_NONE,
    MESHCORE_ADVERT_POSITION_APPROX,
    MESHCORE_ADVERT_POSITION_EXACT,
    MESHCORE_ADVERT_POSITION_COUNT
} meshcore_advert_position_t;

typedef struct {
    meshcore_theme_t theme;
    meshcore_palette_t palette; /* 1.0.7, "palette=" */
    bool sound;              /* sounds on */
    unsigned int volume;     /* 0..100 in steps of 10 */
    bool touch_sound;        /* a click on each touch */
    meshcore_layout_t layout; /* CORE5 keyboard and Bluetooth keyboards */
    char language[MESHCORE_PREFS_LANGUAGE_SIZE]; /* "en" built in, else a pack of the card; used at start */
    bool clock_24h;
    unsigned int timezone;   /* index in meshcore_prefs_timezone() */
    bool time_auto;          /* time from the network (NTP) or the mesh */
    unsigned int backlight;  /* 1..100 %: by 1 under 10, by 5 from 10 (1.1.4; 10..100 before) */
    unsigned int sleep_s;    /* screen off after that long untouched, 0 never */
    unsigned int lock_s;     /* lock screen after that long untouched, 0 never */
    bool bluetooth;
    bool update_check;       /* look for new versions (GitHub Releases) */
    bool update_beta;        /* pre-releases too */
    bool dnd;                /* Ne pas déranger: no new-message banner (0.7.0) */
    /* MeshCore options (0.8.0) */
    unsigned int advert_every_min; /* automatic advert (flood), 0 off: 0, 60, 180, 360, 720, 1440 */
    meshcore_advert_position_t advert_position; /* position in adverts */
    bool new_contact_alert;  /* banner when a node is heard for the first time */
    /* Screensaver (0.8.2): asleep, the time, the date and a summary at a
     * low backlight, then the screen off after screen_off_s more (0 never);
     * without it, asleep is the screen off at once. */
    bool screensaver;
    meshcore_saver_style_t saver_style; /* 1.0.9 */
    meshcore_night_auto_t night_auto;   /* 1.0.12, off by default */
    unsigned int night_from, night_to;  /* 1.0.12, minutes of the day, steps of 30 */
    unsigned int screen_off_s; /* 0, 60, 300, 600, 1800, 3600 */
    /* 0.9.8: Ne pas déranger every day from dnd_from to dnd_to (minutes of
     * the day, steps of 30; across midnight when from > to, never when
     * equal), on top of the manual switch. */
    bool dnd_schedule;
    unsigned int dnd_from, dnd_to;
    /* 0.9.8: the time zone follows the position (meshcore_tzauto). */
    bool timezone_auto;
    /* 0.9.21: the set-up assistant was gone through (or skipped). A
     * prefs.txt written before 0.9.21 counts as done. */
    bool setup_done;
    /* 0.9.26: how the radio module is reached (meshcore_radio_link.h):
     * 0 automatic (USB when a companion is plugged in, else Grove), 1 the
     * Grove port only, 2 USB only. */
    unsigned int radio_link;
    /* 0.9.26: bigger text everywhere (fonts drawn at that size, not
     * scaled up). */
    bool text_large;
    /* 0.9.42: light animations (start-up and closing fades, banners sliding
     * in), cheap enough for the Tab5; Options › Screen and lock › Animations. */
    bool animations;
    /* 0.9.36: the Bluetooth companion paired ("" none): its address
     * ("AA:BB:CC:DD:EE:FF"), address type (0 public, 1 random) and name.
     * The pairing keys stay in the Bluetooth stack (NVS), never here. */
    char ble_address[18];
    unsigned int ble_type;
    char ble_name[32];
    /* 0.9.40: the other companions paired before, most recent first
     * (ble_other1..3 in prefs.txt: "AA:BB:CC:DD:EE:FF,type,name"); their
     * keys stay in the Bluetooth stack too (4 bonds). */
    struct {
        char address[18];
        unsigned int type;
        char name[32];
    } ble_others[MESHCORE_PREFS_BLE_OTHERS];
} meshcore_prefs_t;

/* 0.9.40: the companion just paired becomes the one used; the one used
 * before goes first among the others (one entry per address, 3 at most). */
void meshcore_prefs_ble_paired(meshcore_prefs_t *p, const char *address, unsigned int type, const char *name);
/* FORGET: the companion used goes; the most recent other takes its place. */
void meshcore_prefs_ble_forget(meshcore_prefs_t *p);
/* Another companion chosen (index in ble_others): it and the one used swap. */
bool meshcore_prefs_ble_choose(meshcore_prefs_t *p, size_t index);

/* Allowed automatic advert periods, value -> next one (as sleep_step). */
unsigned int meshcore_prefs_advert_step(unsigned int minutes, int dir);

void meshcore_prefs_defaults(meshcore_prefs_t *prefs);
/* Every field back to an allowed value. */
void meshcore_prefs_sanitize(meshcore_prefs_t *prefs);

/* Allowed steps; value -> next one in direction dir (−1, +1), the same at
 * a limit; dir 0 snaps to the nearest allowed value. */
unsigned int meshcore_prefs_sleep_step(unsigned int seconds, int dir); /* 0, 30, 60, 120, 300, 600 */
unsigned int meshcore_prefs_lock_step(unsigned int seconds, int dir);  /* 0, 60, 300, 900 */
unsigned int meshcore_prefs_screen_off_step(unsigned int seconds, int dir); /* 0, 60, 300, 600, 1800, 3600 */
/* Whether the schedule covers that minute of the day (0..1439). */
bool meshcore_prefs_dnd_scheduled_at(const meshcore_prefs_t *prefs, unsigned int minute);
/* 1.0.12: minute (of the local day) inside night_from..night_to. */
bool meshcore_prefs_night_hours_at(const meshcore_prefs_t *prefs, unsigned int minute);
/* Next allowed time of the schedule, 30 min away, wrapping around midnight. */
unsigned int meshcore_prefs_dnd_step(unsigned int minute, int dir);
/* 1.1.5: the backlight one step lower (dir < 0) or higher: by 1 under 10 %,
 * by 5 from 10 % (9 -> 10 -> 15, 15 -> 10 -> 9), kept within 1..100. */
unsigned int meshcore_prefs_backlight_step(unsigned int percent, int dir);
/* "22:00". */
void meshcore_prefs_hour_text(unsigned int minute, char *out, size_t size);
/* "jamais", "30 s", "2 min". */
void meshcore_prefs_duration_text(unsigned int seconds, char *out, size_t size);

typedef struct {
    const char *id;    /* "Europe/Paris" */
    const char *label; /* "Paris, Bruxelles (CET/CEST)" */
    const char *posix; /* TZ string for setenv("TZ") */
} meshcore_timezone_t;
size_t meshcore_prefs_timezone_count(void);
const meshcore_timezone_t *meshcore_prefs_timezone(size_t index);
/* "AZERTY", "QWERTY", "QWERTZ"; "Violet", "Night vision" (translated). */
const char *meshcore_prefs_layout_name(meshcore_layout_t layout);
const char *meshcore_prefs_theme_name(meshcore_theme_t theme);
/* 1.0.7: "Violet", "Amber", "Glacier", "Day" (translated). */
const char *meshcore_prefs_palette_name(meshcore_palette_t palette);

/* "theme=violet\n..." into out; the length, or 0 when it does not fit. */
size_t meshcore_prefs_write(const meshcore_prefs_t *prefs, char *out, size_t size);
/* Applies the lines of text it knows over prefs (sanitized after); the
 * number of lines taken. */
unsigned int meshcore_prefs_read(meshcore_prefs_t *prefs, const char *text);
#endif
