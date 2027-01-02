/* Options, application side: preferences (defaults, steps, text round
 * trip, hostile text), backups (round trip, nothing secret, bad files),
 * logbook (cleaning of secrets, ring, file), Bluetooth state machine
 * (simulated search, pairing, refusals, off and on, backend calls), and
 * the model's radio settings and contact purge with the simulator. */
#include "app/meshcore_seen.h"
#include "app/meshcore_backup.h"
#include "app/meshcore_bt.h"
#include "app/meshcore_logbook.h"
#include "app/meshcore_model.h"
#include "app/meshcore_prefs.h"
#include "app/meshcore_radio_link.h"
#include "app/meshcore_boot_guard.h"
#include "app/meshcore_update.h"
#include "app/meshcore_sim.h"
#include "app/meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

static void test_prefs(void)
{
    meshcore_prefs_t p, q;
    meshcore_prefs_defaults(&p);
    CHECK(p.theme == MESHCORE_THEME_VIOLET && p.layout == MESHCORE_LAYOUT_QWERTY && strcmp(p.language, "en") == 0);
    /* US English out of the box (0.9.9): QWERTY, 12-hour clock. */
    CHECK(!p.clock_24h && p.backlight == 80 && p.sleep_s == 0 && p.lock_s == 0 && !p.bluetooth && p.update_check);
    CHECK(strcmp(meshcore_prefs_timezone(p.timezone)->id, "Europe/Paris") == 0 && meshcore_prefs_timezone_count() >= 8);
    CHECK(meshcore_prefs_timezone(99) == NULL);
    /* Steps. */
    /* Automatic advert: off, 1, 3, 6, 12, 24 h. */
    CHECK(meshcore_prefs_advert_step(0, 1) == 60 && meshcore_prefs_advert_step(1440, 1) == 1440 &&
          meshcore_prefs_advert_step(60, -1) == 0 && meshcore_prefs_advert_step(200, 0) == 180);
    CHECK(meshcore_prefs_sleep_step(0, 1) == 30 && meshcore_prefs_sleep_step(600, 1) == 600 && meshcore_prefs_sleep_step(45, 0) == 30);
    CHECK(meshcore_prefs_lock_step(300, -1) == 60 && meshcore_prefs_lock_step(0, -1) == 0);
    /* Screensaver (0.8.2): on, then the screen off after 10 min. */
    CHECK(p.screensaver && p.screen_off_s == 600);
    CHECK(meshcore_prefs_screen_off_step(600, 1) == 1800 && meshcore_prefs_screen_off_step(3600, 1) == 3600 &&
          meshcore_prefs_screen_off_step(60, -1) == 0 && meshcore_prefs_screen_off_step(400, 0) == 300);
    char t[24];
    meshcore_prefs_duration_text(0, t, sizeof(t));
    CHECK(strcmp(t, "jamais") == 0);
    meshcore_prefs_duration_text(120, t, sizeof(t));
    CHECK(strcmp(t, "2 min") == 0);
    /* Round trip. */
    p.theme = MESHCORE_THEME_NIGHT;
    p.palette = MESHCORE_PALETTE_DAY; /* 1.0.7 */
    p.layout = MESHCORE_LAYOUT_QWERTZ;
    snprintf(p.language, sizeof(p.language), "fr");
    p.clock_24h = true;
    p.timezone = 7;
    p.backlight = 35;
    p.sleep_s = 120;
    p.lock_s = 300;
    p.bluetooth = true;
    p.volume = 30;
    p.dnd = true;
    p.advert_every_min = 360;
    p.advert_position = MESHCORE_ADVERT_POSITION_APPROX;
    p.new_contact_alert = false;
    p.screensaver = false;
    p.screen_off_s = 1800;
    p.dnd_schedule = true;
    p.dnd_from = 23 * 60 + 30;
    p.dnd_to = 6 * 60;
    p.timezone_auto = false;
    p.radio_link = MESHCORE_RADIO_LINK_USB;
    p.text_large = true;
    p.saver_style = MESHCORE_SAVER_BOARD; /* 1.0.9 */
    char text[1024];
    CHECK(meshcore_prefs_write(&p, text, sizeof(text)) > 0);
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, text) == 37); /* 0.9.36: + ble_address, ble_type, ble_name; 1.0.7: + palette; 1.0.9: + saver_style; 1.0.12: + night_auto, night_from, night_to */
    CHECK(memcmp(&p, &q, sizeof(p)) == 0);
    CHECK(strstr(text, "radio_link=usb\ntext_large=1\n") != NULL && strstr(text, "saver_style=board\n") != NULL);
    /* 1.0.9: the clock by default; an unknown style is ignored. */
    meshcore_prefs_defaults(&q);
    CHECK(q.saver_style == MESHCORE_SAVER_CLOCK && meshcore_prefs_read(&q, "saver_style=lava\n") == 0 &&
          q.saver_style == MESHCORE_SAVER_CLOCK);
    CHECK(meshcore_prefs_read(&q, "saver_style=radar\n") == 1 && q.saver_style == MESHCORE_SAVER_RADAR);
    q.saver_style = 9;
    meshcore_prefs_sanitize(&q);
    CHECK(q.saver_style == MESHCORE_SAVER_CLOCK);
    /* 0.9.26: automatic link and normal text by default; a bad value is
     * ignored, an impossible one brought back to automatic. */
    meshcore_prefs_defaults(&q);
    CHECK(q.radio_link == MESHCORE_RADIO_LINK_AUTO && !q.text_large);
    CHECK(meshcore_prefs_read(&q, "radio_link=infrared\n") == 0 && q.radio_link == MESHCORE_RADIO_LINK_AUTO); /* bluetooth exists since 0.9.36 */
    CHECK(meshcore_prefs_read(&q, "radio_link=grove\n") == 1 && q.radio_link == MESHCORE_RADIO_LINK_GROVE);
    q.radio_link = 7;
    meshcore_prefs_sanitize(&q);
    CHECK(q.radio_link == MESHCORE_RADIO_LINK_AUTO);
    /* Set-up assistant (0.9.21): not done by default, done once written;
     * a prefs.txt from before 0.9.21 (no setup_done line) counts as done. */
    meshcore_prefs_defaults(&q);
    CHECK(!q.setup_done && strstr(text, "setup_done=0\n") != NULL);
    CHECK(meshcore_prefs_read(&q, "") == 0 && !q.setup_done);
    CHECK(meshcore_prefs_read(&q, "theme=night\nsetup_done=0\n") == 2 && !q.setup_done);
    CHECK(meshcore_prefs_read(&q, "theme=night\n") == 1 && q.setup_done);
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "setup_done=1\n") == 1 && q.setup_done);
    CHECK(meshcore_prefs_write(&p, text, 20) == 0 && text[0] == '\0'); /* does not fit */
    /* Hostile or odd text: ignored line by line, values clamped. */
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "theme=pink\nbacklight=500\nbacklight=3\nsleep=45\nvolume=-1\nkeyboard=dvorak\n"
                                  "timezone=Mars/Olympus\nbluetooth=yes\n# comment\n=\nlanguage=en\r\nnope\n") == 3);
    CHECK(q.theme == MESHCORE_THEME_VIOLET && q.backlight == 3 && q.sleep_s == 30 && q.layout == MESHCORE_LAYOUT_QWERTY);
    /* 1.1.4: 1 % at least; by 5 from 10 up. */
    meshcore_prefs_t bl;
    meshcore_prefs_defaults(&bl);
    CHECK(meshcore_prefs_read(&bl, "backlight=0\n") == 1 && bl.backlight == 1);
    CHECK(meshcore_prefs_read(&bl, "backlight=9\n") == 1 && bl.backlight == 9);
    CHECK(meshcore_prefs_read(&bl, "backlight=12\n") == 1 && bl.backlight == 10);
    CHECK(meshcore_prefs_read(&bl, "backlight=13\n") == 1 && bl.backlight == 15);
    /* 1.1.5: the − and + steps. */
    CHECK(meshcore_prefs_backlight_step(1, -1) == 1 && meshcore_prefs_backlight_step(1, 1) == 2);
    CHECK(meshcore_prefs_backlight_step(9, 1) == 10 && meshcore_prefs_backlight_step(10, 1) == 15);
    CHECK(meshcore_prefs_backlight_step(15, -1) == 10 && meshcore_prefs_backlight_step(10, -1) == 9);
    CHECK(meshcore_prefs_backlight_step(100, 1) == 100 && meshcore_prefs_backlight_step(100, -1) == 95);
    CHECK(meshcore_prefs_backlight_step(12, 1) == 15 && meshcore_prefs_backlight_step(12, -1) == 10);
    CHECK(meshcore_prefs_backlight_step(0, 0) == 1 && meshcore_prefs_backlight_step(500, 0) == 100);
    CHECK(strcmp(q.language, "en") == 0 && !q.bluetooth && q.volume == 60);
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "screen_off=99999\nscreensaver=2\n") == 0 && q.screen_off_s == 600 && q.screensaver);
    CHECK(meshcore_prefs_read(&q, "screen_off=2000\nscreensaver=0\n") == 2 && q.screen_off_s == 1800 && !q.screensaver);
    /* The interface scale of 0.9.0 is gone (0.9.1): its line, left in an
     * older prefs.txt, is ignored. */
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "ui_scale=125\n") == 0);
    /* Language codes (0.9.9): a pack name, never a path; an older
     * language=fr stays French (the pack decides at start). */
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "language=fr\n") == 1 && strcmp(q.language, "fr") == 0);
    CHECK(meshcore_prefs_read(&q, "language=pt-br\n") == 1 && strcmp(q.language, "pt-br") == 0);
    CHECK(meshcore_prefs_read(&q, "language=../x\nlanguage=F\nlanguage=toolongcode\nlanguage=\n") == 0 &&
          strcmp(q.language, "pt-br") == 0);
    memset(q.language, 'x', sizeof(q.language)); /* no terminator: back to English */
    meshcore_prefs_sanitize(&q);
    CHECK(strcmp(q.language, "en") == 0 && q.language[sizeof(q.language) - 1] == '\0');
    char longline[400];
    memset(longline, 'a', sizeof(longline) - 1);
    longline[sizeof(longline) - 1] = '\0';
    CHECK(meshcore_prefs_read(&q, longline) == 0);
    CHECK(strcmp(meshcore_prefs_layout_name(MESHCORE_LAYOUT_QWERTY), "QWERTY") == 0);
    CHECK(strcmp(meshcore_prefs_theme_name(MESHCORE_THEME_NIGHT), "Vision nocturne") == 0);
    /* 1.0.7: the palette, violet by default and for a file without it (an
     * older one), night vision on top of any; an unknown one ignored. */
    meshcore_prefs_defaults(&q);
    CHECK(q.palette == MESHCORE_PALETTE_VIOLET);
    CHECK(meshcore_prefs_read(&q, "theme=night\n") == 1 && q.palette == MESHCORE_PALETTE_VIOLET && q.theme == MESHCORE_THEME_NIGHT);
    CHECK(meshcore_prefs_read(&q, "palette=glacier\n") == 1 && q.palette == MESHCORE_PALETTE_GLACIER && q.theme == MESHCORE_THEME_NIGHT);
    CHECK(meshcore_prefs_read(&q, "palette=pink\npalette=../day\npalette=\n") == 0 && q.palette == MESHCORE_PALETTE_GLACIER);
    q.palette = (meshcore_palette_t)9;
    meshcore_prefs_sanitize(&q);
    CHECK(q.palette == MESHCORE_PALETTE_VIOLET);
    CHECK(strcmp(meshcore_prefs_palette_name(MESHCORE_PALETTE_AMBER), "Ambre") == 0 &&
          strcmp(meshcore_prefs_palette_name(MESHCORE_PALETTE_DAY), "Jour") == 0 &&
          strcmp(meshcore_prefs_palette_name(MESHCORE_PALETTE_COUNT), "?") == 0);
    /* 0.9.8: scheduled Ne pas déranger, 22:00 to 07:00 by default, off;
     * across midnight, the same day, or never (from = to). */
    meshcore_prefs_defaults(&q);
    CHECK(!q.dnd_schedule && q.dnd_from == 1320 && q.dnd_to == 420 && q.timezone_auto);
    CHECK(!meshcore_prefs_dnd_scheduled_at(&q, 23 * 60));
    q.dnd_schedule = true;
    CHECK(meshcore_prefs_dnd_scheduled_at(&q, 22 * 60) && meshcore_prefs_dnd_scheduled_at(&q, 23 * 60 + 59));
    CHECK(meshcore_prefs_dnd_scheduled_at(&q, 0) && meshcore_prefs_dnd_scheduled_at(&q, 6 * 60 + 59));
    CHECK(!meshcore_prefs_dnd_scheduled_at(&q, 7 * 60) && !meshcore_prefs_dnd_scheduled_at(&q, 12 * 60) &&
          !meshcore_prefs_dnd_scheduled_at(&q, 21 * 60 + 59));
    q.dnd_from = 13 * 60;
    q.dnd_to = 14 * 60; /* a nap */
    CHECK(meshcore_prefs_dnd_scheduled_at(&q, 13 * 60 + 30) && !meshcore_prefs_dnd_scheduled_at(&q, 14 * 60) &&
          !meshcore_prefs_dnd_scheduled_at(&q, 12 * 60 + 59));
    q.dnd_to = q.dnd_from;
    CHECK(!meshcore_prefs_dnd_scheduled_at(&q, 13 * 60));
    CHECK(meshcore_prefs_dnd_step(23 * 60 + 30, 1) == 0 && meshcore_prefs_dnd_step(0, -1) == 23 * 60 + 30 &&
          meshcore_prefs_dnd_step(7 * 60 + 10, 0) == 7 * 60 && meshcore_prefs_dnd_step(7 * 60 + 20, 0) == 7 * 60 + 30);
    meshcore_prefs_hour_text(7 * 60 + 30, t, sizeof(t));
    CHECK(strcmp(t, "07:30") == 0);
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "dnd_from=1500\ndnd_to=95\ndnd_schedule=1\n") == 2 && q.dnd_to == 90 &&
          q.dnd_from == 1320 && q.dnd_schedule);
}

/* Nodes already announced (0.8.2): kept on the card, read back, bounded. */
static void test_seen(const char *dir)
{
    char path[256];
    meshcore_seen_reset();
    meshcore_seen_set_storage(dir);
    CHECK(meshcore_seen_count() == 0);
    const uint8_t a[MESHCORE_MODEL_KEY_PREFIX] = {0xF5, 0x94, 0x60, 1, 2, 3}, b[MESHCORE_MODEL_KEY_PREFIX] = {9};
    CHECK(!meshcore_seen_check_and_add(a) && meshcore_seen_check_and_add(a) && !meshcore_seen_check_and_add(b));
    CHECK(meshcore_seen_check_and_add(NULL) && meshcore_seen_count() == 2);
    snprintf(path, sizeof(path), "%s/core5/config/seen_nodes.txt", dir);
    /* 0.9.53 (issue #6): written by the flush only, once per change. */
    CHECK(!meshcore_storage_is_file(path));
    CHECK(meshcore_seen_flush() && !meshcore_seen_flush());
    uint8_t text[64];
    size_t size = 0;
    CHECK(meshcore_storage_read(path, text, sizeof(text) - 1, &size));
    text[size] = '\0';
    CHECK(strcmp((const char *)text, "f59460010203\n090000000000\n") == 0);
    /* A restart: read back. Odd lines skipped. */
    meshcore_seen_reset();
    meshcore_seen_set_storage(dir);
    CHECK(meshcore_seen_count() == 2 && meshcore_seen_check_and_add(a) && meshcore_seen_check_and_add(b));
    const char *odd = "zz9460010203\nF59460010204\r\n123\n\n";
    CHECK(meshcore_storage_write_atomic(path, odd, strlen(odd)));
    meshcore_seen_reset();
    meshcore_seen_set_storage(dir);
    CHECK(meshcore_seen_count() == 1 && !meshcore_seen_check_and_add(a));
    /* Full: the oldest goes. */
    meshcore_seen_reset();
    meshcore_seen_set_storage(NULL); /* memory only */
    uint8_t k[MESHCORE_MODEL_KEY_PREFIX] = {0};
    for (unsigned int i = 0; i < MESHCORE_SEEN_MAX + 1U; ++i) {
        k[0] = (uint8_t)i;
        k[1] = (uint8_t)(i >> 8);
        CHECK(!meshcore_seen_check_and_add(k));
    }
    CHECK(meshcore_seen_count() == MESHCORE_SEEN_MAX);
    k[0] = 0;
    k[1] = 0;
    CHECK(!meshcore_seen_check_and_add(k)); /* the first one went */
    meshcore_seen_reset();
}

static void test_backup(const char *dir)
{
    meshcore_backup_t b, r;
    memset(&b, 0, sizeof(b));
    meshcore_prefs_defaults(&b.prefs);
    b.prefs.backlight = 55;
    meshcore_map_config_defaults(&b.map);
    b.map.fixed_set = true;
    b.map.fixed = (meshcore_geo_point_t){44.4985, 0.166};
    snprintf(b.map.basemap, sizeof(b.map.basemap), "carto/dark_all");
    b.map.gps_enabled = false;
    b.has_autoadd = true;
    b.autoadd = (meshcore_autoadd_t){true, MESHCORE_AUTOADD_REPEATER | MESHCORE_AUTOADD_SENSOR, 3};
    char text[MESHCORE_BACKUP_MAX];
    size_t n = meshcore_backup_compose(&b, text, sizeof(text));
    CHECK(n > 0 && strstr(text, "No API key") != NULL && strstr(text, "fixed=44.498500,0.166000") != NULL);
    CHECK(strstr(text, "key") == NULL || strstr(text, "key=") == NULL); /* no key field at all */
    memset(&r, 0, sizeof(r));
    meshcore_prefs_defaults(&r.prefs);
    meshcore_map_config_defaults(&r.map);
    unsigned int sections = 0;
    CHECK(meshcore_backup_parse(text, &r, &sections) && sections == 3);
    CHECK(r.prefs.backlight == 55 && strcmp(r.map.basemap, "carto/dark_all") == 0 && !r.map.gps_enabled);
    CHECK(r.map.fixed_set && r.map.fixed.latitude == 44.4985 && r.map.fixed.longitude == 0.166);
    CHECK(r.has_autoadd && r.autoadd.manual && r.autoadd.config == (MESHCORE_AUTOADD_REPEATER | MESHCORE_AUTOADD_SENSOR) &&
          r.autoadd.max_hops == 3);
    /* Not a backup; hostile values kept out. */
    CHECK(!meshcore_backup_parse("theme=night\n", &r, NULL));
    meshcore_backup_t h;
    memset(&h, 0, sizeof(h));
    meshcore_prefs_defaults(&h.prefs);
    meshcore_map_config_defaults(&h.map);
    CHECK(meshcore_backup_parse("# CORE5 sauvegarde v1\n[map]\nbasemap=../../etc\"x\nfixed=95,1\n"
                                "zoom_max=99\n[mesh]\nautoadd_config=255\nautoadd_max_hops=99\n",
                                &h, &sections));
    CHECK(strcmp(h.map.basemap, "") == 0 && !h.map.fixed_set && h.map.zoom_max <= 19 && !h.has_autoadd);
    /* Paths. */
    char path[300];
    CHECK(!meshcore_backup_latest_path(dir, path, sizeof(path)));
    CHECK(meshcore_backup_next_path(dir, path, sizeof(path)) && strstr(path, "core5-backup-001.txt") != NULL);
    CHECK(meshcore_storage_write_atomic(path, text, n));
    CHECK(meshcore_backup_next_path(dir, path, sizeof(path)) && strstr(path, "-002.txt") != NULL);
    CHECK(meshcore_backup_latest_path(dir, path, sizeof(path)) && strstr(path, "core5-backup-001.txt") != NULL);
    /* A backup of an older version (French name) counts and is found (0.9.9). */
    char older[320];
    snprintf(older, sizeof(older), "%s/core5-sauvegarde-002.txt", dir);
    CHECK(meshcore_storage_write_atomic(older, text, n));
    CHECK(meshcore_backup_latest_path(dir, path, sizeof(path)) && strcmp(path, older) == 0);
    CHECK(meshcore_backup_next_path(dir, path, sizeof(path)) && strstr(path, "core5-backup-003.txt") != NULL);
    CHECK(remove(older) == 0);
    /* One listing, the highest number wins (0.9.12, no stat() per number):
     * a gap is not filled, odd names are ignored. */
    char far[320], odd[320];
    snprintf(far, sizeof(far), "%s/core5-backup-007.txt", dir);
    snprintf(odd, sizeof(odd), "%s/core5-backup-900.bak", dir);
    CHECK(meshcore_storage_write_atomic(far, text, n) && meshcore_storage_write_atomic(odd, text, n));
    CHECK(meshcore_backup_latest_path(dir, path, sizeof(path)) && strcmp(path, far) == 0);
    CHECK(meshcore_backup_next_path(dir, path, sizeof(path)) && strstr(path, "core5-backup-008.txt") != NULL);
    CHECK(remove(far) == 0 && remove(odd) == 0);
    /* No folder: nothing to restore, the first number to write. */
    CHECK(!meshcore_backup_latest_path("/nonexistent/core5/backup", path, sizeof(path)));
    CHECK(meshcore_backup_next_path("/nonexistent/core5/backup", path, sizeof(path)) && strstr(path, "-001.txt") != NULL);
}

static uint32_t fake_uptime(void) { return 12345; }

static void test_logbook(const char *dir)
{
    meshcore_logbook_clear();
    meshcore_logbook_set_clock(fake_uptime);
    meshcore_logbook_add("carte", "GET /v1/tile/x.png?apiKey=6dc7fb95a3b246cf&z=3 password=hunter2 psk=AAAA key=ZZZZ");
    char line[MESHCORE_LOGBOOK_LINE_SIZE];
    CHECK(meshcore_logbook_count() == 1 && meshcore_logbook_line(0, line, sizeof(line)));
    CHECK(strstr(line, "6dc7fb95") == NULL && strstr(line, "hunter2") == NULL && strstr(line, "AAAA") == NULL &&
          strstr(line, "ZZZZ") == NULL);
    CHECK(strstr(line, "apiKey=…") != NULL && strstr(line, "[     12.345] carte:") == line);
    meshcore_logbook_add("x", "monkey=banana\tline\nbreak"); /* "key" inside a word is not a key; controls go */
    CHECK(meshcore_logbook_line(1, line, sizeof(line)) && strstr(line, "monkey=banana line break") != NULL);
    for (int i = 0; i < MESHCORE_LOGBOOK_LINES + 10; ++i) {
        char t[32];
        snprintf(t, sizeof(t), "ligne %d", i);
        meshcore_logbook_add("test", t);
    }
    CHECK(meshcore_logbook_count() == MESHCORE_LOGBOOK_LINES);
    CHECK(meshcore_logbook_line(0, line, sizeof(line)) && strstr(line, "ligne 10") != NULL); /* the oldest went */
    CHECK(!meshcore_logbook_line(MESHCORE_LOGBOOK_LINES, line, sizeof(line)));
    char path[300];
    snprintf(path, sizeof(path), "%s/journal.txt", dir);
    CHECK(meshcore_logbook_write(path, "CORE5 0.3.0\nWi-Fi : password=secret123"));
    static uint8_t file[MESHCORE_LOGBOOK_LINES * MESHCORE_LOGBOOK_LINE_SIZE + 8192];
    size_t size = 0;
    CHECK(meshcore_storage_read(path, file, sizeof(file) - 1, &size) && size > 0);
    file[size] = '\0';
    CHECK(strstr((char *)file, "CORE5 0.3.0") != NULL && strstr((char *)file, "secret123") == NULL);
    CHECK(strstr((char *)file, "ligne 265") != NULL);
    meshcore_logbook_clear();
    CHECK(meshcore_logbook_count() == 0);
    meshcore_logbook_set_clock(NULL);
}

static void test_bluetooth(void)
{
    meshcore_bt_t bt;
    meshcore_bt_init(&bt, true);
    uint32_t now = 1000;
    CHECK(!meshcore_bt_scan(&bt, now)); /* off */
    meshcore_bt_set_enabled(&bt, true, now);
    CHECK(bt.enabled && meshcore_bt_scan(&bt, now) && bt.scanning);
    for (int i = 0; i < 60; ++i)
        meshcore_bt_advance(&bt, now += 100);
    CHECK(!bt.scanning && bt.found_count == 4 && strstr(bt.message, "4 appareils") != NULL);
    /* The speaker is refused, a keyboard and a mouse pair. */
    size_t speaker = 3, keyboard = 0, mouse = 1;
    CHECK(bt.found[speaker].kind == MESHCORE_BT_OTHER && !meshcore_bt_pair(&bt, speaker, now));
    CHECK(bt.found[speaker].state == MESHCORE_BT_REFUSED);
    CHECK(meshcore_bt_pair(&bt, keyboard, now) && !meshcore_bt_pair(&bt, mouse, now)); /* one at a time */
    CHECK(bt.found[keyboard].state == MESHCORE_BT_PAIRING);
    for (int i = 0; i < 15; ++i)
        meshcore_bt_advance(&bt, now += 100);
    CHECK(bt.paired_count == 1 && bt.paired[0].state == MESHCORE_BT_CONNECTED);
    CHECK(meshcore_bt_pair(&bt, mouse, now));
    for (int i = 0; i < 15; ++i)
        meshcore_bt_advance(&bt, now += 100);
    CHECK(meshcore_bt_connected(&bt, MESHCORE_BT_KEYBOARD) == 1 && meshcore_bt_connected(&bt, MESHCORE_BT_MOUSE) == 1);
    CHECK(!meshcore_bt_pair(&bt, keyboard, now)); /* already paired */
    /* Off: disconnected, kept; on: they come back. */
    meshcore_bt_set_enabled(&bt, false, now);
    CHECK(bt.paired_count == 2 && meshcore_bt_connected(&bt, MESHCORE_BT_MOUSE) == 0 && bt.found_count == 0);
    CHECK(!meshcore_bt_advance(&bt, now += 5000));
    meshcore_bt_set_enabled(&bt, true, now);
    for (int i = 0; i < 10; ++i)
        meshcore_bt_advance(&bt, now += 100);
    CHECK(meshcore_bt_connected(&bt, MESHCORE_BT_MOUSE) == 1);
    CHECK(meshcore_bt_forget(&bt, 0) && bt.paired_count == 1 && !meshcore_bt_forget(&bt, 5));
    /* Backend calls: bad names and addresses refused; a failed pairing. */
    meshcore_bt_t hw;
    meshcore_bt_init(&hw, false);
    meshcore_bt_set_enabled(&hw, true, 0);
    meshcore_bt_scan(&hw, 0);
    CHECK(!meshcore_bt_found(&hw, "", "AA:BB:CC:DD:EE:FF", MESHCORE_BT_KEYBOARD, -40));
    CHECK(!meshcore_bt_found(&hw, "Kbd", "AA:BB:CC:DD:EE", MESHCORE_BT_KEYBOARD, -40));
    CHECK(!meshcore_bt_found(&hw, "K\x01", "AA:BB:CC:DD:EE:FF", MESHCORE_BT_KEYBOARD, -40));
    CHECK(meshcore_bt_found(&hw, "Kbd", "AA:BB:CC:DD:EE:FF", MESHCORE_BT_KEYBOARD, 30) && hw.found[0].rssi == 0);
    CHECK(meshcore_bt_pair(&hw, 0, 0) && meshcore_bt_pair_result(&hw, "AA:BB:CC:DD:EE:FF", false));
    CHECK(hw.paired_count == 0 && hw.found[0].state == MESHCORE_BT_REFUSED);
    CHECK(!meshcore_bt_pair_result(&hw, "AA:BB:CC:DD:EE:FF", true)); /* nothing pending */
    for (int i = 0; i < 60; ++i)
        meshcore_bt_advance(&hw, (uint32_t)i * 100U);
    CHECK(!hw.scanning && hw.found_count == 1); /* no simulated device on the hardware path */
}

static void test_model_radio_and_purge(void)
{
    static meshcore_model_t model;
    static meshcore_sim_t sim;
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 3));
    for (int i = 0; i < 400; ++i)
        meshcore_sim_advance(&sim, 50);
    const meshcore_radio_config_t *before = meshcore_model_radio(&model);
    CHECK(before != NULL);
    meshcore_radio_config_t r = *before;
    r.spreading_factor = 11;
    r.bandwidth_hz = 250000;
    r.has_tx_power = true;
    r.tx_power_dbm = 14;
    meshcore_radio_config_t bad = r;
    bad.spreading_factor = 13;
    CHECK(!meshcore_model_request_radio(&model, &bad));
    CHECK(meshcore_model_request_radio(&model, &r) && !meshcore_model_request_radio(&model, &r)); /* one at a time */
    CHECK(meshcore_model_radio_state(&model) == MESHCORE_ACTION_QUEUED);
    for (int i = 0; i < 20; ++i)
        meshcore_sim_advance(&sim, 50);
    CHECK(meshcore_model_radio_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_radio(&model)->spreading_factor == 11 && meshcore_model_radio(&model)->bandwidth_hz == 250000);
    /* Purge: contacts not heard for a long time, none with a conversation. */
    uint32_t now = model.now_ms;
    size_t all = meshcore_model_node_count(&model);
    size_t old = meshcore_model_purge_count(&model, 1, now);
    CHECK(all > 0 && old > 0 && old <= all);
    CHECK(meshcore_model_purge_count(&model, 0xFFFFFFFFU, now) == 0 && !meshcore_model_request_purge(&model, 0xFFFFFFFFU, now));
    bool had[64] = {false};
    size_t conversations = meshcore_model_conversation_count(&model);
    for (size_t i = 0; i < conversations && i < 64; ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(&model, i);
        for (size_t n = 0; c->type != MESHCORE_CONVERSATION_CHANNEL && n < meshcore_model_node_count(&model); ++n)
            had[i] = had[i] || memcmp(meshcore_model_node(&model, n)->key, c->key, MESHCORE_MODEL_KEY_PREFIX) == 0;
    }
    CHECK(meshcore_model_request_purge(&model, 1, now) && meshcore_model_purge_state(&model) == MESHCORE_ACTION_QUEUED);
    for (int i = 0; i < 20; ++i)
        meshcore_sim_advance(&sim, 50);
    CHECK(meshcore_model_purge_state(&model) == MESHCORE_ACTION_IDLE);
    CHECK(meshcore_model_node_count(&model) <= all - old + 2); /* a few may have been heard again meanwhile */
    for (size_t i = 0; i < conversations && i < 64; ++i) {
        const meshcore_conversation_t *c = meshcore_model_conversation(&model, i);
        bool found = false;
        for (size_t n = 0; had[i] && n < meshcore_model_node_count(&model); ++n)
            found = found || memcmp(meshcore_model_node(&model, n)->key, c->key, MESHCORE_MODEL_KEY_PREFIX) == 0;
        CHECK(!had[i] || found); /* contacts of conversations kept */
    }
}

/* 0.9.26: which port the companion runs on. */
static void test_radio_link(void)
{
    meshcore_radio_link_mode_t m = MESHCORE_RADIO_LINK_USB;
    CHECK(strcmp(meshcore_radio_link_mode_name(MESHCORE_RADIO_LINK_AUTO), "auto") == 0);
    CHECK(strcmp(meshcore_radio_link_mode_name((meshcore_radio_link_mode_t)9), "auto") == 0);
    CHECK(meshcore_radio_link_mode_parse("grove", &m) && m == MESHCORE_RADIO_LINK_GROVE);
    CHECK(!meshcore_radio_link_mode_parse("GROVE", &m) && !meshcore_radio_link_mode_parse(NULL, &m) && m == MESHCORE_RADIO_LINK_GROVE);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_AUTO, false, false) == MESHCORE_RADIO_PORT_GROVE);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_AUTO, true, false) == MESHCORE_RADIO_PORT_USB);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_GROVE, true, true) == MESHCORE_RADIO_PORT_GROVE);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_USB, false, true) == MESHCORE_RADIO_PORT_NONE);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_USB, true, false) == MESHCORE_RADIO_PORT_USB);
    /* 0.9.36: Bluetooth; automatic takes USB first, then Bluetooth, then Grove. */
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_AUTO, false, true) == MESHCORE_RADIO_PORT_BLE);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_AUTO, true, true) == MESHCORE_RADIO_PORT_USB);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_BLUETOOTH, false, true) == MESHCORE_RADIO_PORT_BLE);
    CHECK(meshcore_radio_link_choose(MESHCORE_RADIO_LINK_BLUETOOTH, true, false) == MESHCORE_RADIO_PORT_NONE);
    meshcore_radio_link_mode_t bt_mode;
    CHECK(meshcore_radio_link_mode_parse("bluetooth", &bt_mode) && bt_mode == MESHCORE_RADIO_LINK_BLUETOOTH &&
          strcmp(meshcore_radio_link_mode_name(MESHCORE_RADIO_LINK_BLUETOOTH), "bluetooth") == 0);
    meshcore_radio_link_status_t st = {.available = true, .port = MESHCORE_RADIO_PORT_USB, .ready = true};
    memset(st.device, 'x', sizeof(st.device)); /* no NUL: cut */
    meshcore_radio_link_publish(&st);
    CHECK(meshcore_radio_link_status()->ready && strlen(meshcore_radio_link_status()->device) == sizeof(st.device) - 1);
    meshcore_radio_link_publish(NULL);
    CHECK(!meshcore_radio_link_status()->available && meshcore_radio_link_status()->port == MESHCORE_RADIO_PORT_NONE);

    /* 0.9.28: the Grove watch while the USB radio is used; 0.9.29: only the
     * exact answer to the question, right after it, counts. */
    meshcore_grove_watch_t w;
    uint8_t ask[8];
    meshcore_grove_watch_start(&w, 1000, true); /* the C6L was in use */
    CHECK(meshcore_grove_watch_present(&w, 1000) && meshcore_grove_watch_poll(&w, 5000, ask, sizeof(ask)) == 0);
    CHECK(meshcore_grove_watch_poll(&w, 11000, ask, 3) == 0); /* too small */
    CHECK(meshcore_grove_watch_poll(&w, 11000, ask, sizeof(ask)) == 4 && ask[0] == '<' && ask[1] == 1 && ask[2] == 0 &&
          ask[3] == 5 && meshcore_grove_watch_poll(&w, 12000, ask, sizeof(ask)) == 0);
    const uint8_t time_answer[] = {'>', 5, 0, 9, 0x10, 0x20, 0x30, 0x6B};
    meshcore_grove_watch_feed(&w, time_answer, 3, 11300); /* cut in two reads */
    meshcore_grove_watch_feed(&w, time_answer + 3, sizeof(time_answer) - 3, 11300);
    CHECK(meshcore_grove_watch_present(&w, 36299) && !meshcore_grove_watch_present(&w, 36300));
    /* Noise on an open line: '>' + sensible lengths, other frames, a late
     * answer, an answer nobody asked for: none of them counts. */
    const uint8_t noise[] = {0x00, 0xFF, '>', 0x2C, 0x01, 'x', '>', 0x05, 0x00, 0x0C, 1, 2, 3, 4, '>', '>', 5, 0};
    CHECK(meshcore_grove_watch_poll(&w, 21000, ask, sizeof(ask)) == 4);
    meshcore_grove_watch_feed(&w, noise, sizeof(noise), 21500);
    meshcore_grove_watch_feed(&w, (const uint8_t[]){9, 1, 2, 3, 4}, 5, 23500); /* the rest, too late */
    CHECK(!meshcore_grove_watch_present(&w, 36300));
    meshcore_grove_watch_feed(&w, time_answer, sizeof(time_answer), 24000); /* not asked */
    CHECK(!meshcore_grove_watch_present(&w, 36300));
    CHECK(meshcore_grove_watch_poll(&w, 31000, ask, sizeof(ask)) == 4);
    meshcore_grove_watch_feed(&w, noise + 14, 4, 31200); /* '>' '>' 5 0: the second '>' starts it */
    meshcore_grove_watch_feed(&w, time_answer + 3, 5, 31200);
    CHECK(meshcore_grove_watch_present(&w, 56199) && !meshcore_grove_watch_present(&w, 56200));
    meshcore_grove_watch_start(&w, 0, false); /* nothing heard yet */
    uint32_t t = 0;
    srand(7);
    for (int k = 0; k < 20000; ++k) { /* a day and a half of random bytes, asked every 10 s */
        t += 10000;
        if (meshcore_grove_watch_poll(&w, t, ask, sizeof(ask)) != 4)
            break;
        uint8_t junk[64];
        for (size_t m = 0; m < sizeof(junk); ++m)
            junk[m] = (uint8_t)(rand() & 0xFF);
        meshcore_grove_watch_feed(&w, junk, sizeof(junk), t + 100);
    }
    CHECK(t == 200000000U && !meshcore_grove_watch_present(&w, t + 100));
    /* 0.9.33: the battery and INSTALL. */
    CHECK(meshcore_update_power(true, 20, false) == MESHCORE_UPDATE_POWER_OK);
    CHECK(meshcore_update_power(true, 19, false) == MESHCORE_UPDATE_POWER_LOW);
    CHECK(meshcore_update_power(true, 0, true) == MESHCORE_UPDATE_POWER_OK); /* the cable */
    CHECK(meshcore_update_power(false, 0, false) == MESHCORE_UPDATE_POWER_UNKNOWN);
    CHECK(meshcore_update_power(false, 0, true) == MESHCORE_UPDATE_POWER_OK);
    CHECK(!meshcore_update_power_stop(true, 10, false) && meshcore_update_power_stop(true, 9, false));
    CHECK(!meshcore_update_power_stop(true, 2, true) && !meshcore_update_power_stop(false, 0, false));
    /* 0.9.31: starts that do not finish. */
    CHECK(meshcore_boot_guard_decide(0, true, false) == MESHCORE_BOOT_GUARD_NOTHING);
    CHECK(meshcore_boot_guard_decide(1, true, false) == MESHCORE_BOOT_GUARD_NOTHING);
    CHECK(meshcore_boot_guard_decide(2, true, false) == MESHCORE_BOOT_GUARD_RESTORE_SETTINGS);
    CHECK(meshcore_boot_guard_decide(2, false, true) == MESHCORE_BOOT_GUARD_RESTORE_SETTINGS);
    CHECK(meshcore_boot_guard_decide(3, true, false) == MESHCORE_BOOT_GUARD_NOTHING); /* the settings get a try */
    CHECK(meshcore_boot_guard_decide(4, true, false) == MESHCORE_BOOT_GUARD_PREVIOUS_VERSION);
    CHECK(meshcore_boot_guard_decide(7, true, false) == MESHCORE_BOOT_GUARD_PREVIOUS_VERSION);
    CHECK(meshcore_boot_guard_decide(4, false, false) == MESHCORE_BOOT_GUARD_NOTHING); /* no program there */
    CHECK(meshcore_boot_guard_decide(4, true, true) == MESHCORE_BOOT_GUARD_NOTHING);   /* once only */
    CHECK(meshcore_boot_guard_decide(9, true, true) == MESHCORE_BOOT_GUARD_NOTHING);
    /* 0.9.31: what is wrong with the device on the USB-A port. */
    CHECK(meshcore_radio_link_usb_problem(NULL) == MESHCORE_USB_FINE);
    meshcore_usb_seen_t u = {0};
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE); /* nothing plugged in */
    u.unopened = true;
    u.unopened_ms = MESHCORE_USB_NOT_SERIAL_MS - 1; /* still enumerating */
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE);
    u.unopened_ms = MESHCORE_USB_NOT_SERIAL_MS;
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_NOT_SERIAL);
    u = (meshcore_usb_seen_t){.open = true, .vid = 0x239A, .open_ms = MESHCORE_USB_ANSWER_MS - 1};
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE); /* the T096, still trying */
    u.open_ms = MESHCORE_USB_ANSWER_MS;
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_NO_COMPANION);
    u.answered = true; /* answered once: fine, however long */
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE);
    /* 0.9.35: a CP2102 has its driver: silent like any companion, then
     * "does not answer as a companion" after the five tries. */
    u = (meshcore_usb_seen_t){.open = true, .vid = 0x10C4, .open_ms = MESHCORE_USB_BRIDGE_MS};
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE);
    u.open_ms = MESHCORE_USB_ANSWER_MS;
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_NO_COMPANION);
    u = (meshcore_usb_seen_t){.open = true, .vid = 0x067B, .open_ms = MESHCORE_USB_BRIDGE_MS - 1};
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE); /* a PL2303: two tries first */
    u.open_ms = MESHCORE_USB_BRIDGE_MS;
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_BRIDGE);
    u.answered = true; /* it answered after all: fine */
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE);
    /* 0.9.37: the Unit C6L in Bluetooth mode, powered by the USB-A port:
     * its USB console never answers, and that is no problem. */
    u = (meshcore_usb_seen_t){.open = true, .vid = 0x303A, .open_ms = MESHCORE_USB_ANSWER_MS, .not_used = true};
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE);
    u = (meshcore_usb_seen_t){.unopened = true, .unopened_ms = MESHCORE_USB_NOT_SERIAL_MS, .not_used = true};
    CHECK(meshcore_radio_link_usb_problem(&u) == MESHCORE_USB_FINE);
    /* 0.9.40: the Bluetooth icon of the top bar. */
    {
        meshcore_radio_link_status_t l = {.available = true, .mode = MESHCORE_RADIO_LINK_GROVE,
                                          .port = MESHCORE_RADIO_PORT_GROVE, .ready = true};
        CHECK(meshcore_radio_link_ble_icon(NULL, true) == MESHCORE_BLE_ICON_NONE);
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_NONE); /* Grove chosen */
        l.mode = MESHCORE_RADIO_LINK_BLUETOOTH;
        l.port = MESHCORE_RADIO_PORT_NONE;
        l.ready = false;
        CHECK(meshcore_radio_link_ble_icon(&l, false) == MESHCORE_BLE_ICON_WAIT); /* searching, connecting */
        l.port = MESHCORE_RADIO_PORT_BLE;
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_WAIT); /* connected, radio not ready yet */
        l.ready = true;
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_READY);
        l.mode = MESHCORE_RADIO_LINK_AUTO;
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_READY);
        l.port = MESHCORE_RADIO_PORT_USB; /* automatic, the USB radio first */
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_NONE);
        l.port = MESHCORE_RADIO_PORT_GROVE;
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_WAIT &&
              meshcore_radio_link_ble_icon(&l, false) == MESHCORE_BLE_ICON_NONE);
        l.available = false; /* the simulator */
        CHECK(meshcore_radio_link_ble_icon(&l, true) == MESHCORE_BLE_ICON_NONE);
    }
    /* 0.9.40: the radio's battery. */
    CHECK(meshcore_radio_link_battery_percent(0) == -1 && meshcore_radio_link_battery_percent(4800) == -1);
    CHECK(meshcore_radio_link_battery_percent(3200) == 0 && meshcore_radio_link_battery_percent(4200) == 100);
    CHECK(meshcore_radio_link_battery_percent(3900) == 60 && meshcore_radio_link_battery_percent(3950) == 67);
    CHECK(meshcore_radio_link_battery_percent(4300) == 100);
    {
        char b[48];
        meshcore_radio_link_battery_text(0, b, sizeof(b));
        CHECK(b[0] == '\0');
        meshcore_radio_link_battery_text(3920, b, sizeof(b));
        CHECK(strstr(b, "3") == b && strstr(b, "92 V") != NULL && strstr(b, "63 %") != NULL);
        meshcore_radio_link_battery_text(4710, b, sizeof(b));
        CHECK(strstr(b, "71 V") != NULL && strchr(b, '%') == NULL);
    }
    /* 0.9.40: the banners "lost" and "back". */
    {
        meshcore_ble_watch_t w = {0};
        CHECK(meshcore_ble_watch(NULL, 0, true, true) == MESHCORE_BLE_WATCH_NONE);
        CHECK(meshcore_ble_watch(&w, 0, false, true) == MESHCORE_BLE_WATCH_NONE);      /* never ready: quiet */
        CHECK(meshcore_ble_watch(&w, 9000, false, true) == MESHCORE_BLE_WATCH_NONE);
        CHECK(meshcore_ble_watch(&w, 10000, true, true) == MESHCORE_BLE_WATCH_NONE);   /* ready: nothing to say */
        CHECK(meshcore_ble_watch(&w, 11000, false, true) == MESHCORE_BLE_WATCH_NONE);  /* down... */
        CHECK(meshcore_ble_watch(&w, 12000, true, true) == MESHCORE_BLE_WATCH_NONE);   /* a short drop: quiet */
        CHECK(meshcore_ble_watch(&w, 13000, false, true) == MESHCORE_BLE_WATCH_NONE);
        CHECK(meshcore_ble_watch(&w, 13000 + MESHCORE_BLE_LOST_MS - 1, false, true) == MESHCORE_BLE_WATCH_NONE);
        CHECK(meshcore_ble_watch(&w, 13000 + MESHCORE_BLE_LOST_MS, false, true) == MESHCORE_BLE_WATCH_LOST);
        CHECK(meshcore_ble_watch(&w, 30000, false, true) == MESHCORE_BLE_WATCH_NONE);  /* told once */
        CHECK(meshcore_ble_watch(&w, 31000, true, true) == MESHCORE_BLE_WATCH_BACK);
        CHECK(meshcore_ble_watch(&w, 32000, true, true) == MESHCORE_BLE_WATCH_NONE);
        CHECK(meshcore_ble_watch(&w, 33000, false, false) == MESHCORE_BLE_WATCH_NONE); /* another mode */
        CHECK(meshcore_ble_watch(&w, 60000, false, false) == MESHCORE_BLE_WATCH_NONE);
        CHECK(meshcore_ble_watch(&w, 61000, false, true) == MESHCORE_BLE_WATCH_NONE);  /* back to Bluetooth: quiet */
        CHECK(meshcore_ble_watch(&w, 90000, false, true) == MESHCORE_BLE_WATCH_NONE);
    }
    CHECK(meshcore_radio_link_bridge_vid(0x067B) && !meshcore_radio_link_bridge_vid(0x10C4) &&
          !meshcore_radio_link_bridge_vid(0x1A86) && !meshcore_radio_link_bridge_vid(0x0403) &&
          !meshcore_radio_link_bridge_vid(0x239A) && !meshcore_radio_link_bridge_vid(0x303A));
    char why[320];
    meshcore_radio_link_problem_text(MESHCORE_USB_BRIDGE, "067b:2303", why, sizeof(why));
    CHECK(strstr(why, "(067b:2303)") != NULL && strstr(why, "PL2303") != NULL);
    meshcore_radio_link_problem_text(MESHCORE_USB_NO_COMPANION, "", why, sizeof(why));
    CHECK(strstr(why, "(?)") != NULL && strstr(why, "USB") != NULL);
    meshcore_radio_link_problem_text(MESHCORE_USB_NOT_SERIAL, "046d:c52b", why, sizeof(why));
    CHECK(strstr(why, "046d:c52b") != NULL);
    meshcore_radio_link_problem_text(MESHCORE_USB_FINE, "x", why, sizeof(why));
    CHECK(why[0] == '\0');
    meshcore_grove_watch_stop(&w);
    meshcore_grove_watch_feed(&w, time_answer, sizeof(time_answer), 200);
    CHECK(!meshcore_grove_watch_present(&w, 200) && meshcore_grove_watch_poll(&w, 99999, ask, sizeof(ask)) == 0);
    CHECK(!meshcore_grove_watch_present(NULL, 0));
}

int main(void)
{
    char dir[] = "/tmp/meshcore-options-XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    test_prefs();
    test_radio_link();
    test_backup(dir);
    test_seen(dir);
    test_logbook(dir);
    test_bluetooth();
    test_model_radio_and_purge();
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    CHECK(system(cmd) == 0);
    puts("Options (app): preferences, radio link, backups, logbook, Bluetooth, radio settings and contact purge passed");
    return EXIT_SUCCESS;
}
