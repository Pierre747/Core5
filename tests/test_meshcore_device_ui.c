#define _GNU_SOURCE /* memmem */
#include "app/meshcore_backlight_test.h"
#include "ui/meshcore_typography.h"
/* Options, the screens of phase 1a: Affichage et verrouillage (theme, night
 * filter, backlight veil and hook, keyboard letters, 12/24 h, time zone,
 * manual time, sleep and lock), Système (MeshCore radio editor, auto-add,
 * purge, Bluetooth keyboard and mouse, tools: backup, restore, logs, reset)
 * and Mise à jour (simulated check). At 1280×720 and 320×480. */
#include "ui_test_helpers.h"
#include "app/meshcore_radio_presets.h"
#include "app/meshcore_radio_link.h"
#include "app/meshcore_logbook.h"
#include "app/meshcore_sim.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_version.h"
#include "app/meshcore_lang.h"
#include "app/meshcore_i18n.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_theme.h"
#include "ui/meshcore_device_settings.h"
#include "ui/meshcore_gps_link.h"
#include "ui/meshcore_input.h"
#include "ui/meshcore_pinpad.h"
#include "ui/meshcore_battery_view.h"
#include "ui/meshcore_memory_view.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_map_settings.h"
#include "app/meshcore_gps.h"
#include "ui/meshcore_keyboard.h"
#include "ui/meshcore_mesh_settings.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_chrome.h"
#include "ui/meshcore_notify.h"
#include "ui/meshcore_overlay.h"
#include "ui/meshcore_settings.h"
#include "ui/meshcore_statusbar.h"
#include "ui/meshcore_wipe_sheet.h"
#include "ui/meshcore_setup.h"
#include "ui/meshcore_motion.h"
#include "ui/meshcore_connectivity.h"
#include "app/meshcore_wifi.h"
#include "ui/meshcore_ble_panel.h"
#include "ui/meshcore_radio_sheet.h"
#include "app/meshcore_ble_link.h"
#include "app/meshcore_radio_presets.h"
#include <time.h>
#include <math.h>
#include <stdint.h>
#include <unistd.h>

static uint32_t now = 1000;
static uint32_t clock_now(void) { return now; }
static meshcore_model_t model;
static meshcore_sim_t sim;
static lv_obj_t *nav, *settings;
static char card[64];
static const char *const SECRET = "6dc7fb95a3b246cfa0f3bcef5ce9ed9a";

static void run(uint32_t elapsed)
{
    for (uint32_t done = 0; done < elapsed;) {
        uint32_t step = elapsed - done < 50U ? elapsed - done : 50U;
        meshcore_sim_advance(&sim, step);
        now += step;
        done += step;
        lv_timer_handler();
    }
}
/* The screens' clock only: the simulated mesh keeps its timeline, so the
 * tests after see the same adverts at the same moments (0.9.33). */
static void run_quiet(uint32_t elapsed)
{
    for (uint32_t done = 0; done < elapsed;) {
        uint32_t step = elapsed - done < 50U ? elapsed - done : 50U;
        now += step;
        done += step;
        lv_timer_handler();
    }
}

/* 0.9.33: the battery as the Tab5 reports it, through the model (the
 * navigation passes it on every second) and at once. */
static void set_power(bool known, uint8_t level, bool charging, bool cable)
{
    meshcore_device_status_t d = *meshcore_model_device(&model);
    d.has_battery = known;
    d.battery_percent = level;
    d.charging = charging;
    d.external_power = cable;
    CHECK(meshcore_model_set_device(&model, &d));
    meshcore_device_battery(known, level, charging, cable);
}

static void click(lv_obj_t *obj)
{
    CHECK(obj != NULL && !lv_obj_has_state(obj, LV_STATE_DISABLED));
    lv_obj_send_event(obj, LV_EVENT_CLICKED, NULL);
}

static void flip(lv_obj_t *sw)
{
    CHECK(sw != NULL && !lv_obj_has_state(sw, LV_STATE_DISABLED));
    if (lv_obj_has_state(sw, LV_STATE_CHECKED))
        lv_obj_remove_state(sw, LV_STATE_CHECKED);
    else
        lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_send_event(sw, LV_EVENT_VALUE_CHANGED, NULL);
}

static void slide(lv_obj_t *slider, int32_t value)
{
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    lv_obj_send_event(slider, LV_EVENT_VALUE_CHANGED, NULL);
}

/* Shown on screen: no hidden ancestor. */
static bool shown(lv_obj_t *obj)
{
    for (; obj != NULL; obj = lv_obj_get_parent(obj))
        if (lv_obj_is_hidden(obj))
            return false;
    return true;
}

static bool file_has(const char *path, const char *needle)
{
    static uint8_t text[65536];
    size_t size = 0;
    if (!meshcore_storage_read(path, text, sizeof(text), &size))
        return false;
    return memmem(text, size, needle, strlen(needle)) != NULL;
}

static lv_obj_t *part(meshcore_settings_part_t p)
{
    lv_obj_t *holder = meshcore_settings_part(settings, p);
    CHECK(holder != NULL);
    return holder;
}

/* Brings a holder in view (its timer only refreshes what is visible). */
static void into_view(lv_obj_t *obj)
{
    lv_obj_scroll_to_view_recursive(obj, LV_ANIM_OFF);
    lv_obj_update_layout(nav);
}

/* Index of a key in the keyboard map, -1 when absent. */
static int key_index(lv_obj_t *keyboard, const char *key)
{
    const char *const *map = lv_keyboard_get_map_array(keyboard);
    for (int i = 0; map[i] != NULL && map[i][0] != '\0'; ++i)
        if (strcmp(map[i], key) == 0)
            return i;
    return -1;
}

static void keyboard_cb(lv_obj_t *kb, meshcore_keyboard_action_t a, void *u)
{
    (void)kb;
    (void)a;
    (void)u;
}

static void check_letters(meshcore_layout_t layout, bool compact)
{
    CHECK(meshcore_keyboard_letters() == layout);
    lv_obj_t *kb = meshcore_keyboard_create(lv_display_get_screen_active(lv_display_get_default()), compact, keyboard_cb, NULL);
    CHECK(kb != NULL);
    int a = key_index(kb, "a"), q = key_index(kb, "q"), y = key_index(kb, "y"), z = key_index(kb, "z");
    CHECK(a >= 0 && q >= 0 && y >= 0 && z >= 0);
    if (layout == MESHCORE_LAYOUT_AZERTY)
        CHECK(a < z && z < q);
    else if (layout == MESHCORE_LAYOUT_QWERTY)
        CHECK(q < y && y < a && a < z);
    else
        CHECK(q < z && z < a && a < y);
    lv_obj_delete(kb);
}

/* 0.6.5: a key press redraws the key, not the whole keyboard (0.6.4 redrew
 * 1280x320 on every press and release: 150 ms a frame on the Tab5). */
static int64_t invalidated;
static lv_indev_state_t pointer_state;
static lv_point_t pointer_at;
static void count_invalidated(lv_event_t *e)
{
    const lv_area_t *a = lv_event_get_param(e);
    if (a != NULL)
        invalidated += lv_area_get_size(a);
}
static void pointer_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->state = pointer_state;
    data->point = pointer_at;
}
static void flush_nothing(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}
static void test_keyboard_redraw(void)
{
    static uint16_t band[1280 * 36];
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, band, NULL, sizeof(band), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_nothing);
    lv_indev_t *pointer = lv_indev_create();
    CHECK(pointer);
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, pointer_read);
    lv_indev_set_display(pointer, display);
    lv_timer_pause(lv_indev_get_read_timer(pointer));
    lv_obj_t *kb = meshcore_keyboard_create(lv_display_get_screen_active(display), false, keyboard_cb, NULL);
    CHECK(kb);
    meshcore_keyboard_show(kb, true);
    lv_obj_update_layout(kb);
    lv_refr_now(display);
    lv_display_add_event_cb(display, count_invalidated, LV_EVENT_INVALIDATE_AREA, NULL);
    lv_area_t c;
    lv_obj_get_coords(kb, &c);
    int64_t whole = lv_area_get_size(&c);
    CHECK(whole > 200000);
    pointer_at = (lv_point_t){c.x1 + 60, c.y1 + 40};
    for (int i = 0; i < 3; ++i) {
        invalidated = 0;
        pointer_state = LV_INDEV_STATE_PRESSED;
        lv_indev_read(pointer);
        CHECK(lv_obj_has_state(kb, LV_STATE_PRESSED));
        CHECK(lv_buttonmatrix_get_selected_button(kb) != LV_BUTTONMATRIX_BUTTON_NONE);
        lv_refr_now(display);
        CHECK(invalidated > 0 && invalidated < whole / 10);
        invalidated = 0;
        pointer_state = LV_INDEV_STATE_RELEASED;
        lv_indev_read(pointer);
        lv_refr_now(display);
        CHECK(invalidated > 0 && invalidated < whole / 10);
    }
    lv_indev_delete(pointer);
    lv_obj_delete(kb);
    lv_display_delete(display);
}

/* 0.9.6: the touch click. Keys click at key down, once; things that answer
 * a click click when clicked; empty ground, sliders, disabled buttons and
 * scrolls do not. The setting, the volume and Sons decide; Ne pas déranger
 * does not. */
static unsigned int clicks_heard;
static bool hear(meshcore_sound_t sound, unsigned int volume)
{
    (void)volume;
    if (sound == MESHCORE_SOUND_CLICK)
        ++clicks_heard;
    return true;
}
static unsigned int notes_heard; /* 1.1.1: banner sounds */
static bool hear_notes(meshcore_sound_t sound, unsigned int volume)
{
    (void)volume;
    if (sound != MESHCORE_SOUND_CLICK)
        ++notes_heard;
    return true;
}
static void nothing(lv_event_t *e) { (void)e; }
static void device_tap(void) { (void)meshcore_device_tap(); }
static unsigned int presses_seen;
static void count_press(void) { ++presses_seen; }
static void touch_at(lv_indev_t *pointer, lv_obj_t *obj)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    pointer_at = (lv_point_t){(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
    pointer_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(pointer);
}
static void lift(lv_indev_t *pointer)
{
    pointer_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(pointer);
}
static void test_taps(void)
{
    static uint16_t band[1280 * 36];
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, band, NULL, sizeof(band), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_nothing);
    lv_indev_t *pointer = lv_indev_create();
    CHECK(pointer);
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, pointer_read);
    lv_indev_set_display(pointer, display);
    lv_timer_pause(lv_indev_get_read_timer(pointer));
    meshcore_device_set_sound_hook(hear);
    meshcore_input_watch_taps(pointer, device_tap, count_press);
    meshcore_prefs_t saved = *meshcore_device_prefs(), p = saved;
    p.sound = true;
    p.volume = 50;
    p.touch_sound = true;
    p.dnd = false;
    meshcore_device_set_prefs(&p);
    lv_obj_t *screen = lv_display_get_screen_active(display);
    lv_obj_t *button = lv_obj_create(screen), *inner = lv_obj_create(button), *ground = lv_obj_create(screen);
    lv_obj_t *slider = lv_slider_create(screen), *off = lv_obj_create(screen);
    lv_obj_set_size(button, 200, 100);
    lv_obj_set_pos(button, 20, 20);
    lv_obj_add_event_cb(button, nothing, LV_EVENT_CLICKED, NULL);
    lv_obj_set_size(inner, 80, 40);
    lv_obj_center(inner);
    lv_obj_set_event_bubble(inner, true); /* hands its events to the button */
    lv_obj_set_size(ground, 200, 100);
    lv_obj_set_pos(ground, 300, 20);
    lv_obj_set_size(slider, 200, 20);
    lv_obj_set_pos(slider, 560, 60);
    lv_obj_add_event_cb(slider, nothing, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_set_size(off, 200, 100);
    lv_obj_set_pos(off, 820, 20);
    lv_obj_add_event_cb(off, nothing, LV_EVENT_CLICKED, NULL);
    lv_obj_add_state(off, LV_STATE_DISABLED);
    lv_obj_t *kb = meshcore_keyboard_create(screen, false, keyboard_cb, NULL);
    CHECK(kb);
    meshcore_keyboard_show(kb, true);
    lv_obj_update_layout(screen);
    unsigned int taps = meshcore_device_taps();
    CHECK(meshcore_input_tappable(button) && meshcore_input_tappable(inner));
    CHECK(!meshcore_input_tappable(ground) && !meshcore_input_tappable(slider) && !meshcore_input_tappable(off));
    /* A button: one click, when it is clicked (not at the press); the
     * press is told first (the speaker gets ready). */
    clicks_heard = 0;
    presses_seen = 0;
    touch_at(pointer, button);
    CHECK(clicks_heard == 0 && presses_seen == 1);
    lift(pointer);
    CHECK(clicks_heard == 1 && meshcore_device_taps() == taps + 1);
    /* Its inner part hands the click up: one click. */
    touch_at(pointer, inner);
    lift(pointer);
    CHECK(clicks_heard == 2);
    /* Empty ground, a slider, a disabled button: none. */
    touch_at(pointer, ground);
    lift(pointer);
    CHECK(presses_seen == 3); /* every finger down, even on empty ground */
    touch_at(pointer, slider);
    lift(pointer);
    touch_at(pointer, off);
    lift(pointer);
    CHECK(clicks_heard == 2);
    /* A key: at key down, once. */
    lv_area_t c;
    lv_obj_get_coords(kb, &c);
    pointer_at = (lv_point_t){c.x1 + 60, c.y1 + 40};
    pointer_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(pointer);
    CHECK(clicks_heard == 3);
    lift(pointer);
    CHECK(clicks_heard == 3);
    /* Ne pas déranger (0.9.8, Pierre's choice): silent too. */
    p.dnd = true;
    meshcore_device_set_prefs(&p);
    CHECK(!meshcore_device_taps_on());
    touch_at(pointer, button);
    lift(pointer);
    CHECK(clicks_heard == 3);
    p.dnd = false;
    meshcore_device_set_prefs(&p);
    touch_at(pointer, button);
    lift(pointer);
    CHECK(clicks_heard == 4);
    /* The setting off, Sons off, or the volume at 0: none. */
    p.touch_sound = false;
    meshcore_device_set_prefs(&p);
    touch_at(pointer, button);
    lift(pointer);
    p.touch_sound = true;
    p.sound = false;
    meshcore_device_set_prefs(&p);
    touch_at(pointer, button);
    lift(pointer);
    p.sound = true;
    p.volume = 0;
    meshcore_device_set_prefs(&p);
    CHECK(!meshcore_device_taps_on());
    touch_at(pointer, button);
    lift(pointer);
    CHECK(clicks_heard == 4);
    /* No watcher: none; the indev deleted: forgotten (no use after free). */
    p.volume = 50;
    meshcore_device_set_prefs(&p);
    meshcore_input_watch_taps(NULL, NULL, NULL);
    touch_at(pointer, button);
    lift(pointer);
    CHECK(clicks_heard == 4);
    meshcore_input_watch_taps(pointer, device_tap, count_press);
    lv_indev_delete(pointer);
    meshcore_input_watch_taps(NULL, NULL, NULL);
    meshcore_device_set_prefs(&saved);
    meshcore_device_set_sound_hook(NULL);
    lv_obj_delete(kb);
    lv_display_delete(display);
}

/* 0.6.6: every printable ASCII character can be typed (API keys,
 * passwords), on every letter layout, through letters, "?123" and "#+=". */
static bool on_page(lv_obj_t *kb, const char *key) { return key_index(kb, key) >= 0; }
static void press(lv_obj_t *kb, const char *key)
{
    const char *const *map = lv_keyboard_get_map_array(kb);
    uint32_t id = 0;
    for (size_t i = 0; map[i][0] != '\0'; ++i) {
        if (strcmp(map[i], "\n") == 0)
            continue;
        if (strcmp(map[i], key) == 0) {
            lv_buttonmatrix_set_selected_button(kb, id);
            lv_obj_send_event(kb, LV_EVENT_VALUE_CHANGED, NULL);
            return;
        }
        ++id;
    }
    CHECK(!"key not on this page");
}
static void to_letters(lv_obj_t *kb)
{
    if (on_page(kb, "abc")) /* on "?123" or "#+=" */
        press(kb, "abc");
}
/* Goes to the page that has c (letters, "?123", "#+=") and types it. */
static void type_char(lv_obj_t *kb, char c)
{
    char key[2] = {c, '\0'};
    if (c >= 'A' && c <= 'Z') {
        to_letters(kb);
        press(kb, LV_SYMBOL_UP); /* one capital */
    } else if (!on_page(kb, key)) {
        to_letters(kb);
        if (!on_page(kb, key)) {
            press(kb, "?123");
            if (!on_page(kb, key))
                press(kb, "#+=");
        }
    }
    press(kb, key);
}
static void test_keyboard_ascii(void)
{
    const meshcore_layout_t layouts[] = {MESHCORE_LAYOUT_AZERTY, MESHCORE_LAYOUT_QWERTY, MESHCORE_LAYOUT_QWERTZ};
    meshcore_layout_t before = meshcore_keyboard_letters();
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    for (size_t l = 0; l < sizeof(layouts) / sizeof(layouts[0]); ++l) {
        meshcore_keyboard_set_letters(layouts[l]);
        lv_obj_t *screen = lv_display_get_screen_active(lv_display_get_default());
        lv_obj_t *ta = lv_textarea_create(screen);
        lv_obj_t *kb = meshcore_keyboard_create(screen, false, keyboard_cb, NULL);
        CHECK(ta && kb);
        lv_textarea_set_one_line(ta, true);
        lv_textarea_set_max_length(ta, 0);
        meshcore_keyboard_set_target(kb, ta);
        char all[128];
        size_t n = 0;
        for (char c = '!'; c <= '~'; ++c)
            all[n++] = c;
        all[n] = '\0';
        for (size_t i = 0; i < n; ++i)
            type_char(kb, all[i]);
        CHECK(strcmp(lv_textarea_get_text(ta), all) == 0);
        /* "#+=" and back: "?123" returns, "abc" goes to the letters. */
        to_letters(kb);
        press(kb, "?123");
        press(kb, "#+=");
        CHECK(on_page(kb, "_") && on_page(kb, "[") && on_page(kb, "?123") && !on_page(kb, "1"));
        press(kb, "?123");
        CHECK(on_page(kb, "1") && on_page(kb, "#+="));
        press(kb, "#+=");
        press(kb, "abc");
        CHECK(on_page(kb, "a") && on_page(kb, "?123"));
        /* 0.6.7: shift twice quickly locks the capitals until shift again;
         * twice slowly is one capital, then none. */
        lv_textarea_set_text(ta, "");
        to_letters(kb);
        press(kb, LV_SYMBOL_UP);
        press(kb, LV_SYMBOL_UP); /* same instant: locked */
        press(kb, "A");
        press(kb, "B");
        press(kb, LV_SYMBOL_UP); /* unlocked */
        press(kb, "c");
        press(kb, LV_SYMBOL_UP);
        now += 1000;
        press(kb, LV_SYMBOL_UP); /* too slow: back to lower case */
        press(kb, "d");
        press(kb, LV_SYMBOL_UP);
        press(kb, LV_SYMBOL_UP);
        press(kb, "?123"); /* leaving the letters unlocks */
        press(kb, "abc");
        press(kb, "e");
        CHECK(strcmp(lv_textarea_get_text(ta), "ABcde") == 0);
        lv_obj_delete(kb);
        lv_obj_delete(ta);
    }
    lv_display_delete(display);
    meshcore_keyboard_set_letters(before);
}

static unsigned int backlight_seen = 1000;
static void backlight_hook(unsigned int percent) { backlight_seen = percent; }
static struct {
    bool automatic;
    int hour, minute, calls;
    char zone[64];
} time_seen;
static void time_hook(bool automatic, const char *zone, int hour, int minute)
{
    time_seen.automatic = automatic;
    time_seen.hour = hour;
    time_seen.minute = minute;
    snprintf(time_seen.zone, sizeof(time_seen.zone), "%s", zone != NULL ? zone : "");
    ++time_seen.calls;
}

/* ---- Affichage et verrouillage ---------------------------------------------------------- */

static void count_draws(lv_event_t *e)
{
    ++*(unsigned int *)lv_event_get_user_data(e);
}

/* The screensaver shows the time, the date, and the model's summary. */
static void check_saver(lv_obj_t *saver)
{
    meshcore_screensaver_snapshot_t s;
    CHECK(meshcore_screensaver_snapshot(saver, &s));
    if (meshcore_device_prefs()->clock_24h)
        CHECK(strlen(s.time) == 5 && s.time[2] == ':' && s.date[0] != '\0');
    else /* 12 h (the default since 0.9.9, back after RÉINITIALISER): "9:41 PM" */
        CHECK(strchr(s.time, ':') != NULL && (strstr(s.time, " AM") != NULL || strstr(s.time, " PM") != NULL) &&
              s.date[0] != '\0');
    CHECK(strcmp(s.hint, "TOUCHE L’ÉCRAN POUR RÉVEILLER") == 0);
    char t[64];
    meshcore_screensaver_unread_text((int)meshcore_model_unread(&model), t, sizeof(t));
    CHECK(strcmp(s.unread, t) == 0 && s.unread_lit == (meshcore_model_unread(&model) > 0));
    uint32_t now;
    CHECK(meshcore_model_now(&model, &now));
    meshcore_screensaver_heard_text((int)meshcore_model_heard_within(&model, 3600000U, now), t, sizeof(t));
    CHECK(strcmp(s.heard, t) == 0);
    CHECK(strncmp(s.radio, "Radio prête • ", strlen("Radio prête • ")) == 0 && strstr(s.radio, " MHz") != NULL);
    CHECK(s.drift_x >= -12 && s.drift_x <= 12 && s.drift_y >= -12 && s.drift_y <= 12);
}

/* Waits for a language download (its own thread) and the section's tick. */
static void wait_language(lv_obj_t *holder, meshcore_device_settings_snapshot_t *d, const char *expect)
{
    for (int i = 0; i < 400; ++i) {
        usleep(5000);
        run(300);
        CHECK(meshcore_device_settings_snapshot(holder, d));
        if (strstr(d->language_note, expect) != NULL)
            return;
    }
    fprintf(stderr, "language note: %s\n", d->language_note);
    CHECK(false);
}

static int language_index(const meshcore_device_settings_snapshot_t *d, const char *code)
{
    for (unsigned int i = 0; i < d->language_count; ++i)
        if (strcmp(d->language_code[i], code) == 0)
            return (int)i;
    return -1;
}

static void test_language(lv_obj_t *holder)
{
    meshcore_device_settings_snapshot_t d;
    const meshcore_prefs_t *p = meshcore_device_prefs();
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.language_count == 5); /* + Deutsch, 中文, 1.0.7 */
    int en = language_index(&d, "en"), fr = language_index(&d, "fr"), es = language_index(&d, "es"), de = language_index(&d, "de");
    CHECK(en == 0 && fr > 0 && es > 0 && de > 0);
    CHECK(!lv_obj_is_hidden(d.language[de])); /* built in: chosen with no card pack */
    CHECK(strcmp(p->language, "en") == 0 && lv_obj_has_state(d.language[en], LV_STATE_CHECKED));
    CHECK(lv_obj_is_hidden(d.language_get[en]) && lv_obj_is_hidden(d.restart)); /* no restart hook here */
    /* 1.0.9: the built-in packs are this CORE5's: their button is greyed,
     * "À JOUR". The tests then make every pack count as older. */
    CHECK(!lv_obj_is_hidden(d.language_get[fr]) && lv_obj_has_state(d.language_get[fr], LV_STATE_DISABLED) &&
          find_text(d.language_get[fr], "Français À JOUR"));
    CHECK(lv_obj_has_state(d.language_get[de], LV_STATE_DISABLED) && find_text(d.language_get[de], "Deutsch À JOUR"));
    meshcore_lang_test_outdated(true);
    click(d.language[en]); /* already chosen: only refreshes */
    CHECK(meshcore_device_settings_snapshot(holder, &d) && !lv_obj_has_state(d.language_get[fr], LV_STATE_DISABLED) &&
          find_text(d.language_get[fr], "METTRE À JOUR Français"));
    char path[400];
    snprintf(path, sizeof(path), "%s/core5/lang/fr.lang", card);
    if (!meshcore_storage_is_file(path)) { /* first screen size: the pack is not there yet */
        /* 0.9.26: built in, so chosen even before; UPDATE puts it on the card. */
        CHECK(!lv_obj_is_hidden(d.language[fr]) && !lv_obj_is_hidden(d.language_get[fr]));
        /* A file that is not the language asked for never reaches the card. */
        click(d.language_get[es]);
        wait_language(holder, &d, "refus");
        snprintf(path, sizeof(path), "%s/core5/lang/es.lang", card);
        CHECK(!meshcore_storage_is_file(path));
        click(d.language_get[fr]);
        wait_language(holder, &d, "téléchargé");
        snprintf(path, sizeof(path), "%s/core5/lang/fr.lang", card);
        CHECK(meshcore_storage_is_file(path));
    }
    CHECK(meshcore_device_settings_snapshot(holder, &d));
    /* 0.9.16: a pack on the card offers UPDATE; 0.9.26: a built-in one too,
     * and it can be chosen without the card's pack. */
    CHECK(!lv_obj_is_hidden(d.language[fr]) && !lv_obj_is_hidden(d.language_get[fr]) &&
          find_text(d.language_get[fr], "METTRE À JOUR Français"));
    CHECK(!lv_obj_is_hidden(d.language_get[es]) && !lv_obj_is_hidden(d.language[es]) &&
          find_text(d.language_get[es], "METTRE À JOUR Español"));
    click(d.language[fr]);
    CHECK(strcmp(p->language, "fr") == 0 && lv_obj_has_state(d.language[fr], LV_STATE_CHECKED));
    /* The French of the tests is already in use: nothing to restart. */
    CHECK(meshcore_device_settings_snapshot(holder, &d) && lv_obj_is_hidden(d.restart));
    /* The pack in use fetched again: "updated", read at the next start. */
    click(d.language_get[fr]);
    wait_language(holder, &d, "Pack fr mis à jour : ");
    CHECK(strstr(d.language_note, "Redémarre pour les utiliser.") != NULL);
    CHECK(strstr(d.language_note, "a été fait pour CORE5") == NULL); /* the pack of this version */
    /* A pack made for an older CORE5: meshcore_i18n_version_compare (a pack
     * cannot be swapped here, with screens holding its texts). */
    CHECK(meshcore_i18n_version_compare("0.9.9", "0.9.16") < 0 && meshcore_i18n_version_compare("0.10.0", "0.9.16") > 0);
    CHECK(meshcore_i18n_version_compare("0.9.16", "0.9.16") == 0 && meshcore_i18n_version_compare("", "0.9.1") < 0);
    CHECK(meshcore_i18n_version_compare(NULL, NULL) == 0);
    click(d.language[en]);
    CHECK(strcmp(p->language, "en") == 0 && meshcore_device_settings_snapshot(holder, &d));
    meshcore_lang_test_outdated(false);
    click(d.language[en]);
    CHECK(meshcore_device_settings_snapshot(holder, &d) && lv_obj_has_state(d.language_get[fr], LV_STATE_DISABLED));
    /* 1.0.9: the full set of Chinese characters, for the next start. */
    char font_path[400];
    snprintf(font_path, sizeof(font_path), "%s/core5/fonts/zh-common.font", card);
    CHECK(d.cjk_get != NULL && !lv_obj_is_hidden(d.cjk_get));
    if (!meshcore_storage_is_file(font_path)) {
        CHECK(find_text(d.cjk_get, "OBTENIR LES CARACTÈRES CHINOIS") && strstr(d.language_note, "3 000 plus courants"));
        click(d.cjk_get);
        wait_language(holder, &d, "Caractères chinois téléchargés : ");
        CHECK(meshcore_storage_is_file(font_path) && strstr(d.language_note, "Redémarre pour les utiliser."));
    }
    CHECK(meshcore_device_settings_snapshot(holder, &d) && lv_obj_has_state(d.cjk_get, LV_STATE_DISABLED) &&
          find_text(d.cjk_get, "CARACTÈRES CHINOIS TÉLÉCHARGÉS"));
}

static unsigned int palette_restarts; /* 1.0.7 */
static void palette_restart(void) { ++palette_restarts; }

static void test_display(bool compact)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_SCREEN));
    lv_obj_t *holder = part(MESHCORE_SETTINGS_DISPLAY);
    meshcore_device_settings_snapshot_t d;
    meshcore_device_snapshot_t dev;
    CHECK(meshcore_device_settings_snapshot(holder, &d));
    const meshcore_prefs_t *p = meshcore_device_prefs();

    /* Theme: the red night filter over everything. */
    CHECK(lv_obj_has_state(d.theme[0], LV_STATE_CHECKED) && !lv_obj_has_state(d.theme[1], LV_STATE_CHECKED));
    click(d.theme[1]);
    CHECK(p->theme == MESHCORE_THEME_NIGHT && meshcore_device_snapshot(&dev) && dev.night);
    CHECK(lv_obj_has_state(d.theme[1], LV_STATE_CHECKED) && !lv_obj_has_state(d.theme[0], LV_STATE_CHECKED));
    click(d.theme[0]);
    CHECK(p->theme == MESHCORE_THEME_VIOLET && meshcore_device_snapshot(&dev) && !dev.night);
    /* 0.9.44: on the Tab5, the flush turns the pixels red: the overlay stays
     * hidden and meshcore_device_night() says when to filter. */
    CHECK(!meshcore_device_night());
    meshcore_device_set_night_in_flush(true);
    click(d.theme[1]);
    CHECK(meshcore_device_night() && meshcore_device_snapshot(&dev) && !dev.night);
    click(d.theme[0]);
    CHECK(!meshcore_device_night());
    meshcore_device_set_night_in_flush(false);
    click(d.theme[1]);
    CHECK(!meshcore_device_night() && meshcore_device_snapshot(&dev) && dev.night);
    click(d.theme[0]);

    /* 1.0.12: automatic night vision, an option, OFF by default. HOURS
     * around now switches it on by itself; a change by hand holds until the
     * schedule's next turn. */
    CHECK(p->night_auto == MESHCORE_NIGHT_AUTO_OFF && lv_obj_has_state(d.night_auto[0], LV_STATE_CHECKED));
    {
        int64_t now = meshcore_device_now();
        CHECK(now > 0);
        time_t tt = (time_t)now;
        struct tm lt;
        CHECK(localtime_r(&tt, &lt) != NULL);
        unsigned int m = (unsigned int)(lt.tm_hour * 60 + lt.tm_min) / 30U * 30U;
        meshcore_prefs_t q = *p;
        q.night_auto = MESHCORE_NIGHT_AUTO_HOURS;
        q.night_from = m;
        q.night_to = (m + 60U) % 1440U;
        q.theme = MESHCORE_THEME_VIOLET;
        meshcore_device_set_prefs(&q);
        run(600);
        CHECK(p->theme == MESHCORE_THEME_NIGHT);
        CHECK(meshcore_device_settings_snapshot(holder, &d));
        CHECK(lv_obj_has_state(d.night_auto[1], LV_STATE_CHECKED) &&
              strstr(d.night_note, "toute seule") != NULL);
        click(d.theme[0]); /* by hand: off */
        run(25000);
        CHECK(p->theme == MESHCORE_THEME_VIOLET);
        click(d.night_to_less); /* new hours (now outside): worked out again, stays off */
        click(d.night_to_less);
        run(600);
        CHECK(p->night_to == m && p->theme == MESHCORE_THEME_VIOLET);
        click(d.night_auto[2]); /* SUN: no position in the tests, the hours */
        CHECK(p->night_auto == MESHCORE_NIGHT_AUTO_SUN && meshcore_device_settings_snapshot(holder, &d) &&
              strstr(d.night_note, "position") != NULL);
        click(d.night_auto[0]);
        q = *p;
        q.night_from = 21U * 60U;
        q.night_to = 7U * 60U;
        meshcore_device_set_prefs(&q);
        CHECK(p->night_auto == MESHCORE_NIGHT_AUTO_OFF);
    }

    /* 0.9.26, text size: NORMAL by default; LARGE waits for a restart (the
     * simulator cannot restart: no RESTART button, the note says when). */
    CHECK(lv_obj_has_state(d.text_size[0], LV_STATE_CHECKED) && !lv_obj_has_state(d.text_size[1], LV_STATE_CHECKED));
    CHECK(!p->text_large && lv_obj_is_hidden(d.text_restart) && strstr(d.text_note, "Grand") != NULL);
    click(d.text_size[1]);
    CHECK(p->text_large && meshcore_device_settings_snapshot(holder, &d));
    CHECK(lv_obj_has_state(d.text_size[1], LV_STATE_CHECKED) && !lv_obj_has_state(d.text_size[0], LV_STATE_CHECKED));
    CHECK(strstr(d.text_note, "prochain démarrage") != NULL && lv_obj_is_hidden(d.text_restart));
    CHECK(!meshcore_typography_large()); /* the fonts in use stay */
    click(d.text_size[0]);
    CHECK(!p->text_large && meshcore_device_settings_snapshot(holder, &d) && strstr(d.text_note, "Grand") != NULL);

    /* 1.0.7, palette: VIOLET by default; another waits for a restart (the
     * screens take their colours when built), night vision over any. */
    CHECK(p->palette == MESHCORE_PALETTE_VIOLET && lv_obj_has_state(d.palette[0], LV_STATE_CHECKED));
    CHECK(lv_obj_is_hidden(d.palette_restart) && strstr(lv_label_get_text(d.palette_note), "Ambre") != NULL);
    click(d.palette[MESHCORE_PALETTE_DAY]);
    CHECK(p->palette == MESHCORE_PALETTE_DAY && lv_obj_has_state(d.palette[MESHCORE_PALETTE_DAY], LV_STATE_CHECKED) &&
          !lv_obj_has_state(d.palette[0], LV_STATE_CHECKED));
    CHECK(meshcore_theme_used() == MESHCORE_PALETTE_VIOLET); /* the screens in use stay */
    CHECK(strstr(lv_label_get_text(d.palette_note), "prochain démarrage") != NULL && lv_obj_is_hidden(d.palette_restart));
    click(d.theme[1]);
    CHECK(p->theme == MESHCORE_THEME_NIGHT && p->palette == MESHCORE_PALETTE_DAY);
    click(d.theme[0]);
    CHECK(p->theme == MESHCORE_THEME_VIOLET && p->palette == MESHCORE_PALETTE_DAY);
    /* Where CORE5 can restart, RESTART is offered and restarts. */
    palette_restarts = 0;
    meshcore_device_set_restart_hook(palette_restart);
    click(d.palette[MESHCORE_PALETTE_AMBER]);
    CHECK(p->palette == MESHCORE_PALETTE_AMBER && !lv_obj_is_hidden(d.palette_restart));
    click(d.palette_restart);
    CHECK(palette_restarts == 1);
    meshcore_device_set_restart_hook(NULL);
    click(d.palette[MESHCORE_PALETTE_VIOLET]);
    CHECK(p->palette == MESHCORE_PALETTE_VIOLET && lv_obj_is_hidden(d.palette_restart));

    /* Backlight: without hardware, a black veil (none at 100 %). */
    slide(d.backlight, 10);
    CHECK(p->backlight == 10 && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.backlight_text, "10 %") == 0);
    CHECK(meshcore_device_snapshot(&dev) && dev.veil == 200);
    /* 1.1.4 (issue #8): down to 1 %, by 1 under 10, by 5 from 10. */
    slide(d.backlight, 1);
    CHECK(p->backlight == 1 && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.backlight_text, "1 %") == 0);
    CHECK(meshcore_device_snapshot(&dev) && dev.veil == 220);
    slide(d.backlight, 7);
    CHECK(p->backlight == 7 && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.backlight_text, "7 %") == 0);
    slide(d.backlight, 12);
    CHECK(p->backlight == 10);
    /* 1.1.5: − and +, by 1 under 10, by 5 above. */
    CHECK(d.backlight_less != NULL && d.backlight_more != NULL);
    click(d.backlight_less);
    CHECK(p->backlight == 9 && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.backlight_text, "9 %") == 0);
    click(d.backlight_more);
    click(d.backlight_more);
    CHECK(p->backlight == 15);
    for (int i = 0; i < 30; ++i)
        click(d.backlight_less);
    CHECK(p->backlight == 1); /* never below 1 % */
    slide(d.backlight, 55);
    CHECK(meshcore_device_snapshot(&dev) && dev.veil == 100);
    slide(d.backlight, 100);
    CHECK(meshcore_device_snapshot(&dev) && dev.veil == 0);
    /* With the hardware hook: no veil, the level goes to the hook; asleep: 0. */
    meshcore_device_set_backlight_hook(backlight_hook);
    slide(d.backlight, 40);
    CHECK(backlight_seen == 40 && meshcore_device_snapshot(&dev) && dev.veil == 0);
    /* Asleep: the screensaver at 10 %, then after screen_off_s the screen off. */
    meshcore_device_sleep_now();
    CHECK(backlight_seen == 10 && meshcore_device_snapshot(&dev) && dev.asleep && !dev.dark && shown(dev.sleep));
    CHECK(dev.saver != NULL && shown(dev.saver) && lv_obj_get_parent(dev.saver) == dev.sleep);
    check_saver(dev.saver);
    /* 1.0.9: B, the radar (its beam turns), and C, the watch board. */
    {
        meshcore_screensaver_snapshot_t ss;
        CHECK(meshcore_screensaver_snapshot(dev.saver, &ss) && ss.style == MESHCORE_SAVER_CLOCK);
        CHECK(!lv_obj_is_hidden(d.saver_style[0]) && lv_obj_has_state(d.saver_style[0], LV_STATE_CHECKED));
        click(d.saver_style[1]);
        CHECK(p->saver_style == MESHCORE_SAVER_RADAR && meshcore_screensaver_snapshot(dev.saver, &ss) &&
              ss.style == MESHCORE_SAVER_RADAR);
        uint16_t before = ss.sweep_degrees;
        run(2000);
        CHECK(meshcore_device_snapshot(&dev) && dev.asleep && dev.saver != NULL);
        CHECK(meshcore_screensaver_snapshot(dev.saver, &ss) && ss.sweep_degrees != before && ss.blips <= 12);
        CHECK(strncmp(ss.radar_info, ss.heard, strlen(ss.heard)) == 0);
        click(d.saver_style[2]);
        CHECK(p->saver_style == MESHCORE_SAVER_BOARD);
        run(1500);
        CHECK(meshcore_screensaver_snapshot(dev.saver, &ss) && ss.style == MESHCORE_SAVER_BOARD);
        before = ss.sweep_degrees;
        run(1000);
        CHECK(meshcore_screensaver_snapshot(dev.saver, &ss) && ss.sweep_degrees == before); /* the beam rests */
        CHECK(strcmp(ss.board[0][1], ss.unread) == 0 && strcmp(ss.board[1][1], ss.heard) == 0 &&
              strcmp(ss.board[3][1], ss.radio) == 0 && ss.board[2][1][0] != '\0' && ss.board[4][1][0] != '\0');
        CHECK(strcmp(ss.board[0][0], "MESSAGES") == 0 && strcmp(ss.board[4][0], "BATTERIE") == 0);
        click(d.saver_style[0]);
        CHECK(p->saver_style == MESHCORE_SAVER_CLOCK);
        /* 1.1.2: a new minute is counted once, the same minute again not. */
        CHECK(meshcore_device_saver_minutes() >= 1); /* the first time drawn */
        CHECK(meshcore_screensaver_refresh(dev.saver, NULL, true, 1798800000)); /* 14:40 UTC */
        CHECK(!meshcore_screensaver_refresh(dev.saver, NULL, true, 1798800030));
        CHECK(meshcore_screensaver_refresh(dev.saver, NULL, true, 1798800060));
        CHECK(!meshcore_screensaver_refresh(NULL, NULL, true, 1798800060));
    }
    CHECK(!lv_obj_is_clickable(dev.saver)); /* the touch goes to the sleep screen */
    lv_obj_send_event(dev.sleep, LV_EVENT_PRESSED, NULL); /* the touch only wakes */
    CHECK(backlight_seen == 40 && meshcore_device_snapshot(&dev) && !dev.asleep && !shown(dev.sleep) && dev.saver == NULL);
    {
        meshcore_prefs_t q = *meshcore_device_prefs();
        q.screen_off_s = 60;
        meshcore_device_set_prefs(&q);
        meshcore_device_sleep_now();
        run(59000);
        CHECK(backlight_seen == 10 && meshcore_device_snapshot(&dev) && dev.asleep && !dev.dark && dev.saver != NULL);
        run(1500);
        CHECK(backlight_seen == 0 && meshcore_device_snapshot(&dev) && dev.asleep && dev.dark && dev.saver == NULL &&
              shown(dev.sleep));
        lv_obj_send_event(dev.sleep, LV_EVENT_PRESSED, NULL);
        CHECK(backlight_seen == 40 && meshcore_device_snapshot(&dev) && !dev.asleep && !dev.dark);
        /* Without the screensaver: off at once, as before 0.8.2. */
        q.screensaver = false;
        meshcore_device_set_prefs(&q);
        meshcore_device_sleep_now();
        CHECK(backlight_seen == 0 && meshcore_device_snapshot(&dev) && dev.asleep && dev.dark && dev.saver == NULL);
        lv_obj_send_event(dev.sleep, LV_EVENT_PRESSED, NULL);
        CHECK(backlight_seen == 40 && meshcore_device_snapshot(&dev) && !dev.asleep);
        q.screensaver = true;
        q.screen_off_s = 600;
        meshcore_device_set_prefs(&q);
    }
    meshcore_device_set_backlight_hook(NULL);
    slide(d.backlight, 100);

    /* Keyboard letters, for every keyboard created from now on. */
    click(d.layout[0]); /* AZERTY, whatever RÉINITIALISER left (QWERTY since 0.9.9) */
    check_letters(MESHCORE_LAYOUT_AZERTY, compact);
    click(d.layout[1]);
    CHECK(p->layout == MESHCORE_LAYOUT_QWERTY);
    check_letters(MESHCORE_LAYOUT_QWERTY, compact);
    click(d.layout[2]);
    check_letters(MESHCORE_LAYOUT_QWERTZ, compact);
    click(d.layout[0]);
    check_letters(MESHCORE_LAYOUT_AZERTY, compact);

    /* Language (0.9.9): English built in, French and Spanish packs to get
     * from the repository; a choice applies after a restart. */
    test_language(holder);

    /* 12 / 24 hours in the status bar. */
    meshcore_device_status_t st;
    memset(&st, 0, sizeof(st));
    st.has_clock = true;
    st.hour = 21;
    st.minute = 27;
    char clock[MESHCORE_STATUSBAR_CLOCK_SIZE];
    if (!p->clock_24h) /* 12 h: the default since 0.9.9, back after RÉINITIALISER */
        flip(d.clock_24h);
    meshcore_statusbar_clock_text(&st, clock);
    CHECK(strcmp(clock, "21:27") == 0);
    flip(d.clock_24h);
    CHECK(!p->clock_24h);
    meshcore_statusbar_clock_text(&st, clock);
    CHECK(strcmp(clock, "9:27 PM") == 0);
    st.hour = 0;
    meshcore_statusbar_clock_text(&st, clock);
    CHECK(strcmp(clock, "12:27 AM") == 0);
    flip(d.clock_24h);
    meshcore_statusbar_clock_text(&st, clock);
    CHECK(p->clock_24h && strcmp(clock, "00:27") == 0);

    /* Time zone, automatic time, a time set by hand: on Date et heure. */
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_CLOCK));
    int first = time_seen.calls;
    meshcore_device_set_time_hook(time_hook);
    /* 1.0.8 (issue #8): the zone of the settings read at start reaches the
     * clock as soon as the hook is set, not at the next change. */
    CHECK(time_seen.calls == first + 1 && time_seen.hour < 0 && time_seen.automatic == p->time_auto &&
          strcmp(time_seen.zone, meshcore_prefs_timezone(p->timezone)->posix) == 0);
    unsigned int zone = p->timezone;
    char before[64];
    snprintf(before, sizeof(before), "%s", d.zone);
    /* 0.9.8: the zone follows the position by default; − and + wait. */
    CHECK(p->timezone_auto && lv_obj_has_state(d.tz_auto, LV_STATE_CHECKED));
    CHECK(lv_obj_has_state(d.zone_more, LV_STATE_DISABLED) && lv_obj_has_state(d.zone_less, LV_STATE_DISABLED));
    meshcore_device_position(51.5074, -0.1278); /* London */
    CHECK(p->timezone == 1 && strcmp(meshcore_prefs_timezone(p->timezone)->id, "Europe/London") == 0);
    meshcore_device_position(44.4985, 0.1660); /* Marmande */
    CHECK(p->timezone == zone);
    meshcore_device_position(60.1699, 24.9384); /* Helsinki: not covered, nothing changes */
    CHECK(p->timezone == zone);
    flip(d.tz_auto);
    CHECK(!p->timezone_auto && meshcore_device_settings_snapshot(holder, &d) &&
          !lv_obj_has_state(d.zone_more, LV_STATE_DISABLED));
    meshcore_device_position(51.5074, -0.1278); /* by hand now: the position changes nothing */
    CHECK(p->timezone == zone);
    click(d.zone_more);
    CHECK(p->timezone == zone + 1 && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.zone, before) != 0);
    CHECK(time_seen.automatic && strcmp(time_seen.zone, meshcore_prefs_timezone(p->timezone)->posix) == 0);
    click(d.zone_less);
    CHECK(p->timezone == zone && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.zone, before) == 0);
    CHECK(p->time_auto && !shown(d.hour_more));
    flip(d.time_auto);
    CHECK(!p->time_auto && shown(d.hour_more) && shown(d.set_time));
    /* 1.0.8 (issue #8): the time by hand, a new zone still reaches the clock. */
    if (!p->timezone_auto) {
        click(d.zone_more);
        CHECK(time_seen.hour < 0 && !time_seen.automatic && strcmp(time_seen.zone, meshcore_prefs_timezone(p->timezone)->posix) == 0);
        click(d.zone_less);
        CHECK(p->timezone == zone && strcmp(time_seen.zone, meshcore_prefs_timezone(zone)->posix) == 0);
    }
    click(d.hour_more);
    click(d.minute_less);
    CHECK(meshcore_device_settings_snapshot(holder, &d) && strcmp(d.time, "13:59") == 0);
    int calls = time_seen.calls;
    click(d.set_time);
    CHECK(time_seen.calls == calls + 1 && !time_seen.automatic && time_seen.hour == 13 && time_seen.minute == 59);
    flip(d.time_auto);
    CHECK(p->time_auto && !shown(d.hour_more) && time_seen.automatic);
    meshcore_device_set_time_hook(NULL);

    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_SCREEN));
    /* Sleep after 30 s, lock after 1 min of no touch. */
    CHECK(p->sleep_s == 0 && p->lock_s == 0 && lv_obj_has_state(d.sleep_less, LV_STATE_DISABLED));
    click(d.sleep_more);
    click(d.lock_more);
    CHECK(p->sleep_s == 30 && p->lock_s == 60);
    CHECK(meshcore_device_settings_snapshot(holder, &d) && strcmp(d.sleep, "30 s") == 0 && strcmp(d.lock, "1 min") == 0);
    lv_display_trigger_activity(NULL);
    run(20000);
    CHECK(meshcore_device_snapshot(&dev) && !dev.asleep && !dev.locked);
    run(11000);
    CHECK(meshcore_device_snapshot(&dev) && dev.asleep && !dev.locked);
    run(30500);
    CHECK(meshcore_device_snapshot(&dev) && dev.asleep && dev.locked);
    lv_obj_send_event(dev.sleep, LV_EVENT_PRESSED, NULL);
    CHECK(meshcore_device_snapshot(&dev) && !dev.asleep && dev.locked && shown(dev.lock));
    CHECK(find_text(dev.lock, "CORE5 • VERROUILLÉ") != NULL);
    /* One touch does not unlock; two within the moment do. */
    lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL);
    run(600);
    lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_device_snapshot(&dev) && dev.locked);
    run(200);
    lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_device_snapshot(&dev) && !dev.locked && !shown(dev.lock));
    click(d.sleep_less);
    click(d.lock_less);
    CHECK(p->sleep_s == 0 && p->lock_s == 0);
    lv_display_trigger_activity(NULL);
    run(90000); /* off: never asleep, never locked */
    CHECK(meshcore_device_snapshot(&dev) && !dev.asleep && !dev.locked);
    /* Screensaver switch and "Puis écran éteint après". */
    CHECK(meshcore_device_settings_snapshot(holder, &d) && strcmp(d.off, "10 min") == 0 && shown(d.off_more));
    CHECK(lv_obj_has_state(d.saver, LV_STATE_CHECKED));
    click(d.off_more);
    CHECK(p->screen_off_s == 1800 && meshcore_device_settings_snapshot(holder, &d) && strcmp(d.off, "30 min") == 0);
    click(d.off_less);
    click(d.off_less);
    CHECK(p->screen_off_s == 300);
    flip(d.saver);
    CHECK(!p->screensaver && !shown(d.off_more));
    flip(d.saver);
    CHECK(p->screensaver && shown(d.off_more));
    /* 0.9.42: the light animations, on by default; switched off, then on. */
    CHECK(d.animations != NULL && shown(d.animations) && lv_obj_has_state(d.animations, LV_STATE_CHECKED));
    CHECK(p->animations && meshcore_motion_light());
    flip(d.animations);
    CHECK(!p->animations && !meshcore_motion_light());
    flip(d.animations);
    CHECK(p->animations && meshcore_motion_light());

    /* Saved on the card, read back. */
    char path[256];
    snprintf(path, sizeof(path), "%s/core5/config/prefs.txt", card);
    click(d.theme[1]);
    CHECK(file_has(path, "theme=night"));
    meshcore_device_set_storage(card);
    CHECK(p->theme == MESHCORE_THEME_NIGHT);
    click(d.theme[0]);
    CHECK(file_has(path, "theme=violet"));
    click(d.palette[MESHCORE_PALETTE_GLACIER]); /* 1.0.7 */
    CHECK(file_has(path, "palette=glacier"));
    meshcore_device_set_storage(card);
    CHECK(p->palette == MESHCORE_PALETTE_GLACIER);
    click(d.palette[MESHCORE_PALETTE_VIOLET]);
    CHECK(file_has(path, "palette=violet"));
}

/* ---- Système: radio and contacts ---------------------------------------------------------- */

static void test_mesh(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_RADIO));
    lv_obj_t *mesh = part(MESHCORE_SETTINGS_MESH);
    meshcore_mesh_settings_snapshot_t m;
    meshcore_settings_update(settings);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strstr(m.radio, " MHz • ") != NULL && !m.editor_open);
    /* 0.9.26: the radio module's port. The simulator has none: it says what
     * the Tab5 takes. AUTOMATIC by default, kept in the preferences. */
    CHECK(m.link[0] != NULL && find_text(m.link[0], "AUTOMATIQUE") != NULL && lv_obj_has_state(m.link[0], LV_STATE_CHECKED));
    CHECK(strstr(m.link_status, "un compagnon MeshCore sur le port USB-A (firmware USB) ou en Bluetooth") != NULL);
    click(m.link[2]);
    CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_USB);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && lv_obj_has_state(m.link[2], LV_STATE_CHECKED) &&
          !lv_obj_has_state(m.link[0], LV_STATE_CHECKED));
    {
        meshcore_radio_link_status_t st = {.available = true, .port = MESHCORE_RADIO_PORT_NONE};
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strstr(m.link_status, "USB seulement : branche") != NULL);
        st.port = MESHCORE_RADIO_PORT_USB;
        st.usb_present = true;
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strstr(m.link_status, "Appareil USB trouvé") != NULL);
        st.ready = true;
        snprintf(st.device, sizeof(st.device), "Heltec T096");
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strcmp(m.link_status, "Connecté par USB : Heltec T096.") == 0);
        st.grove_also = true; /* 0.9.28: the C6L left on the Grove port */
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) &&
              strstr(m.link_status, "Deux radios branchées : Heltec T096, par USB, est utilisée") == m.link_status);
        st.grove_also = false;
        /* 0.9.31: a board that cannot work, said in the Options. */
        st.usb_problem = MESHCORE_USB_NO_COMPANION;
        snprintf(st.usb_ids, sizeof(st.usb_ids), "303a:1001");
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) &&
              strcmp(m.link_status, "La carte du port USB-A (303a:1001) ne répond pas en compagnon MeshCore : flashe-la "
                                    "avec le firmware compagnon USB (ni Bluetooth, ni répéteur), par exemple sur "
                                    "flasher.meshcore.io.") == 0);
        st.port = MESHCORE_RADIO_PORT_GROVE; /* AUTOMATIC: the Grove port meanwhile */
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) &&
              strstr(m.link_status, "par exemple sur flasher.meshcore.io. En attendant, la radio du port Grove est "
                                    "utilisée.") != NULL);
        st.ready = false; /* 0.9.35: no radio on the Grove port (no Unit C6L): nothing said about it */
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strstr(m.link_status, "Grove") == NULL);
        st.usb_problem = MESHCORE_USB_FINE; /* AUTOMATIC, nothing anywhere: what to plug in, USB first */
        st.usb_present = false;
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) &&
              strcmp(m.link_status, "Pas encore de radio MeshCore : branche un compagnon MeshCore avec son firmware USB "
                                    "sur le port USB-A, associe-en un en Bluetooth, ou branche un Unit C6L sur le port "
                                    "Grove.") == 0);
        st.mode = MESHCORE_RADIO_LINK_GROVE; /* Grove only: the Unit C6L */
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) &&
              strcmp(m.link_status, "Port Grove : pas encore de réponse. Branche-y un Unit C6L, avec son firmware "
                                    "MeshCore.") == 0);
        st.mode = MESHCORE_RADIO_LINK_AUTO;
        st.ready = true;
        st.port = MESHCORE_RADIO_PORT_USB;
        st.usb_problem = MESHCORE_USB_FINE;
        st.usb_ids[0] = '\0';
        st.port = MESHCORE_RADIO_PORT_GROVE;
        snprintf(st.device, sizeof(st.device), "M5Stack Unit C6L");
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strcmp(m.link_status, "Connecté sur le port Grove : M5Stack Unit C6L.") == 0);
        st.battery_mv = 3920; /* 0.9.40: the radio's battery after the line */
        meshcore_radio_link_publish(&st);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) &&
              strcmp(m.link_status, "Connecté sur le port Grove : M5Stack Unit C6L. Batterie de la radio : 3,92 V (environ 63 %).") == 0);
        meshcore_radio_link_publish(NULL);
    }
    click(m.link[0]);
    CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_AUTO);
    /* 0.9.36: Bluetooth companions. The panel shows in BLUETOOTH (and in
     * automatic once one is paired); SEARCH, a companion found, its PIN,
     * then CONNECT goes to the firmware; FORGET. */
    {
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && m.link[3] != NULL && find_text(m.link[3], "BLUETOOTH") != NULL);
        CHECK(!shown(m.ble));
        click(m.link[3]);
        CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_BLUETOOTH);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && shown(m.ble));
        meshcore_ble_panel_snapshot_t b;
        /* 0.9.37: nothing paired: the search is asked with the mode, and
         * waits for Bluetooth while it starts (the simulator has none). */
        meshcore_ble_request_t rq;
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_SCAN);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.waiting && lv_obj_has_state(b.search, LV_STATE_DISABLED) &&
              strstr(b.line, "la recherche commence dès") != NULL);
        meshcore_ble_status_t bs = {.starting = true};
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.waiting); /* still starting */
        bs = (meshcore_ble_status_t){.fail = MESHCORE_BLE_FAIL_NO_STACK}; /* the ESP32-C6 never answers */
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && !b.waiting && !lv_obj_has_state(b.search, LV_STATE_DISABLED) &&
              strstr(b.line, "ne répond pas") != NULL);
        bs = (meshcore_ble_status_t){.available = true, .state = MESHCORE_BLE_IDLE};
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && !lv_obj_has_state(b.search, LV_STATE_DISABLED) &&
              !shown(b.forget) && b.found[0] == NULL && b.others[0] == NULL);
        click(b.search);
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_SCAN && meshcore_ble_panel_snapshot(m.ble, &b) &&
              !b.waiting); /* ready: no waiting */
        /* A search that found nothing, then one with only other devices. */
        bs.searches = 1;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && strstr(b.line, "Aucun compagnon trouvé") != NULL &&
              strstr(b.line, "téléphone") != NULL);
        bs.others_count = 1;
        snprintf(bs.others[0].name, sizeof(bs.others[0].name), "Pierrot C6L");
        snprintf(bs.others[0].address, sizeof(bs.others[0].address), "01:02:03:04:05:06");
        bs.others[0].rssi = -50;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.others[0] != NULL && b.others[1] == NULL && shown(b.others[0]) &&
              find_text(b.others[0], "Pierrot C6L  -50 dBm") != NULL && strstr(b.line, "autres appareils") != NULL);
        click(b.others[0]); /* an other device: its PIN too, the firmware checks the service */
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.pin_shown && strstr(b.line, "Pierrot C6L") != NULL &&
              !shown(b.others[0]));
        for (const char *d = "123456"; *d != '\0'; ++d)
            click(meshcore_pinpad_key(b.pad, *d));
        click(meshcore_pinpad_key(b.pad, '>'));
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_CONNECT &&
              strcmp(rq.device.address, "01:02:03:04:05:06") == 0);
        /* 0.9.38: CANCEL during the connection or the pairing stops it. */
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.connecting && shown(b.cancel));
        bs.state = MESHCORE_BLE_PAIRING;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.connecting && shown(b.cancel));
        click(b.cancel);
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_CANCEL);
        bs.state = MESHCORE_BLE_IDLE;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && !b.connecting && !shown(b.cancel) &&
              strstr(b.line, "Appairage annulé") != NULL);
        bs.others_count = 0;
        bs.state = MESHCORE_BLE_SCANNING;
        bs.found_count = 2;
        snprintf(bs.found[0].name, sizeof(bs.found[0].name), "MeshCore-a1b2");
        snprintf(bs.found[0].address, sizeof(bs.found[0].address), "11:22:33:44:55:66");
        bs.found[0].type = 1;
        bs.found[0].rssi = -61;
        snprintf(bs.found[1].name, sizeof(bs.found[1].name), "MeshCore-T1000");
        snprintf(bs.found[1].address, sizeof(bs.found[1].address), "AA:BB:CC:DD:EE:FF");
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.found[0] != NULL && b.found[1] != NULL && b.found[2] == NULL &&
              find_text(b.found[0], "MeshCore-a1b2  -61 dBm") != NULL && lv_obj_has_state(b.found[0], LV_STATE_DISABLED));
        bs.state = MESHCORE_BLE_IDLE; /* search over: the list stays */
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.found[0] != NULL && !lv_obj_has_state(b.found[0], LV_STATE_DISABLED));
        click(b.found[0]);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.pin_shown && shown(b.pad) && strstr(b.line, "MeshCore-a1b2") != NULL &&
              strstr(b.line, "123456") != NULL);
        /* 0.9.38: six rings for a Bluetooth PIN; four digits are refused. */
        CHECK(meshcore_pinpad_rings(b.pad) == 6);
        for (const char *d = "1234"; *d != '\0'; ++d)
            click(meshcore_pinpad_key(b.pad, *d));
        click(meshcore_pinpad_key(b.pad, '>'));
        CHECK(!meshcore_ble_take_request(&rq) && strcmp(meshcore_pinpad_message(b.pad), "6 chiffres") == 0 &&
              meshcore_pinpad_length(b.pad) == 4 && meshcore_pinpad_rings(b.pad) == 6);
        /* 0.9.38: CANCEL closes the keypad (nothing sent: no connection yet). */
        CHECK(shown(b.cancel));
        click(b.cancel);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && !b.pin_shown && !shown(b.pad) && !shown(b.cancel) &&
              !meshcore_ble_take_request(&rq) && strstr(b.line, "Appairage annulé") != NULL);
        /* Another mode chosen while the PIN is asked: cancelled by itself. */
        click(b.found[0]);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.pin_shown);
        click(m.link[0]);
        run_quiet(600);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && !b.pin_shown && !shown(m.ble));
        click(m.link[3]);
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_SCAN); /* the search with the mode */
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.found[0] != NULL);
        click(b.found[0]);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.pin_shown && meshcore_pinpad_length(b.pad) == 0);
        for (const char *d = "123456"; *d != '\0'; ++d)
            click(meshcore_pinpad_key(b.pad, *d));
        click(meshcore_pinpad_key(b.pad, '>'));
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_CONNECT && rq.pin == 123456 &&
              strcmp(rq.device.address, "11:22:33:44:55:66") == 0 && rq.device.type == 1);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && !b.pin_shown && !shown(b.pad));
        /* Paired by the firmware: kept in the settings, shown, then forgotten. */
        meshcore_prefs_t pp = *meshcore_device_prefs();
        snprintf(pp.ble_address, sizeof(pp.ble_address), "11:22:33:44:55:66");
        snprintf(pp.ble_name, sizeof(pp.ble_name), "MeshCore-a1b2");
        pp.ble_type = 1;
        meshcore_device_set_prefs(&pp);
        bs.state = MESHCORE_BLE_READY;
        snprintf(bs.peer_name, sizeof(bs.peer_name), "MeshCore-a1b2");
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && strstr(b.line, "MeshCore-a1b2") == b.line &&
              strstr(b.line, "connecté") != NULL && shown(b.forget));
        bs.has_peer_rssi = true; /* 0.9.41: the signal */
        bs.peer_rssi = -95;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && strstr(b.line, "-95 dBm") != NULL && strstr(b.line, "rapproche") != NULL);
        bs.peer_rssi = -52;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && strstr(b.line, "-52 dBm") != NULL && strstr(b.line, "rapproche") == NULL);
        bs.has_peer_rssi = false;
        click(m.link[0]); /* automatic with a companion paired: the panel stays */
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && shown(m.ble));
        /* 0.9.40: another companion paired before: one touch uses it. */
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.known[0] == NULL);
        pp = *meshcore_device_prefs();
        snprintf(pp.ble_others[0].address, sizeof(pp.ble_others[0].address), "AA:BB:CC:DD:EE:01");
        snprintf(pp.ble_others[0].name, sizeof(pp.ble_others[0].name), "MeshCore-TDeck");
        meshcore_device_set_prefs(&pp);
        bs.state = MESHCORE_BLE_IDLE;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.known[0] != NULL && b.known[1] == NULL && shown(b.known[0]) &&
              find_text(b.known[0], "MeshCore-TDeck") != NULL);
        click(b.known[0]);
        CHECK(strcmp(meshcore_device_prefs()->ble_address, "AA:BB:CC:DD:EE:01") == 0 &&
              strcmp(meshcore_device_prefs()->ble_others[0].address, "11:22:33:44:55:66") == 0);
        meshcore_ble_panel_update(m.ble);
        CHECK(meshcore_ble_panel_snapshot(m.ble, &b) && b.known[0] != NULL && find_text(b.known[0], "MeshCore-a1b2") != NULL);
        /* FORGET: that one's keys go (named in the request), the other comes back. */
        click(b.forget);
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_FORGET &&
              strcmp(rq.device.address, "AA:BB:CC:DD:EE:01") == 0 &&
              strcmp(meshcore_device_prefs()->ble_address, "11:22:33:44:55:66") == 0);
        click(b.forget);
        CHECK(meshcore_ble_take_request(&rq) && rq.ask == MESHCORE_BLE_ASK_FORGET &&
              meshcore_device_prefs()->ble_address[0] == '\0');
        meshcore_ble_publish(NULL);
        /* 0.9.40: the radio in one touch (the RADIO chip of the home page). */
        {
            char chip[48];
            bool ready = true;
            meshcore_radio_sheet_chip_text(NULL, chip, sizeof(chip), &ready);
            CHECK(strcmp(chip, "RADIO") == 0 && !ready);
            meshcore_radio_link_status_t ls = {.available = true, .mode = MESHCORE_RADIO_LINK_BLUETOOTH,
                                               .port = MESHCORE_RADIO_PORT_BLE, .ready = true};
            meshcore_radio_sheet_chip_text(&ls, chip, sizeof(chip), &ready);
            CHECK(strcmp(chip, "RADIO · BLUETOOTH") == 0 && ready);
            ls.mode = MESHCORE_RADIO_LINK_AUTO;
            ls.port = MESHCORE_RADIO_PORT_USB;
            meshcore_radio_sheet_chip_text(&ls, chip, sizeof(chip), &ready);
            CHECK(strcmp(chip, "RADIO · AUTO · USB") == 0);
            ls.ready = false;
            meshcore_radio_sheet_chip_text(&ls, chip, sizeof(chip), &ready);
            CHECK(strcmp(chip, "RADIO · AUTO") == 0 && !ready);
            CHECK(meshcore_radio_sheet_current() == NULL && meshcore_radio_sheet_open(false) != NULL);
            CHECK(meshcore_radio_sheet_open(false) == NULL); /* one at a time */
            meshcore_radio_sheet_snapshot_t rs;
            meshcore_ble_request_t sr;
            while (meshcore_ble_take_request(&sr)) {
            }
            CHECK(meshcore_radio_sheet_snapshot(&rs) && !shown(rs.ble) && rs.line[0] != '\0' &&
                  lv_obj_has_state(rs.modes[meshcore_device_prefs()->radio_link], LV_STATE_CHECKED));
            click(rs.modes[MESHCORE_RADIO_LINK_BLUETOOTH]);
            CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_BLUETOOTH &&
                  meshcore_radio_sheet_snapshot(&rs) && shown(rs.ble) &&
                  lv_obj_has_state(rs.modes[MESHCORE_RADIO_LINK_BLUETOOTH], LV_STATE_CHECKED));
            CHECK(meshcore_ble_take_request(&sr) && sr.ask == MESHCORE_BLE_ASK_SCAN); /* nothing paired: the search */
            click(rs.modes[MESHCORE_RADIO_LINK_AUTO]);
            CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_AUTO && meshcore_radio_sheet_snapshot(&rs) &&
                  !shown(rs.ble));
            click(rs.close);
            run_quiet(100);
            CHECK(meshcore_radio_sheet_current() == NULL);
        }
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && !shown(m.ble));
        CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_AUTO);
    }
    const meshcore_radio_config_t *r = meshcore_model_radio(&model);
    CHECK(r != NULL);
    meshcore_radio_config_t was = *r;

    /* MODIFIER: MeshCore's presets, the one in use marked; ANNULER: nothing sent. */
    click(m.edit);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && m.editor_open && meshcore_overlay_count() == 1);
    CHECK(m.preset_count == meshcore_radio_preset_count() && m.preset_count >= 20);
    for (size_t i = 0; i < m.preset_count; ++i)
        CHECK(m.presets[i] != NULL && lv_obj_is_clickable(m.presets[i]));
    CHECK(m.choice == meshcore_radio_preset_find(&was));
    CHECK(m.choice < 0 || lv_obj_has_state(m.presets[m.choice], LV_STATE_CHECKED));
    CHECK(lv_obj_is_hidden(m.current) == (m.choice >= 0)); /* own settings named when no preset has them */
    CHECK(find_text(m.editor, "EU/UK (Narrow)") && find_text(m.editor, "869,618 MHz • 62,5 kHz • SF8 • CR 4/8"));
    click(m.presets[0]);
    click(m.cancel);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && !m.editor_open && meshcore_overlay_count() == 0);
    CHECK(meshcore_model_radio(&model)->frequency_hz == was.frequency_hz);

    /* A preset (Portugal 868: 869,618 / 62,5 / SF7 / CR 4/6) and a lower power:
     * APPLIQUER asks CONFIRMER first. */
    size_t pt = 0;
    while (pt < m.preset_count && strcmp(meshcore_radio_preset(pt)->name, "Portugal 868") != 0)
        ++pt;
    CHECK(pt < m.preset_count);
    click(m.edit);
    click(m.presets[pt]);
    click(m.power_less);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && m.choice == (int)pt);
    CHECK(strncmp(m.edited, "869,618|62,5|SF7|4/6|", 21) == 0);
    CHECK(lv_obj_has_state(m.presets[pt], LV_STATE_CHECKED) && !lv_obj_has_state(m.presets[0], LV_STATE_CHECKED));
    CHECK(lv_obj_is_hidden(m.current));
    click(m.apply);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && !m.waiting && find_text(m.apply, "CONFIRMER") != NULL);
    /* The moment passes: back to APPLIQUER, nothing sent. */
    run(4500);
    meshcore_settings_update(settings);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && m.editor_open && !m.waiting);
    click(m.presets[pt]); /* any change refreshes the button */
    CHECK(find_text(m.apply, "APPLIQUER") != NULL);
    click(m.apply);
    click(m.apply);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && m.waiting && lv_obj_has_state(m.apply, LV_STATE_DISABLED));
    run(MESHCORE_SIM_RADIO_MS + 200);
    meshcore_settings_update(settings);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && !m.editor_open && !m.waiting);
    CHECK(strcmp(m.radio_status, "Réglages radio appliqués par le module.") == 0);
    r = meshcore_model_radio(&model);
    CHECK(r->frequency_hz == 869618000U && r->bandwidth_hz == 62500U && r->spreading_factor == 7 && r->coding_rate == 6);
    CHECK(strstr(m.radio, "869,618 MHz • 62,5 kHz • SF7 • CR 4/6") == m.radio);

    /* Reopened: Portugal 868 marked. Another preset, then Escape. */
    click(m.edit);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && m.choice == (int)pt);
    click(m.presets[0]);
    /* Escape: changed, so asked first; discarding closes. */
    meshcore_overlay_request_close(meshcore_overlay_top());
    lv_obj_t *keep = NULL, *discard = NULL;
    CHECK(meshcore_overlay_confirmation(&keep, &discard) != NULL && discard != NULL);
    click(discard);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && !m.editor_open && meshcore_overlay_count() == 0);

    /* Back to the settings it had, for the other tests. */
    CHECK(meshcore_model_request_radio(&model, &was));
    run(MESHCORE_SIM_RADIO_MS + 200);

    /* Auto-add: TOUS / CHOISIS (types) / AUCUN, hops, overwrite. */
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_CONTACTS)); /* its own page since 0.7.0 */
    click(m.mode[2]);
    const meshcore_autoadd_t *a = meshcore_model_autoadd(&model);
    CHECK(a->manual && (a->config & MESHCORE_AUTOADD_ALL_TYPES) == 0);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && lv_obj_has_state(m.mode[2], LV_STATE_CHECKED) && !shown(m.types[0]));
    click(m.mode[1]);
    CHECK(a->manual && (a->config & MESHCORE_AUTOADD_ALL_TYPES) == MESHCORE_AUTOADD_ALL_TYPES && shown(m.types[0]));
    click(m.types[1]);
    CHECK((a->config & MESHCORE_AUTOADD_REPEATER) == 0 && (a->config & MESHCORE_AUTOADD_CHAT) != 0);
    CHECK(!lv_obj_has_state(m.types[1], LV_STATE_CHECKED) && lv_obj_has_state(m.types[0], LV_STATE_CHECKED));
    click(m.mode[0]);
    CHECK(!a->manual && !shown(m.types[0]));
    CHECK(a->max_hops == 0 && meshcore_mesh_settings_snapshot(mesh, &m) && strcmp(m.hops, "sans limite") == 0);
    CHECK(lv_obj_has_state(m.hops_less, LV_STATE_DISABLED));
    click(m.hops_more);
    click(m.hops_more);
    CHECK(a->max_hops == 2 && meshcore_mesh_settings_snapshot(mesh, &m) && strcmp(m.hops, "2") == 0);
    click(m.hops_less);
    click(m.hops_less);
    CHECK(a->max_hops == 0);
    bool overwrite = (a->config & MESHCORE_AUTOADD_OVERWRITE_OLDEST) != 0;
    flip(m.overwrite);
    CHECK(((a->config & MESHCORE_AUTOADD_OVERWRITE_OLDEST) != 0) == !overwrite);
    flip(m.overwrite);

    /* Purge of inactive contacts: the delay chosen, CONFIRMER, then the radio. */
    for (unsigned int i = 0; i < 3; ++i) {
        click(m.age[i]);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && lv_obj_has_state(m.age[i], LV_STATE_CHECKED));
        CHECK(strstr(m.purge_count, "depuis ce délai") != NULL);
    }
    click(m.age[0]); /* 7 days */
    const uint32_t week = 7U * 24U * 3600U * 1000U;
    uint32_t model_now = 0;
    CHECK(meshcore_model_now(&model, &model_now));
    CHECK(meshcore_model_purge_count(&model, week, model_now) == 0); /* everyone was just heard */
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && lv_obj_has_state(m.purge, LV_STATE_DISABLED));
    CHECK(strncmp(m.purge_count, "Aucun contact inactif", 21) == 0);
    /* Eight days later (the model's clock only: no one was heard meanwhile). */
    model_now += 8U * 24U * 3600U * 1000U;
    CHECK(meshcore_model_set_time(&model, model_now));
    meshcore_settings_update(settings);
    size_t count = meshcore_model_purge_count(&model, week, model_now), nodes = meshcore_model_node_count(&model);
    CHECK(count > 0 && count <= nodes);
    CHECK(meshcore_mesh_settings_snapshot(mesh, &m));
    {
        CHECK(strstr(m.purge_count, " sans conversation.") != NULL);
        click(m.purge);
        CHECK(find_text(m.purge, "CONFIRMER") != NULL);
        click(m.purge);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strncmp(m.purge_status, "Suppression en cours", 20) == 0);
        run(MESHCORE_SIM_PURGE_MS + 300);
        meshcore_settings_update(settings);
        CHECK(meshcore_mesh_settings_snapshot(mesh, &m) && strcmp(m.purge_status, "Contacts inactifs supprimés du module radio.") == 0);
        CHECK(meshcore_model_node_count(&model) <= nodes - count + 2); /* a few may be heard again meanwhile */
    }
}

/* ---- Système: Bluetooth -------------------------------------------------------------------- */

static void test_bluetooth(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_NETWORK));
    lv_obj_t *holder = part(MESHCORE_SETTINGS_BLUETOOTH);
    /* 0.7.0: hidden in Options until the Tab5 has a Bluetooth driver; its
     * logic is still checked here, shown for the test. */
    CHECK(lv_obj_is_hidden(holder));
    lv_obj_set_hidden(holder, false);
    into_view(holder);
    meshcore_device_settings_snapshot_t b;
    meshcore_bt_t *bt = meshcore_device_bt();
    CHECK(meshcore_device_settings_snapshot(holder, &b));
    if (meshcore_device_prefs()->bluetooth)
        flip(b.bt);
    CHECK(meshcore_device_settings_snapshot(holder, &b) && strcmp(b.bt_status, "Bluetooth désactivé.") == 0);
    CHECK(lv_obj_has_state(b.bt_scan, LV_STATE_DISABLED) && b.bt_found_rows == 0);
    CHECK(find_text(holder, "APPAIRÉS") && !shown(find_text(holder, "APPAIRÉS")) && !shown(find_text(holder, "À PROXIMITÉ")));
    flip(b.bt);
    CHECK(meshcore_device_prefs()->bluetooth && bt->enabled && !lv_obj_has_state(b.bt_scan, LV_STATE_DISABLED));
    click(b.bt_scan);
    CHECK(bt->scanning && lv_obj_has_state(b.bt_scan, LV_STATE_DISABLED));
    run(MESHCORE_BT_SCAN_MS + 600);
    into_view(holder);
    run(400); /* the holder's timer */
    CHECK(!bt->scanning && meshcore_device_settings_snapshot(holder, &b) && b.bt_found_rows >= 3);
    CHECK(b.bt_found_rows == bt->found_count);
    int keyboard = -1;
    for (unsigned int i = 0; i < b.bt_found_rows; ++i) {
        bool other = bt->found[i].kind == MESHCORE_BT_OTHER;
        CHECK(lv_obj_has_state(b.bt_pair[i], LV_STATE_DISABLED) == other); /* a speaker cannot be paired */
        if (bt->found[i].kind == MESHCORE_BT_KEYBOARD && keyboard < 0)
            keyboard = (int)i;
    }
    CHECK(keyboard >= 0);
    click(b.bt_pair[keyboard]);
    CHECK(meshcore_device_settings_snapshot(holder, &b));
    for (unsigned int i = 0; i < b.bt_found_rows; ++i) /* one pairing at a time */
        CHECK(lv_obj_has_state(b.bt_pair[i], LV_STATE_DISABLED));
    run(MESHCORE_BT_PAIR_MS + 600);
    CHECK(meshcore_device_settings_snapshot(holder, &b) && b.bt_paired_rows == 1);
    CHECK(meshcore_bt_connected(bt, MESHCORE_BT_KEYBOARD) == 1);
    CHECK(strstr(lv_label_get_text(b.bt_paired[0]), "connecté") != NULL);
    CHECK(shown(find_text(holder, "APPAIRÉS")) && shown(find_text(holder, "À PROXIMITÉ")));
    /* Off: disconnected, still paired; on again: it comes back. */
    flip(b.bt);
    CHECK(meshcore_bt_connected(bt, MESHCORE_BT_KEYBOARD) == 0 && bt->paired_count == 1);
    flip(b.bt);
    run(6000);
    CHECK(meshcore_bt_connected(bt, MESHCORE_BT_KEYBOARD) == 1);
    CHECK(meshcore_device_settings_snapshot(holder, &b) && b.bt_paired_rows == 1);
    click(b.bt_forget[0]);
    CHECK(bt->paired_count == 0 && meshcore_device_settings_snapshot(holder, &b) && b.bt_paired_rows == 0);
    flip(b.bt);
    CHECK(!bt->enabled && meshcore_device_settings_snapshot(holder, &b) && b.bt_found_rows == 0);
    lv_obj_set_hidden(holder, true); /* as Options keeps it */
}

/* ---- Système: tools ------------------------------------------------------------------------ */

static meshcore_card_secrets_t secrets_fake;
static unsigned int recovered;
static bool secrets_describe(meshcore_card_secrets_t *out)
{
    *out = secrets_fake;
    return secrets_fake.card;
}
static bool secrets_recover(meshcore_card_secrets_t *out)
{
    ++recovered;
    return secrets_describe(out);
}

static void h_internal_check(lv_obj_t *holder, meshcore_device_settings_snapshot_t *t)
{
    CHECK(meshcore_device_storage_internal());
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, t));
    CHECK(strstr(t->card_status, "Dans la mémoire de la Tab5 (pas de microSD) : ") == t->card_status);
    /* 0.9.51: logs in the Tab5's memory too, rotating (the 3 latest), and
     * they and the backups can go over USB. */
    CHECK(!lv_obj_has_state(t->logs, LV_STATE_DISABLED) && !lv_obj_has_state(t->export_backup, LV_STATE_DISABLED));
    CHECK(!lv_obj_has_state(t->logs_usb, LV_STATE_DISABLED) && t->backup_usb != NULL);
    char dir[300], path[340];
    snprintf(dir, sizeof(dir), "%s/core5/logs", meshcore_device_storage());
    CHECK(!meshcore_storage_is_dir(dir) || meshcore_storage_remove_tree(dir));
    for (int i = 0; i < 4; ++i) {
        click(t->logs);
        CHECK(meshcore_device_settings_snapshot(holder, t) && strstr(t->logs_status, "Journal écrit : core5-log-") == t->logs_status);
    }
    for (int i = 1; i <= 4; ++i) {
        snprintf(path, sizeof(path), "%s/core5-log-%03d.txt", dir, i);
        CHECK(meshcore_storage_is_file(path) == (i >= 2));
    }
    CHECK(meshcore_storage_remove_tree(dir));
}

/* 1.1.7: TEST THE BACKLIGHT (Options › Diagnostic): the reference at
 * 100 %, then 1 % at 200 Hz, 1 kHz, 5 kHz and 20 kHz, then the usual
 * frequency and the settings' level again; a touch on the sheet stops it. */
static unsigned int light_hz[16], light_pct[16], light_calls;
static bool light_test_hook(unsigned int hz, unsigned int percent)
{
    if (light_calls < 16U) {
        light_hz[light_calls] = hz;
        light_pct[light_calls] = percent;
    }
    ++light_calls;
    return true;
}

static void test_backlight_test(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_DIAGNOSTIC)); /* with the logs */
    lv_obj_t *holder = part(MESHCORE_SETTINGS_TOOLS);
    meshcore_device_set_backlight_test_hook(light_test_hook);
    light_calls = 0;
    meshcore_device_settings_snapshot_t t;
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.light_test != NULL && t.light_sheet == NULL);
    click(t.light_test);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.light_sheet != NULL);
    CHECK(strcmp(t.light_big, "5 kHz · 100 %") == 0);
    CHECK(light_calls == 1U && light_hz[0] == 5000U && light_pct[0] == 100U);
    run_quiet(3100);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strcmp(t.light_big, "200 Hz · 1 %") == 0);
    CHECK(light_calls == 2U && light_hz[1] == 200U && light_pct[1] == 1U);
    run_quiet(6000);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strcmp(t.light_big, "1 kHz · 1 %") == 0);
    run_quiet(12000);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strcmp(t.light_big, "20 kHz · 1 %") == 0);
    CHECK(light_calls == 5U && light_hz[3] == 5000U && light_pct[3] == 1U && light_hz[4] == 20000U);
    run_quiet(6000);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.light_sheet == NULL && t.light_status[0] != '\0');
    CHECK(light_calls == 6U && light_hz[5] == MESHCORE_BACKLIGHT_NORMAL_HZ);
    CHECK(light_pct[5] == meshcore_device_prefs()->backlight);
    /* A touch stops it, the usual backlight back at once. */
    char over[200];
    snprintf(over, sizeof(over), "%s", t.light_status);
    click(t.light_test);
    run_quiet(3100);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.light_sheet != NULL);
    click(t.light_sheet);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.light_sheet == NULL && strcmp(t.light_status, over) != 0);
    CHECK(light_calls == 9U && light_hz[8] == MESHCORE_BACKLIGHT_NORMAL_HZ);
    run_quiet(30000); /* nothing runs on */
    CHECK(light_calls == 9U);
    meshcore_device_set_backlight_test_hook(NULL);
}

static void test_tools(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_STORAGE));
    lv_obj_t *holder = part(MESHCORE_SETTINGS_TOOLS);
    meshcore_device_settings_snapshot_t t;
    char path[256];
    snprintf(path, sizeof(path), "%s/core5/backup", card); /* left by the other screen size */
    CHECK(!meshcore_storage_is_dir(path) || meshcore_storage_remove_tree(path));
    snprintf(path, sizeof(path), "%s/core5/logs", card);
    CHECK(!meshcore_storage_is_dir(path) || meshcore_storage_remove_tree(path));
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strstr(t.info, "CORE5 " MESHCORE_CORE5_VERSION) == t.info);
    CHECK(!lv_obj_has_state(t.export_backup, LV_STATE_DISABLED) && lv_obj_has_state(t.restore, LV_STATE_DISABLED));
    meshcore_prefs_t p = *meshcore_device_prefs();

    /* EXPORTER: core5/backup/core5-backup-001.txt, no secret in it. */
    p.backlight = 70;
    meshcore_device_set_prefs(&p);
    meshcore_logbook_add("test", "key=6dc7fb95a3b246cfa0f3bcef5ce9ed9a apikey=6dc7fb95a3b246cfa0f3bcef5ce9ed9a");
    click(t.export_backup);
    snprintf(path, sizeof(path), "%s/core5/backup/core5-backup-001.txt", card);
    CHECK(meshcore_device_settings_snapshot(holder, &t) &&
          strcmp(t.backup_status, "Sauvegarde écrite : core5-backup-001.txt") == 0);
    CHECK(file_has(path, "# CORE5 sauvegarde v1") && file_has(path, "backlight=70") && !file_has(path, SECRET));
    CHECK(!lv_obj_has_state(t.restore, LV_STATE_DISABLED));

    /* RESTAURER asks CONFIRMER, then brings the settings back. */
    p.backlight = 20;
    meshcore_device_set_prefs(&p);
    click(t.restore);
    CHECK(find_text(t.restore, "CONFIRMER") != NULL && meshcore_device_prefs()->backlight == 20);
    click(t.restore);
    CHECK(meshcore_device_prefs()->backlight == 70 && meshcore_device_settings_snapshot(holder, &t));
    CHECK(strncmp(t.backup_status, "Restaurée depuis core5-backup-001.txt", 37) == 0);
    CHECK(find_text(t.restore, "RESTAURER") != NULL);
    /* A second export does not overwrite the first. */
    click(t.export_backup);
    snprintf(path, sizeof(path), "%s/core5/backup/core5-backup-002.txt", card);
    CHECK(meshcore_storage_is_file(path));
    /* 0.9.51: the backups over USB, for a Tab5 without a card. */
    CHECK(t.backup_usb != NULL && find_text(t.backup_usb, "ENVOYER PAR USB") != NULL);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && !lv_obj_has_state(t.backup_usb, LV_STATE_DISABLED));
    click(t.backup_usb);
    for (int i = 0; i < 100 && meshcore_device_settings_snapshot(holder, &t) && strstr(t.backup_status, "envoyée") == NULL; ++i) {
        run(1000);
        usleep(2000);
    }
    CHECK(strstr(t.backup_status, "2 sauvegarde(s) envoyée(s) par USB") != NULL);
    CHECK(meshcore_storage_is_file(path)); /* never erased by a send */

    /* Logs: keys wiped from every line. */
    click(t.logs);
    snprintf(path, sizeof(path), "%s/core5/logs/core5-log-001.txt", card);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strncmp(t.logs_status, "Journal écrit : core5-log-001.txt", 33) == 0);
    CHECK(file_has(path, "# CORE5 log " MESHCORE_CORE5_VERSION) && file_has(path, "key=") && !file_has(path, SECRET));
    /* 0.9.22: ENVOYER PAR USB sends them on the serial link, in a thread. */
    CHECK(t.logs_usb != NULL && find_text(t.logs_usb, "ENVOYER PAR USB") != NULL);
    /* 0.9.26: the report page as a QR code, its address and the way to go. */
    CHECK(t.report_qr != NULL && lv_obj_check_type(t.report_qr, &lv_qrcode_class) && !lv_obj_is_hidden(t.report_qr));
    CHECK(lv_obj_get_width(t.report_qr) >= 96);
    lv_obj_t *report = lv_obj_get_parent(t.report_qr);
    CHECK(find_text(report, "Signaler un problème") != NULL && find_text(report, MESHCORE_CORE5_REPORT_URL) != NULL);
    lv_obj_t *how = lv_obj_get_child(lv_obj_get_child(report, 1), 1);
    CHECK(how != NULL && lv_obj_check_type(how, &lv_label_class) && strstr(lv_label_get_text(how), "Chrome, Edge ou Opera") != NULL);
    CHECK(strstr(lv_label_get_text(how), "CONNECTER") != NULL);
    CHECK(t.logs_erase != NULL && lv_obj_is_hidden(lv_obj_get_parent(t.logs_erase))); /* nothing sent yet */
    click(t.logs_usb);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strstr(t.logs_status, "core5_log.py --sd") != NULL &&
          lv_obj_has_state(t.logs_usb, LV_STATE_DISABLED));
    for (int i = 0; i < 100 && meshcore_device_settings_snapshot(holder, &t) && strstr(t.logs_status, "envoyé") == NULL; ++i) {
        run(1000);
        usleep(2000);
    }
    CHECK(strstr(t.logs_status, "1 fichier(s) de journal envoyé(s) par USB.") != NULL && !lv_obj_has_state(t.logs_usb, LV_STATE_DISABLED));
    /* 0.9.24: then EFFACER LES JOURNAUX ENVOYÉS, after CONFIRMER; once. */
    meshcore_settings_update(settings);
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.logs_erase != NULL && !lv_obj_is_hidden(lv_obj_get_parent(t.logs_erase)) &&
          find_text(t.logs_erase, "EFFACER LES JOURNAUX ENVOYÉS") != NULL);
    click(t.logs_erase);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && find_text(t.logs_erase, "CONFIRMER") != NULL &&
          strstr(t.logs_status, "core5_log.py dit combien") != NULL && meshcore_storage_is_file(path));
    click(t.logs_erase);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strstr(t.logs_status, "1 fichier(s) envoyé(s) effacé(s) de la microSD.") != NULL);
    CHECK(!meshcore_storage_is_file(path) && lv_obj_is_hidden(lv_obj_get_parent(t.logs_erase)));

    /* RÉINITIALISER asks CONFIRMER; the moment passes, nothing happens. */
    click(t.reset);
    CHECK(find_text(t.reset, "CONFIRMER") != NULL);
    run(4500);
    meshcore_settings_update(settings); /* (its timer only refreshes it on screen) */
    CHECK(find_text(t.reset, "RÉINITIALISER LES RÉGLAGES") != NULL && meshcore_device_prefs()->backlight == 70);
    click(t.reset); /* too late: asked again, not reset */
    CHECK(find_text(t.reset, "CONFIRMER") != NULL && meshcore_device_prefs()->backlight == 70);
    click(t.reset);
    meshcore_prefs_t defaults;
    meshcore_prefs_defaults(&defaults);
    CHECK(memcmp(meshcore_device_prefs(), &defaults, sizeof(defaults)) == 0);

    /* No card: nothing to write to. */
    meshcore_device_set_storage(NULL);
    meshcore_settings_update(settings);
    CHECK(lv_obj_has_state(t.export_backup, LV_STATE_DISABLED) && lv_obj_has_state(t.logs, LV_STATE_DISABLED) &&
          lv_obj_has_state(t.restore, LV_STATE_DISABLED));
    meshcore_device_set_storage(card);
    meshcore_settings_update(settings);
    CHECK(!lv_obj_has_state(t.export_backup, LV_STATE_DISABLED));

    /* 0.6.7: Données de la microSD. Simulator: nothing, RÉCUPÉRER off. */
    meshcore_device_set_card_secrets_hooks(NULL, NULL);
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && t.card_recover != NULL);
    CHECK(strstr(t.card_status, "Simulateur") != NULL && lv_obj_has_state(t.card_recover, LV_STATE_DISABLED));
    /* The Tab5: what the card holds, then RÉCUPÉRER reads it again. */
    secrets_fake = (meshcore_card_secrets_t){.card = true, .keys = 1, .keys_readable = true, .wifi_known = true,
                                             .wifi_networks = 2, .wifi_readable = true};
    recovered = 0;
    meshcore_device_set_card_secrets_hooks(secrets_describe, secrets_recover);
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && !lv_obj_has_state(t.card_recover, LV_STATE_DISABLED));
    CHECK(strcmp(t.card_status, "Sur la microSD : 1 clé API, 2 points d’accès Wi-Fi.") == 0);
    secrets_fake.keys = 2;
    click(t.card_recover);
    CHECK(recovered == 1 && meshcore_device_settings_snapshot(holder, &t));
    CHECK(strcmp(t.card_status, "Sur la microSD : 2 clés API, 2 points d’accès Wi-Fi. Relu à l’instant.") == 0);
    /* Another Tab5's files, the Wi-Fi not started yet. */
    secrets_fake.keys_readable = false;
    secrets_fake.wifi_known = false;
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strstr(t.card_status, "clés API illisibles") != NULL &&
          strstr(t.card_status, "Wi-Fi pas encore démarré") != NULL);
    /* The card pulled out while running, then put back (0.9.12): the page
     * reads it again at once, the settings are written back on its return. */
    char moved[sizeof(card) + 8];
    snprintf(moved, sizeof(moved), "%s.out", card);
    CHECK(rename(card, moved) == 0);
    unsigned int generation = meshcore_device_card_generation();
    meshcore_device_card_changed(false);
    CHECK(meshcore_device_card_generation() == generation + 1);
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && lv_obj_has_state(t.export_backup, LV_STATE_DISABLED) &&
          lv_obj_has_state(t.restore, LV_STATE_DISABLED));
    CHECK(rename(moved, card) == 0);
    char prefs_file[300];
    snprintf(prefs_file, sizeof(prefs_file), "%s/core5/config/prefs.txt", card);
    (void)remove(prefs_file); /* written again on the return */
    meshcore_device_card_changed(true);
    CHECK(meshcore_storage_is_file(prefs_file));
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && !lv_obj_has_state(t.export_backup, LV_STATE_DISABLED));
    /* The Tab5's own store, no card (0.9.11): said so; logs there too (0.9.51). */
    secrets_fake.keys_readable = true;
    secrets_fake.wifi_known = true;
    meshcore_device_set_storage_internal(true);
    h_internal_check(holder, &t);
    meshcore_device_set_storage_internal(false);
    /* No card: nothing to read again. */
    secrets_fake.card = false;
    meshcore_settings_update(settings);
    CHECK(meshcore_device_settings_snapshot(holder, &t) && strstr(t.card_status, "Ni microSD") == t.card_status &&
          lv_obj_has_state(t.card_recover, LV_STATE_DISABLED));
    meshcore_device_set_card_secrets_hooks(NULL, NULL);
}

/* ---- Système: the GPS module ------------------------------------------------------------- */

static int64_t gps_time;
static void gps_time_hook(int64_t epoch) { gps_time = epoch; }

static void feed(const char *body)
{
    unsigned int sum = 0;
    for (const char *c = body; *c; ++c)
        sum ^= (unsigned char)*c;
    char line[160];
    snprintf(line, sizeof(line), "$%s*%02X\r\n", body, sum);
    meshcore_gps_feed((const uint8_t *)line, strlen(line), lv_tick_get());
}

static void test_gps(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_POSITION));
    lv_obj_t *section = meshcore_settings_map(settings);
    meshcore_map_settings_snapshot_t ms;
    meshcore_map_position_t pos;
    meshcore_gps_reset();
    meshcore_gps_link_set_hint("Câblage : Tab5 RX = G7, TX = G6, 115 200 bauds.");
    meshcore_gps_link_set_time_hook(gps_time_hook);
    CHECK(meshcore_gps_link_start() && meshcore_gps_link_start());
    run(600);
    meshcore_settings_update(settings);
    /* No module: said, with the wiring. */
    CHECK(meshcore_map_settings_snapshot(section, &ms) && strstr(ms.gps_note, "aucun module GPS ne répond") != NULL);
    CHECK(strstr(ms.gps_note, "G7") != NULL);
    /* The module talks, no fix yet. */
    feed("GNGGA,214510.00,,,,,0,02,,,,,,,");
    run(600);
    meshcore_settings_update(settings);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && strstr(ms.gps_note, "cherche les satellites") != NULL);
    CHECK(strcmp(ms.gps_sats, "Satellites connectés : 0") == 0); /* always a count (0.8.1) */
    /* Approximate position from the Internet address (0.9.2): on by
     * default, said what it is for; off, said too. */
    CHECK(ms.ip != NULL && lv_obj_has_state(ms.ip, LV_STATE_CHECKED) && strstr(ms.ip_note, "adresse Internet") != NULL);
    CHECK(strstr(ms.ip_note, "Jamais envoyée sur le réseau maillé") != NULL);
    flip(ms.ip);
    meshcore_settings_update(settings);
    CHECK(!meshcore_map_config()->ip_position && meshcore_map_settings_snapshot(section, &ms) &&
          strncmp(ms.ip_note, "Coupée", 6) == 0);
    flip(ms.ip);
    CHECK(meshcore_map_config()->ip_position);
    meshcore_map_position(&pos);
    CHECK(!pos.gps_fix);
    meshcore_map_snapshot_t mapsnap;
    lv_obj_t *map = meshcore_navigation_get_map(nav);
    /* Searching: said so on the map, not "0 SAT." alone (0.9.2). */
    CHECK(meshcore_map_snapshot(map, &mapsnap) && strstr(mapsnap.status, "GPS EN RECHERCHE") != NULL);
    /* A fix: the map takes it, Options says how good; the clock gets UTC. */
    feed("GNRMC,214512.00,A,4429.9100,N,00009.9600,E,0.00,,081226,,,A,V");
    feed("GNGGA,214512.00,4429.9100,N,00009.9600,E,1,07,1.8,42.0,M,49.6,M,,");
    feed("GPGSV,3,1,12,10,63,137,17,07,61,098,15,05,59,290,20,08,54,157,30");
    run(600);
    meshcore_settings_update(settings);
    meshcore_map_position(&pos);
    CHECK(pos.gps_fix && fabs(pos.point.latitude - (44.0 + 29.91 / 60.0)) < 1e-6);
    CHECK(meshcore_map_settings_snapshot(section, &ms) &&
          strstr(ms.gps_note, "7 satellites utilisés sur 12 visibles, HDOP 1.8, heure GPS 21:45:12 UTC") != NULL);
    CHECK(strcmp(ms.gps_sats, "Satellites connectés : 7 (12 visibles)") == 0);
    CHECK(meshcore_map_snapshot(map, &mapsnap) && strstr(mapsnap.status, " 7 SAT.") != NULL); /* the map says it too */
    CHECK(gps_time == 1796766312LL);
    meshcore_gps_link_status_t st;
    meshcore_gps_link_status(&st);
    CHECK(st.state == MESHCORE_GPS_LINK_FIX && st.satellites == 7);
    /* The module goes quiet: the map is told after a few seconds. */
    run(MESHCORE_GPS_LINK_LOST_MS + 1000);
    meshcore_map_position(&pos);
    CHECK(!pos.gps_fix);
    meshcore_settings_update(settings);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && strstr(ms.gps_note, "ne dit plus rien") != NULL);
    CHECK(strncmp(ms.gps_sats, "Satellites connectés : 0", 25) == 0);
    meshcore_gps_link_stop();
    meshcore_gps_link_set_time_hook(NULL);
    meshcore_gps_link_set_hint(NULL);
    meshcore_gps_reset();
}

/* ---- Mise à jour --------------------------------------------------------------------------- */

/* 0.9.20: the Tab5's installation, as fakes. */
static char install_url[300];
static uint32_t install_size;
static meshcore_install_progress_t fake_progress;
static unsigned int restarts;
static bool fake_install_start(const char *url, uint32_t size)
{
    snprintf(install_url, sizeof(install_url), "%s", url);
    install_size = size;
    return true;
}
static int fake_stops; /* 0.9.33 */
static void fake_install_stop(void) { ++fake_stops; }
static void fake_install_progress(meshcore_install_progress_t *out) { *out = fake_progress; }
static void fake_restart(void) { ++restarts; }

static const char *release_answer = "[]";
static meshcore_http_outcome_t releases_get(void *context, const meshcore_http_request_t *rq,
                                            meshcore_http_response_t *rs, meshcore_http_cancel_t cancel, void *user)
{
    (void)context, (void)cancel, (void)user;
    rs->status = 200;
    if (strcmp(rq->host, "raw.githubusercontent.com") == 0) { /* language packs (0.9.9) */
        CHECK(strstr(rq->path, "/Pierre747/Core5/refs/heads/dev/core5/lang/") == rq->path ||
              strcmp(rq->path, "/Pierre747/Core5/refs/heads/dev/core5/fonts/zh-common.font") == 0);
        size_t n = 0;
        if (strstr(rq->path, "/fonts/") != NULL) { /* 1.0.9: the real file */
            FILE *f = fopen(MESHCORE_SOURCE_DIR "/fonts/zh-common.font", "rb");
            CHECK(f != NULL);
            n = f != NULL ? fread(rs->body, 1, rs->capacity, f) : 0;
            if (f != NULL)
                fclose(f);
        } else if (strstr(rq->path, "/fr.lang") != NULL) { /* the real pack */
            FILE *f = fopen(MESHCORE_SOURCE_DIR "/lang/fr.lang", "rb");
            CHECK(f != NULL);
            n = fread(rs->body, 1, rs->capacity, f);
            fclose(f);
        } else if (strstr(rq->path, "/es.lang") != NULL) { /* says it is French: refused */
            n = (size_t)snprintf((char *)rs->body, rs->capacity, "@code fr\n@name Faux\nmsgid \"Off\"\nmsgstr \"X\"\n");
        } else {
            rs->status = 404;
        }
        rs->size = n;
        return rs->outcome = MESHCORE_HTTP_DONE;
    }
    size_t n = strlen(release_answer);
    memcpy(rs->body, release_answer, n);
    rs->size = n;
    return rs->outcome = MESHCORE_HTTP_DONE;
}

/* Waits for the check thread (a few ms), the section reading its result. */
static void wait_check(lv_obj_t *holder, meshcore_device_settings_snapshot_t *u)
{
    for (int i = 0; i < 200; ++i) {
        usleep(5000);
        run(150);
        CHECK(meshcore_device_settings_snapshot(holder, u));
        if (!lv_obj_has_state(u->check, LV_STATE_DISABLED))
            return;
    }
    CHECK(false);
}

static void test_update(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_ABOUT));
    lv_obj_t *holder = part(MESHCORE_SETTINGS_UPDATE);
    lv_obj_update_layout(nav);
    meshcore_device_settings_snapshot_t u;
    CHECK(meshcore_device_settings_snapshot(holder, &u) && strcmp(u.update_status, "Dernière vérification : jamais.") == 0);
    CHECK(find_text(holder, "Version installée : CORE5 " MESHCORE_CORE5_VERSION) != NULL);
    /* RECHERCHER (0.8.1) and the automatic check (0.9.0), off here so the
     * manual checks below do not meet it. */
    CHECK(shown(u.check) && shown(u.beta) && shown(u.auto_check));
    {
        meshcore_prefs_t off = *meshcore_device_prefs();
        off.update_check = false;
        meshcore_device_set_prefs(&off);
    }
    /* No Internet: said at once, with the reason (no Wi-Fi here). */
    meshcore_map_set_network(false);
    click(u.check);
    CHECK(meshcore_device_settings_snapshot(holder, &u) &&
          strcmp(u.update_status, "Wi-Fi non connecté : vérification impossible pour l’instant.") == 0);
    /* Hors ligne on (quick setting): no request, and said so (0.8.3: it
     * read "Pas d'accès Internet" with the Wi-Fi working). */
    meshcore_map_set_network(true);
    meshcore_map_config_t offline = *meshcore_map_config();
    offline.offline_only = true;
    meshcore_map_set_config(&offline);
    click(u.check);
    CHECK(meshcore_device_settings_snapshot(holder, &u) &&
          strncmp(u.update_status, "Mode Hors ligne actif", strlen("Mode Hors ligne actif")) == 0 &&
          !lv_obj_has_state(u.check, LV_STATE_DISABLED));
    offline.offline_only = false;
    meshcore_map_set_config(&offline);
    /* Online: GitHub's answer read. Nothing published yet. */
    release_answer = "[]";
    click(u.check);
    CHECK(meshcore_device_settings_snapshot(holder, &u) &&
          strcmp(u.update_status, "Recherche d’une nouvelle version sur GitHub…") == 0 &&
          lv_obj_has_state(u.check, LV_STATE_DISABLED));
    wait_check(holder, &u);
    CHECK(strncmp(u.update_status, "Aucune version publiée sur GitHub (" MESHCORE_CORE5_REPOSITORY ")", 46) == 0);
    /* The same version published: up to date. */
    release_answer = "[{\"tag_name\":\"v" MESHCORE_CORE5_VERSION "\",\"draft\":false,\"prerelease\":true,"
                     "\"published_at\":\"2026-12-11T22:40:00Z\"}]";
    meshcore_prefs_t p = *meshcore_device_prefs();
    p.update_beta = true;
    meshcore_device_set_prefs(&p);
    click(u.check);
    wait_check(holder, &u);
    CHECK(strncmp(u.update_status, "CORE5 " MESHCORE_CORE5_VERSION " est à jour : c’est la dernière version publiée, "
                                   "le 11/12/2026.", 60) == 0);
    /* A newer one: its tag, how to install it. */
    release_answer = "[{\"tag_name\":\"v99.0.0\",\"draft\":false,\"prerelease\":false,"
                     "\"published_at\":\"2027-01-05T10:00:00Z\"}]";
    click(u.check);
    wait_check(holder, &u);
    CHECK(strstr(u.update_status, "Nouvelle version disponible : v99.0.0, le 05/01/2027.") == u.update_status);
    CHECK(strstr(u.update_status, "par USB") != NULL);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && !shown(u.install)); /* no image, no hooks */

    /* 0.9.20: with the Tab5's hooks and a signed image in the release,
     * INSTALL appears; CONFIRM first; progress; then a restart. */
    memset(&fake_progress, 0, sizeof(fake_progress)); /* this part runs at each screen size */
    restarts = 0;
    install_url[0] = '\0';
    meshcore_install_hooks_t hooks = {fake_install_start, fake_install_progress, fake_install_stop};
    meshcore_device_set_install_hooks(&hooks);
    fake_stops = 0;
    set_power(true, 80, false, false); /* 0.9.33: enough on battery */
    meshcore_device_set_restart_hook(fake_restart);
    release_answer = "[{\"tag_name\":\"v99.0.0\",\"draft\":false,\"prerelease\":false,"
                     "\"published_at\":\"2027-01-05T10:00:00Z\",\"assets\":[{\"name\":\"core5_tab5.bin\",\"size\":4300000,"
                     "\"browser_download_url\":\"https://github.com/" MESHCORE_CORE5_REPOSITORY "/releases/download/v99.0.0/core5_tab5.bin\"}]}]";
    click(u.check);
    wait_check(holder, &u);
    CHECK(strstr(u.update_status, "INSTALLER la télécharge par le Wi-Fi") != NULL);
    /* 0.9.33: the battery. Not known, then 12 % on battery: INSTALL greyed,
     * the reason said; the cable or enough battery: back. */
    set_power(false, 0, false, false);
    run_quiet(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && shown(u.install) && lv_obj_has_state(u.install, LV_STATE_DISABLED) &&
          strstr(u.install_status, "Niveau de batterie pas encore connu") == u.install_status);
    set_power(true, 19, false, false);
    run_quiet(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && lv_obj_has_state(u.install, LV_STATE_DISABLED) &&
          strcmp(u.install_status, "Batterie à 19 % : branche le câble USB-C pour installer (20 % au moins sur batterie).") == 0);
    set_power(true, 19, false, true); /* the cable */
    run_quiet(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && !lv_obj_has_state(u.install, LV_STATE_DISABLED) &&
          u.install_status[0] == '\0');
    set_power(true, 20, false, false); /* 20 % on battery: enough */
    run_quiet(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && !lv_obj_has_state(u.install, LV_STATE_DISABLED));
    set_power(true, 80, false, false);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && shown(u.install) && find_text(u.install, "INSTALLER v99.0.0"));
    click(u.install);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && find_text(u.install, "CONFIRMER") && install_url[0] == '\0');
    CHECK(strstr(u.install_status, "Touche CONFIRMER") != NULL);
    click(u.install);
    CHECK(strcmp(install_url, "https://github.com/" MESHCORE_CORE5_REPOSITORY "/releases/download/v99.0.0/core5_tab5.bin") == 0 &&
          install_size == 4300000);
    fake_progress.state = MESHCORE_INSTALL_DOWNLOADING;
    fake_progress.done = 2150000;
    fake_progress.total = 4300000;
    run(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && strstr(u.install_status, "Téléchargement de v99.0.0 : 50 %") != NULL &&
          lv_obj_has_state(u.install, LV_STATE_DISABLED) && lv_obj_has_state(u.check, LV_STATE_DISABLED));
    /* 0.9.22: the bar follows each percent, the text every 5 %. */
    CHECK(u.install_bar != NULL && shown(u.install_bar) && lv_bar_get_value(u.install_bar) == 50);
    fake_progress.done = 2280000; /* 53 % */
    run(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && lv_bar_get_value(u.install_bar) == 53 &&
          strstr(u.install_status, ": 50 %") != NULL);
    /* 0.9.33: during the download, 10 % on battery: going on; 9 %: stopped once. */
    set_power(true, 10, false, false);
    run_quiet(300);
    CHECK(fake_stops == 0);
    set_power(true, 9, false, false);
    run_quiet(600);
    CHECK(fake_stops == 1);
    set_power(true, 80, false, false);
    fake_progress.done = 2400000; /* 55 % */
    run(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && strstr(u.install_status, ": 55 %") != NULL);
    fake_progress.state = MESHCORE_INSTALL_CHECKING;
    run(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && lv_bar_get_value(u.install_bar) == 100 && shown(u.install_bar));
    fake_progress.state = MESHCORE_INSTALL_DONE;
    run(300);
    CHECK(meshcore_device_settings_snapshot(holder, &u) && strstr(u.install_status, "v99.0.0 installée") == u.install_status &&
          restarts == 0);
    CHECK(!shown(u.install_bar));
    run(3300);
    CHECK(restarts == 1);
    /* A refused signature: said, nothing restarts. */
    meshcore_update_settings_reset_install();
    install_url[0] = '\0';
    fake_progress.state = MESHCORE_INSTALL_IDLE;
    click(u.check);
    wait_check(holder, &u);
    click(u.install);
    click(u.install);
    CHECK(install_url[0] != '\0');
    /* 0.9.22: during the download, neither sleep nor lock, even past their
     * delays; asleep already, the screen wakes up. */
    {
        meshcore_prefs_t dp = *meshcore_device_prefs();
        dp.sleep_s = 30;
        dp.lock_s = 60;
        meshcore_device_set_prefs(&dp);
        meshcore_device_snapshot_t ds;
        meshcore_device_sleep_now();
        fake_progress.state = MESHCORE_INSTALL_DOWNLOADING;
        fake_progress.done = 100000;
        fake_progress.total = 4300000;
        run(300);
        CHECK(meshcore_device_snapshot(&ds) && !ds.asleep && !ds.locked);
        run(70000);
        CHECK(meshcore_device_snapshot(&ds) && !ds.asleep && !ds.locked);
        fake_progress.state = MESHCORE_INSTALL_CHECKING;
        run(40000);
        CHECK(meshcore_device_snapshot(&ds) && !ds.asleep && !ds.locked);
        /* Over (refused here): the delays count again from its end. */
        fake_progress.state = MESHCORE_INSTALL_FAILED;
        fake_progress.reason = MESHCORE_INSTALL_SIGNATURE;
        run(20000);
        CHECK(meshcore_device_snapshot(&ds) && !ds.asleep && !ds.locked);
        run(11000);
        CHECK(meshcore_device_snapshot(&ds) && ds.asleep);
        lv_obj_send_event(ds.sleep, LV_EVENT_PRESSED, NULL);
        dp.sleep_s = 0;
        dp.lock_s = 0;
        meshcore_device_set_prefs(&dp);
        lv_display_trigger_activity(NULL);
        CHECK(meshcore_device_snapshot(&ds) && !ds.asleep && !ds.locked);
    }
    CHECK(meshcore_device_settings_snapshot(holder, &u) && strstr(u.install_status, "pas signée avec la clé de CORE5") != NULL &&
          !lv_obj_has_state(u.install, LV_STATE_DISABLED));
    run(3500);
    CHECK(restarts == 1);
    /* Offline: refused before anything starts. */
    install_url[0] = '\0';
    offline.offline_only = true;
    meshcore_map_set_config(&offline);
    click(u.install);
    click(u.install);
    CHECK(install_url[0] == '\0' && meshcore_device_settings_snapshot(holder, &u) &&
          strncmp(u.install_status, "Mode Hors ligne actif", 21) == 0);
    offline.offline_only = false;
    meshcore_map_set_config(&offline);
    meshcore_device_set_install_hooks(NULL);
    meshcore_device_set_restart_hook(NULL);
    meshcore_update_settings_reset_install();
    meshcore_map_set_network(false);
    bool beta = meshcore_device_prefs()->update_beta;
    flip(u.beta);
    CHECK(meshcore_device_prefs()->update_beta == !beta);
    flip(u.beta);
    p = *meshcore_device_prefs();
    p.update_beta = false;
    meshcore_device_set_prefs(&p);

    /* Automatic (0.9.0): with Internet, past the first minute, it checks by
     * itself; a newer version gets a banner, once; a tap opens À propos. */
    lv_obj_t *notify = meshcore_navigation_get_notify(nav);
    meshcore_notify_hide(notify);
    meshcore_update_settings_auto_reset();
    flip(u.auto_check);
    CHECK(meshcore_device_prefs()->update_check);
    meshcore_notify_snapshot_t ns;
    /* 0.9.29: no check without Internet, however long; then 10 s after it comes. */
    meshcore_map_set_network(false);
    run(70000);
    CHECK(meshcore_notify_snapshot(notify, &ns) && !(ns.visible && ns.update) &&
          !meshcore_update_settings_available(NULL, 0));
    meshcore_map_set_network(true);
    run(MESHCORE_UPDATE_AUTO_AFTER_NET_MS - 1500);
    for (int i = 0; i < 20; ++i)
        usleep(5000);
    run(200);
    CHECK(meshcore_notify_snapshot(notify, &ns) && !(ns.visible && ns.update)); /* not yet */
    lv_obj_t *options_button = lv_tabview_get_tab_button(nav, MESHCORE_TAB_SETTINGS);
    CHECK((meshcore_navigation_modes(nav) & MESHCORE_STATUSBAR_UPDATE) == 0 &&
          !lv_obj_has_state(options_button, MESHCORE_CHROME_BADGE));
    /* (the simulated radio's channel messages may show meanwhile) */
    for (int i = 0; i < 200 && !(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.update); ++i) {
        usleep(5000);
        run(150);
    }
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.update && !ns.contact);
    char found[24];
    CHECK(meshcore_update_settings_available(found, sizeof(found)) && strcmp(found, "v99.0.0") == 0);
    run(1200); /* the pastille, on every page: the top bar and Options */
    CHECK((meshcore_navigation_modes(nav) & MESHCORE_STATUSBAR_UPDATE) != 0 &&
          lv_obj_has_state(options_button, MESHCORE_CHROME_BADGE));
    CHECK(strcmp(ns.title, "Nouvelle version disponible • CORE5 v99.0.0") == 0);
    wait_check(holder, &u);
    CHECK(strstr(u.update_status, "Nouvelle version disponible : v99.0.0") == u.update_status);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    lv_obj_send_event(meshcore_navigation_get_notify(nav), LV_EVENT_CLICKED, NULL);
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_SETTINGS &&
          meshcore_settings_opened(settings) == MESHCORE_OPTIONS_ABOUT);
    CHECK(meshcore_notify_snapshot(notify, &ns) && !ns.visible);
    CHECK(meshcore_navigation_modes(nav) & MESHCORE_STATUSBAR_UPDATE); /* the pastille stays */
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    meshcore_navigation_tap_mode(nav, MESHCORE_STATUSBAR_DND); /* nothing */
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_HOME);
    meshcore_navigation_tap_mode(nav, MESHCORE_STATUSBAR_UPDATE); /* the top bar icon: À propos */
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_SETTINGS &&
          meshcore_settings_opened(settings) == MESHCORE_OPTIONS_ABOUT);
    /* Not again before a day; nothing in Ne pas déranger. */
    run(5000);
    /* (a channel message of the simulated radio may show meanwhile: that
     * was the banner seen once under load before 0.9.29) */
    CHECK(meshcore_notify_snapshot(notify, &ns) && !(ns.visible && ns.update));
    p = *meshcore_device_prefs();
    p.dnd = true;
    meshcore_device_set_prefs(&p);
    CHECK(!meshcore_notify_show_update(notify, "v99.0.1", false));
    CHECK(meshcore_notify_snapshot(notify, &ns) && !(ns.visible && ns.update));
    p.dnd = false;
    meshcore_device_set_prefs(&p);
    /* 0.9.29: the user's choice rules. Automatic check off: no pastille at
     * once; on again: GitHub asked again within seconds, not tomorrow. */
    flip(u.auto_check);
    CHECK(!meshcore_device_prefs()->update_check && !meshcore_update_settings_available(NULL, 0));
    run(1200);
    CHECK((meshcore_navigation_modes(nav) & MESHCORE_STATUSBAR_UPDATE) == 0);
    meshcore_notify_hide(notify);
    flip(u.auto_check);
    CHECK(meshcore_device_prefs()->update_check);
    for (int i = 0; i < 200 && !(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.update); ++i) {
        usleep(5000);
        run(150);
    }
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.update && meshcore_update_settings_available(NULL, 0));
    meshcore_notify_hide(notify);
    flip(u.auto_check);
    CHECK(!meshcore_device_prefs()->update_check);
    meshcore_map_set_network(false);
    meshcore_update_settings_auto_reset(); /* the pastille goes with the version found */
    run(1200);
    CHECK((meshcore_navigation_modes(nav) & MESHCORE_STATUSBAR_UPDATE) == 0 &&
          !lv_obj_has_state(lv_tabview_get_tab_button(nav, MESHCORE_TAB_SETTINGS), MESHCORE_CHROME_BADGE));

    /* 0.9.28: two radios plugged in (USB in use, the Grove one answers):
     * the warning, even in Ne pas déranger, over a message; a tap opens
     * Options > Radio LoRa; once per time. */
    p = *meshcore_device_prefs();
    p.dnd = true;
    meshcore_device_set_prefs(&p);
    meshcore_radio_link_status_t two = {.available = true, .port = MESHCORE_RADIO_PORT_USB, .usb_present = true,
                                        .ready = true, .grove_also = true};
    snprintf(two.device, sizeof(two.device), "Heltec T096");
    meshcore_radio_link_publish(&two);
    run(1200);
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.radio && !ns.update && !ns.contact);
    CHECK(strcmp(ns.title, "Deux radios branchées") == 0 && strstr(ns.text, "La Heltec T096 du port USB-A") != NULL &&
          strstr(ns.text, "Débranche-la.") != NULL);
    meshcore_notify_show_update(notify, "v99.0.2", false); /* does not replace it */
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.radio);
    run(MESHCORE_NOTIFY_SHOW_MS + 500); /* still there after a message banner's time */
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.radio);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    lv_obj_send_event(notify, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_notify_snapshot(notify, &ns) && !ns.visible);
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_SETTINGS && meshcore_settings_opened(settings) == MESHCORE_OPTIONS_RADIO);
    run(1200); /* the same occurrence: not again */
    CHECK(meshcore_notify_snapshot(notify, &ns) && !ns.visible);
    two.grove_also = false; /* unplugged, then plugged again: again */
    meshcore_radio_link_publish(&two);
    run(1200);
    two.grove_also = true;
    meshcore_radio_link_publish(&two);
    run(1200);
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.radio);
    run(MESHCORE_NOTIFY_WARN_MS + 500);
    CHECK(meshcore_notify_snapshot(notify, &ns) && !ns.visible);
    /* 0.9.31: hardware that cannot work on the USB-A port: once per device,
     * also in Ne pas déranger; a tap opens Options > Radio LoRa. */
    meshcore_radio_link_status_t hw = {.available = true, .port = MESHCORE_RADIO_PORT_GROVE, .usb_present = true,
                                       .usb_problem = MESHCORE_USB_BRIDGE};
    snprintf(hw.usb_ids, sizeof(hw.usb_ids), "067b:2303"); /* 0.9.35: only the PL2303 is left without a driver */
    meshcore_radio_link_publish(&hw);
    run(1200);
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.radio &&
          strcmp(ns.title, "Matériel non compatible avec CORE5") == 0 &&
          strstr(ns.text, "(067b:2303) passe par une puce USB-série Prolific (PL2303)") != NULL);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    lv_obj_send_event(notify, LV_EVENT_CLICKED, NULL);
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_SETTINGS && meshcore_settings_opened(settings) == MESHCORE_OPTIONS_RADIO);
    run(1200); /* the same device: not again */
    CHECK(meshcore_notify_snapshot(notify, &ns) && !(ns.visible && ns.radio));
    hw.usb_problem = MESHCORE_USB_FINE; /* unplugged; another board that is no companion */
    meshcore_radio_link_publish(&hw);
    run(1200);
    hw.usb_problem = MESHCORE_USB_NO_COMPANION;
    snprintf(hw.usb_ids, sizeof(hw.usb_ids), "303a:1001");
    meshcore_radio_link_publish(&hw);
    run(1200);
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && ns.radio && strstr(ns.text, "303a:1001") != NULL);
    meshcore_notify_hide(notify);
    /* 0.9.31: a note from the system (safe start): shown, a tap only closes it. */
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    meshcore_notify_show_system(notify, "Démarrage sécurisé", "réglages remis");
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && strcmp(ns.title, "Démarrage sécurisé") == 0);
    meshcore_notify_show_update(notify, "v99.0.3", false); /* does not replace it */
    CHECK(meshcore_notify_snapshot(notify, &ns) && strcmp(ns.title, "Démarrage sécurisé") == 0);
    lv_obj_send_event(notify, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_notify_snapshot(notify, &ns) && !ns.visible && lv_tabview_get_tab_active(nav) == MESHCORE_TAB_HOME);
    /* 1.1.1 (issue #9): after a brown-out, the same note without its sound. */
    const meshcore_prefs_t before_sound = p;
    p.dnd = false;
    p.sound = true;
    p.volume = 50;
    meshcore_device_set_prefs(&p);
    notes_heard = 0;
    meshcore_device_set_sound_hook(hear_notes);
    meshcore_notify_show_system_silent(notify, "Alimentation trop faible", "redémarré");
    CHECK(meshcore_notify_snapshot(notify, &ns) && ns.visible && strcmp(ns.title, "Alimentation trop faible") == 0);
    CHECK(notes_heard == 0);
    lv_obj_send_event(notify, LV_EVENT_CLICKED, NULL);
    meshcore_notify_show_system(notify, "Démarrage sécurisé", "réglages remis");
    CHECK(notes_heard == 1); /* the plain one still rings */
    lv_obj_send_event(notify, LV_EVENT_CLICKED, NULL);
    meshcore_notify_show_system_silent(NULL, "x", "y");
    meshcore_notify_show_system_silent(notify, NULL, "y");
    meshcore_device_set_sound_hook(NULL);
    p.sound = before_sound.sound;
    p.volume = before_sound.volume;
    meshcore_radio_link_publish(NULL);
    run(1200);
    p.dnd = false;
    meshcore_device_set_prefs(&p);
}

/* 0.9.8: Ne pas déranger on a schedule, the battery curve, the PIN code. */
#define MIDNIGHT 1797033600LL /* 12 December 2026, 00:00 UTC (TZ=UTC0 here) */
static int64_t fake_epoch;
static int64_t fake_clock(void) { return fake_epoch; }

static void type_pin(lv_obj_t *pad, const char *digits)
{
    for (const char *c = digits; *c != '\0'; ++c)
        click(meshcore_pinpad_key(pad, *c));
    click(meshcore_pinpad_key(pad, '>'));
}

static void test_v098(void)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    meshcore_prefs_t saved = *p, q = saved;
    meshcore_device_set_clock_hook(fake_clock);
    q.dnd = false;
    q.sound = true;
    q.volume = 50;
    q.touch_sound = true;
    q.clock_24h = true; /* the window in 24 h; 12 h is checked below */
    meshcore_device_set_prefs(&q);

    /* Schedule through Options › Notifications: on, 22:00 to 07:00. */
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_NOTIFICATIONS));
    meshcore_settings_snapshot_t ss;
    CHECK(meshcore_settings_snapshot(settings, &ss) && ss.dnd_schedule != NULL && !shown(ss.dnd_from));
    fake_epoch = MIDNIGHT + 12 * 3600;
    flip(ss.dnd_schedule);
    CHECK(p->dnd_schedule && shown(ss.dnd_from) && strcmp(lv_label_get_text(ss.dnd_from), "22:00") == 0 &&
          strcmp(lv_label_get_text(ss.dnd_to), "07:00") == 0);
    click(ss.dnd_from_more);
    CHECK(p->dnd_from == 22 * 60 + 30 && strcmp(lv_label_get_text(ss.dnd_from), "22:30") == 0);
    click(ss.dnd_from_less);
    CHECK(p->dnd_from == 22 * 60 && strstr(lv_label_get_text(ss.dnd_note), "Chaque jour de 22:00 à 07:00") != NULL);
    /* Noon: nothing; 23:00: silence, no click, no chime, the status icon. */
    CHECK(!meshcore_device_dnd() && meshcore_device_taps_on());
    fake_epoch = MIDNIGHT + 23 * 3600;
    CHECK(meshcore_device_dnd() && !meshcore_device_taps_on() && !meshcore_device_play(MESHCORE_SOUND_MESSAGE, false));
    char why[48];
    meshcore_device_dnd_text(why, sizeof(why));
    CHECK(strcmp(why, "programmé, jusqu’à 07:00") == 0);
    /* The 12-hour clock (0.9.9) writes the window its own way. */
    q = *p;
    q.clock_24h = false;
    meshcore_device_set_prefs(&q);
    meshcore_device_dnd_text(why, sizeof(why));
    meshcore_settings_update(settings);
    CHECK(strcmp(why, "programmé, jusqu’à 7:00 AM") == 0 && strcmp(lv_label_get_text(ss.dnd_from), "10:00 PM") == 0);
    q.clock_24h = true;
    meshcore_device_set_prefs(&q);
    meshcore_settings_update(settings);
    CHECK(lv_obj_has_state(ss.dnd, LV_STATE_CHECKED) && strstr(lv_label_get_text(ss.dnd_note), "En ce moment") != NULL);
    /* Switched off in the window: sound until 07:00, then the schedule again at 22:00. */
    flip(ss.dnd);
    CHECK(!meshcore_device_dnd() && !p->dnd && p->dnd_schedule);
    fake_epoch = MIDNIGHT + 30 * 3600; /* 06:00 the next day */
    CHECK(!meshcore_device_dnd());
    fake_epoch = MIDNIGHT + 46 * 3600; /* 22:00 the next day */
    CHECK(meshcore_device_dnd());
    /* By hand, at noon: on and off as before. */
    fake_epoch = MIDNIGHT + 36 * 3600;
    meshcore_device_set_dnd(true);
    CHECK(meshcore_device_dnd() && p->dnd);
    meshcore_device_set_dnd(false);
    CHECK(!meshcore_device_dnd());
    /* No date: the schedule waits (the switch still works). */
    fake_epoch = 0;
    CHECK(!meshcore_device_dnd() && meshcore_device_now() == 0);
    flip(ss.dnd_schedule);
    CHECK(!p->dnd_schedule && !shown(ss.dnd_from));

    /* Battery: a reading every 5 min once the date is known, on the card
     * (each screen size starts from an empty curve). */
    char path[160];
    snprintf(path, sizeof(path), "%s/core5/battery.txt", card);
    remove(path);
    meshcore_device_set_storage(card);
    size_t before = meshcore_battery_log_count(meshcore_device_battery_log());
    CHECK(before == 0);
    meshcore_device_battery(true, 80, false, false); /* no date */
    CHECK(meshcore_battery_log_count(meshcore_device_battery_log()) == before);
    fake_epoch = MIDNIGHT + 10 * 3600;
    meshcore_device_battery(true, 80, false, false);
    meshcore_device_battery(false, 0, false, false); /* no battery: nothing */
    fake_epoch += 60;
    meshcore_device_battery(true, 80, false, false);
    fake_epoch += 300;
    meshcore_device_battery(true, 79, false, false);
    CHECK(meshcore_battery_log_count(meshcore_device_battery_log()) == before + 2);
    CHECK(file_has(path, " 79 0\n"));
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_DIAGNOSTIC));
    CHECK(meshcore_settings_snapshot(settings, &ss) && ss.battery != NULL && shown(ss.battery));
    meshcore_battery_view_refresh(ss.battery);
    meshcore_battery_view_snapshot_t bv;
    CHECK(meshcore_battery_view_snapshot(ss.battery, &bv) && strcmp(bv.now, "79 % • sur batterie") == 0);
    CHECK(strstr(bv.left, "30 min") != NULL);
    /* Mémoire (0.9.15): under the battery; here the LVGL pool and the card folder. */
    meshcore_memory_view_snapshot_t mv;
    CHECK(ss.memory != NULL && shown(ss.memory) && lv_obj_get_index(ss.memory) == 1);
    meshcore_memory_view_refresh(ss.memory);
    CHECK(meshcore_memory_view_snapshot(ss.memory, &mv) && mv.device_rings == 2 && mv.card_present);
    CHECK(strncmp(mv.ram, "RAM interne : ", strlen("RAM interne : ")) == 0 && strstr(mv.card_line, " libres sur "));
    CHECK(strcmp(mv.psram, "PSRAM : non mesurée ici") == 0);

    /* PIN: set in Options (twice), wrong confirmation, then the lock screen. */
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_SCREEN));
    lv_obj_t *holder = part(MESHCORE_SETTINGS_DISPLAY);
    meshcore_device_settings_snapshot_t d;
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.pin != NULL && d.pin_pad == NULL);
    CHECK(!meshcore_device_pin_set() && !shown(d.pin_change));
    flip(d.pin);
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.pin_pad != NULL && !lv_obj_has_state(d.pin, LV_STATE_CHECKED));
    CHECK(strcmp(meshcore_pinpad_title(d.pin_pad), "NOUVEAU CODE") == 0);
    click(meshcore_pinpad_key(d.pin_pad, '1'));
    click(meshcore_pinpad_key(d.pin_pad, '>'));
    CHECK(strcmp(meshcore_pinpad_message(d.pin_pad), "4 à 6 chiffres") == 0 && meshcore_pinpad_length(d.pin_pad) == 1);
    click(meshcore_pinpad_key(d.pin_pad, '<'));
    CHECK(meshcore_pinpad_length(d.pin_pad) == 0);
    type_pin(d.pin_pad, "2468");
    CHECK(strcmp(meshcore_pinpad_title(d.pin_pad), "CONFIRME LE CODE") == 0);
    type_pin(d.pin_pad, "2469");
    CHECK(strcmp(meshcore_pinpad_title(d.pin_pad), "NOUVEAU CODE") == 0 && !meshcore_device_pin_set());
    type_pin(d.pin_pad, "2468");
    type_pin(d.pin_pad, "2468");
    run(50); /* the sheet goes */
    CHECK(meshcore_device_pin_set() && meshcore_device_settings_snapshot(holder, &d) && d.pin_pad == NULL);
    CHECK(lv_obj_has_state(d.pin, LV_STATE_CHECKED) && shown(d.pin_change));
    snprintf(path, sizeof(path), "%s/core5/config/pin.txt", card);
    CHECK(file_has(path, "salt=") && file_has(path, "hash=") && !file_has(path, "2468"));
    CHECK(!meshcore_device_pin_change("12a4") && !meshcore_device_pin_change("123") &&
          !meshcore_device_pin_change("1234567"));
    /* Locked: the keypad, no double touch; wrong codes, a wait, then right. */
    meshcore_device_lock_now();
    meshcore_device_snapshot_t dev;
    CHECK(meshcore_device_snapshot(&dev) && dev.locked && dev.pinpad != NULL && shown(dev.pinpad));
    lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_device_snapshot(&dev) && dev.locked);
    for (int i = 0; i < 5; ++i)
        type_pin(dev.pinpad, "1111");
    CHECK(meshcore_device_pin_wait() > 0 && strncmp(meshcore_pinpad_message(dev.pinpad), "Trop d’essais", 14) == 0);
    run(300);
    CHECK(lv_obj_has_state(meshcore_pinpad_key(dev.pinpad, '2'), LV_STATE_DISABLED));
    CHECK(!meshcore_device_pin_check("2468")); /* even the right one waits */
    run(31000);
    CHECK(meshcore_device_pin_wait() == 0 && !lv_obj_has_state(meshcore_pinpad_key(dev.pinpad, '2'), LV_STATE_DISABLED));
    type_pin(dev.pinpad, "2468");
    CHECK(meshcore_device_snapshot(&dev) && !dev.locked);
    /* Change it, then remove it (the current code first each time). */
    CHECK(meshcore_device_settings_snapshot(holder, &d));
    click(d.pin_change);
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.pin_pad != NULL &&
          strcmp(meshcore_pinpad_title(d.pin_pad), "CODE ACTUEL") == 0);
    type_pin(d.pin_pad, "0000");
    CHECK(strcmp(meshcore_pinpad_message(d.pin_pad), "Code incorrect") == 0);
    type_pin(d.pin_pad, "2468");
    type_pin(d.pin_pad, "135790");
    type_pin(d.pin_pad, "135790");
    run(50);
    CHECK(meshcore_device_pin_check("135790") && !meshcore_device_pin_check("2468"));
    CHECK(meshcore_device_settings_snapshot(holder, &d));
    flip(d.pin); /* off: asks the code */
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.pin_pad != NULL && lv_obj_has_state(d.pin, LV_STATE_CHECKED));
    type_pin(d.pin_pad, "135790");
    run(50);
    CHECK(!meshcore_device_pin_set() && meshcore_device_pin_check("") && !file_has(path, "salt="));
    /* Cancel leaves everything as it was. */
    CHECK(meshcore_device_settings_snapshot(holder, &d));
    flip(d.pin);
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.pin_pad != NULL);
    lv_obj_t *cancel = find_text(lv_obj_get_parent(d.pin_pad), "ANNULER");
    CHECK(cancel != NULL);
    click(lv_obj_get_parent(cancel));
    run(50);
    CHECK(!meshcore_device_pin_set() && meshcore_device_settings_snapshot(holder, &d) && d.pin_pad == NULL);

    meshcore_device_set_clock_hook(NULL);
    meshcore_device_set_prefs(&saved);
}

/* Emergency wipe (0.9.21): a short touch says to hold; the long press opens
 * the sheet; ANNULER leaves everything; EFFACER removes the radio's
 * contacts, then the files, then restarts. */
static void wipe_touch(const char *rel)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", card, rel);
    CHECK(meshcore_storage_write_atomic(path, "x", 1));
}

static bool wipe_there(const char *rel)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", card, rel);
    return meshcore_storage_is_file(path);
}

static void test_wipe(void)
{
    CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_SCREEN));
    lv_obj_t *holder = part(MESHCORE_SETTINGS_DISPLAY);
    meshcore_device_settings_snapshot_t d;
    CHECK(meshcore_device_settings_snapshot(holder, &d) && d.wipe != NULL && shown(d.wipe));
    CHECK(strstr(d.wipe_note, "Les réglages et le code PIN restent") != NULL);
    click(d.wipe);
    CHECK(meshcore_wipe_sheet_current() == NULL && meshcore_device_settings_snapshot(holder, &d) &&
          strstr(d.wipe_note, "Maintiens le bouton") != NULL);
    static const char *const files[] = {"core5/history/dm-1.bin", "core5/keys.bin", "core5/wifi.bin", "core5/config/seen_nodes.txt",
                                        "core5/logs/core5-log-001.txt", "core5/cache/osm/sombre/1/1/1.png"};
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i)
        wipe_touch(files[i]);
    /* Long press, then ANNULER: nothing changes. */
    lv_obj_send_event(d.wipe, LV_EVENT_LONG_PRESSED, NULL);
    meshcore_wipe_sheet_snapshot_t w;
    CHECK(meshcore_wipe_sheet_current() != NULL && meshcore_wipe_sheet_snapshot(&w) && w.step == MESHCORE_WIPE_SHEET_ASK);
    CHECK(lv_obj_get_parent(meshcore_wipe_sheet_current()) == lv_layer_top() && !shown(w.close));
    CHECK(find_text(meshcore_wipe_sheet_current(), "TOUT EFFACER ?") != NULL);
    lv_obj_send_event(d.wipe, LV_EVENT_LONG_PRESSED, NULL); /* one sheet only */
    click(w.cancel);
    run(50);
    CHECK(meshcore_wipe_sheet_current() == NULL && wipe_there("core5/keys.bin"));
    /* Long press, EFFACER: the radio first, then the files, then a restart. */
    CHECK(meshcore_model_node_count(&model) > 0);
    restarts = 0;
    meshcore_device_set_restart_hook(fake_restart);
    lv_obj_send_event(d.wipe, LV_EVENT_LONG_PRESSED, NULL);
    CHECK(meshcore_wipe_sheet_snapshot(&w));
    click(w.erase);
    CHECK(meshcore_wipe_sheet_snapshot(&w) && w.step == MESHCORE_WIPE_SHEET_RADIO && strstr(w.status, "module radio") != NULL);
    for (int i = 0; i < 200 && meshcore_wipe_sheet_snapshot(&w) && w.step != MESHCORE_WIPE_SHEET_DONE; ++i) {
        run(50);
        struct timespec t = {0, 2 * 1000 * 1000};
        nanosleep(&t, NULL); /* the files go in a thread */
    }
    CHECK(meshcore_wipe_sheet_snapshot(&w) && w.step == MESHCORE_WIPE_SHEET_DONE && w.files_ok);
    CHECK(strstr(w.status, "Effacé.") == w.status && strstr(w.status, "CORE5 redémarre.") != NULL);
    CHECK(meshcore_model_node_count(&model) == 0);
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i)
        CHECK(!wipe_there(files[i]));
    CHECK(wipe_there("core5/config/prefs.txt")); /* the settings stay */
    CHECK(restarts == 0);
    run(2100);
    CHECK(restarts == 1);
    run(1000);
    CHECK(restarts == 1); /* once */
    /* Without a restart (simulator): FERMER closes it. */
    meshcore_device_set_restart_hook(NULL);
    CHECK(meshcore_wipe_sheet_snapshot(&w));
    lv_obj_delete(meshcore_wipe_sheet_current());
    CHECK(meshcore_wipe_sheet_current() == NULL);
    lv_obj_send_event(d.wipe, LV_EVENT_LONG_PRESSED, NULL);
    CHECK(meshcore_wipe_sheet_snapshot(&w));
    click(w.erase); /* no node left: straight to the files */
    for (int i = 0; i < 200 && meshcore_wipe_sheet_snapshot(&w) && w.step != MESHCORE_WIPE_SHEET_DONE; ++i) {
        run(50);
        struct timespec t = {0, 2 * 1000 * 1000};
        nanosleep(&t, NULL);
    }
    CHECK(meshcore_wipe_sheet_snapshot(&w) && w.step == MESHCORE_WIPE_SHEET_DONE && shown(w.close) &&
          strstr(w.status, "redémarre") == NULL);
    click(w.close);
    run(50);
    CHECK(meshcore_wipe_sheet_current() == NULL);
}

/* Set-up assistant (0.9.21, redone in 0.9.41): language and clock, radio,
 * Wi-Fi, time zone (without Wi-Fi), the node (name and radio settings),
 * PIN, Ready (lines that go back to their screen); SKIP one screen, SKIP
 * ALL; START with another language restarts; never again. */
static void test_setup(void)
{
    meshcore_prefs_t saved = *meshcore_device_prefs();
    meshcore_prefs_t p = saved;
    p.setup_done = false;
    p.clock_24h = true;
    p.timezone_auto = true;
    meshcore_device_set_prefs(&p);
    CHECK(meshcore_setup_needed() && meshcore_setup_current() == NULL);
    lv_obj_t *sheet = meshcore_setup_open(&model, false);
    CHECK(sheet != NULL && meshcore_setup_open(&model, false) == NULL && lv_obj_get_parent(sheet) == lv_layer_top());
    meshcore_setup_snapshot_t w;
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_LANGUAGE && !shown(w.back) && w.languages[0] != NULL);
    /* No Wi-Fi manager here: six screens (the time zone is one of them). */
    CHECK(!w.wifi_available && w.counter_at == 1 && w.counter_of == 6);
    CHECK(find_text(sheet, "BIENVENUE DANS CORE5") != NULL && find_text(sheet, "Étape 1 sur 6") != NULL);
    CHECK(find_text(sheet, "Langue et horloge") != NULL && shown(w.skip) && shown(w.skip_all));
    /* 0.9.26: French and Spanish are built in, offered with or without a pack. */
    CHECK(w.languages[1] != NULL && w.languages[2] != NULL && w.languages[3] != NULL && w.languages[4] != NULL &&
          w.languages[5] == NULL); /* 1.0.7: German and Chinese too */
    CHECK(find_text(w.languages[1], "Français") != NULL && find_text(w.languages[2], "Español") != NULL &&
          find_text(w.languages[3], "Deutsch") != NULL && find_text(w.languages[4], "中文") != NULL);
    /* 0.9.41: the clock, kept at once. */
    CHECK(lv_obj_has_state(w.clock[0], LV_STATE_CHECKED) && !lv_obj_has_state(w.clock[1], LV_STATE_CHECKED));
    click(w.clock[1]);
    CHECK(!meshcore_device_prefs()->clock_24h && lv_obj_has_state(w.clock[1], LV_STATE_CHECKED));
    click(w.clock[0]);
    CHECK(meshcore_device_prefs()->clock_24h);
    click(w.languages[0]); /* English */
    click(w.next);
    /* 0.9.35: the radio, for the many without a Unit C6L: AUTOMATIC by
     * default, USB and GROVE kept at once, and the live line under them. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_LINK && shown(w.back));
    CHECK(w.links[MESHCORE_RADIO_LINK_AUTO] != NULL && w.links[MESHCORE_RADIO_LINK_USB] != NULL &&
          w.links[MESHCORE_RADIO_LINK_GROVE] != NULL);
    CHECK(find_text(sheet, "Ta radio MeshCore") != NULL);
    unsigned int link_before = meshcore_device_prefs()->radio_link;
    click(w.links[MESHCORE_RADIO_LINK_USB]);
    CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_USB &&
          lv_obj_has_state(w.links[MESHCORE_RADIO_LINK_USB], LV_STATE_CHECKED) &&
          !lv_obj_has_state(w.links[MESHCORE_RADIO_LINK_AUTO], LV_STATE_CHECKED));
    CHECK(meshcore_setup_snapshot(&w) && w.note[0] != '\0'); /* the simulator: "On the Tab5: a MeshCore companion…" */
    CHECK(strstr(w.note, "compagnon MeshCore") != NULL);
    /* 0.9.36: BLUETOOTH COMPANION shows the Bluetooth panel. */
    CHECK(w.links[MESHCORE_RADIO_LINK_BLUETOOTH] != NULL && w.ble != NULL && !shown(w.ble));
    CHECK(find_text(w.links[MESHCORE_RADIO_LINK_BLUETOOTH], "COMPAGNON BLUETOOTH") != NULL);
    meshcore_ble_request_t setup_rq;
    while (meshcore_ble_take_request(&setup_rq)) {
    }
    click(w.links[MESHCORE_RADIO_LINK_BLUETOOTH]);
    CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_BLUETOOTH && shown(w.ble));
    /* 0.9.37: and the search is asked at once. */
    CHECK(meshcore_ble_take_request(&setup_rq) && setup_rq.ask == MESHCORE_BLE_ASK_SCAN);
    /* 0.9.38: the PIN keypad stays open in the assistant (top layer) while
     * time passes, and CANCEL closes it. */
    {
        meshcore_ble_status_t sb = {.available = true, .state = MESHCORE_BLE_IDLE, .found_count = 1};
        snprintf(sb.found[0].name, sizeof(sb.found[0].name), "MeshCore-C6L");
        snprintf(sb.found[0].address, sizeof(sb.found[0].address), "E8:F6:0A:F3:66:76");
        meshcore_ble_publish(&sb);
        meshcore_ble_panel_update(w.ble);
        meshcore_ble_panel_snapshot_t sp;
        CHECK(meshcore_ble_panel_snapshot(w.ble, &sp) && sp.found[0] != NULL);
        click(sp.found[0]);
        run_quiet(1200);
        CHECK(meshcore_ble_panel_snapshot(w.ble, &sp) && sp.pin_shown && shown(sp.pad) && shown(sp.cancel));
        click(sp.cancel);
        CHECK(meshcore_ble_panel_snapshot(w.ble, &sp) && !sp.pin_shown && !meshcore_ble_take_request(&setup_rq));
        meshcore_ble_publish(NULL);
    }
    click(w.links[MESHCORE_RADIO_LINK_AUTO]);
    CHECK(meshcore_device_prefs()->radio_link == MESHCORE_RADIO_LINK_AUTO && !shown(w.ble));
    (void)link_before;
    click(w.next);
    /* 0.9.41: Wi-Fi, unavailable here: said, and SKIP goes on. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_WIFI && w.counter_at == 3);
    CHECK(strstr(w.note, "pas disponible") != NULL && !shown(w.wifi_scan) && w.wifi_rows[0] == NULL);
    click(w.skip);
    /* Time zone: AUTOMATIC chosen; a zone of the list, kept at once. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_ZONE && w.counter_at == 4);
    CHECK(lv_obj_has_state(w.zone_auto, LV_STATE_CHECKED) && w.zones[0] != NULL);
    CHECK(find_text(w.zones[1], "Londres, Dublin (GMT/BST)") != NULL);
    click(w.zones[1]);
    CHECK(!meshcore_device_prefs()->timezone_auto && meshcore_device_prefs()->timezone == 1);
    CHECK(lv_obj_has_state(w.zones[1], LV_STATE_CHECKED) && !lv_obj_has_state(w.zone_auto, LV_STATE_CHECKED));
    click(w.zone_auto);
    CHECK(meshcore_device_prefs()->timezone_auto);
    click(w.next);
    /* The node: the radio's name and its preset, changed and sent together. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_NAME && w.radio_ready && shown(w.back));
    CHECK(find_text(sheet, "Ton nœud") != NULL && w.presets != NULL && shown(w.presets));
    CHECK(strcmp(lv_textarea_get_text(w.name_field), meshcore_model_self_name(&model)) == 0);
    int in_use = meshcore_radio_preset_find(meshcore_model_radio(&model));
    size_t other = in_use == 1 ? 0 : 1;
    if (in_use >= 0)
        CHECK(lv_obj_has_state(meshcore_setup_preset((size_t)in_use), LV_STATE_CHECKED));
    lv_obj_send_event(w.name_field, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_keyboard_shown(w.keyboard));
    lv_textarea_set_text(w.name_field, "   ");
    click(w.next); /* empty: stays */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_NAME && strstr(w.note, "31 octets") != NULL);
    lv_textarea_set_text(w.name_field, "T5 Assistant");
    click(meshcore_setup_preset(other));
    CHECK(lv_obj_has_state(meshcore_setup_preset(other), LV_STATE_CHECKED));
    click(w.next);
    run(1500);
    CHECK(strcmp(meshcore_model_self_name(&model), "T5 Assistant") == 0);
    CHECK(meshcore_radio_preset_find(meshcore_model_radio(&model)) == (int)other);
    /* PIN: optional; set here. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_PIN && shown(w.pin_set) && !shown(w.pin_pad));
    CHECK(w.counter_at == 6 && find_text(sheet, "Étape 6 sur 6") != NULL);
    click(w.pin_set);
    CHECK(meshcore_setup_snapshot(&w) && shown(w.pin_pad));
    type_pin(w.pin_pad, "1357");
    type_pin(w.pin_pad, "1357");
    CHECK(meshcore_device_pin_set() && meshcore_device_pin_check("1357"));
    CHECK(meshcore_setup_snapshot(&w) && !shown(w.pin_pad) && strstr(w.note, "Code enregistré") != NULL);
    click(w.next);
    /* Ready: one line per screen; a line goes back to its screen. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_READY && w.counter_at == 0);
    CHECK(find_text(sheet, "Récapitulatif") != NULL && find_text(sheet, "COMMENCER") != NULL);
    CHECK(!shown(w.skip) && !shown(w.skip_all) && shown(w.back));
    CHECK(strncmp(w.summary_text[0], "Langue : English • horloge 24 h", 33) == 0);
    CHECK(strncmp(w.summary_text[2], "Wi-Fi : non connecté", 20) == 0);
    CHECK(strstr(w.summary_text[3], "automatique") != NULL);
    CHECK(strstr(w.summary_text[4], "T5 Assistant") != NULL && strstr(w.summary_text[5], "défini") != NULL);
    CHECK(strstr(w.note, "redémarre CORE5 en English") != NULL);
    for (int i = 0; i < MESHCORE_SETUP_SUMMARY; ++i)
        CHECK(w.summary[i] != NULL && shown(w.summary[i]));
    click(w.summary[3]);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_ZONE);
    click(w.next);
    click(w.skip); /* the node, then the PIN: skipped, nothing sent */
    click(w.skip);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_READY);
    click(w.back);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_PIN);
    click(w.next);
    /* START in English while French is in use: CORE5 restarts. */
    restarts = 0;
    meshcore_device_set_restart_hook(fake_restart);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_READY);
    click(w.next);
    CHECK(meshcore_setup_snapshot(&w) && w.restarting && strstr(w.note, "English") != NULL);
    CHECK(!meshcore_setup_needed() && strcmp(meshcore_device_prefs()->language, "en") == 0);
    run(1600);
    CHECK(restarts == 1);
    run(1000);
    CHECK(restarts == 1);
    lv_obj_delete(sheet);
    CHECK(meshcore_setup_current() == NULL);
    /* SKIP ALL, without a restart: it just closes. */
    meshcore_device_set_restart_hook(NULL);
    CHECK(meshcore_device_pin_change(NULL));
    p = *meshcore_device_prefs();
    p.setup_done = false;
    meshcore_device_set_prefs(&p);
    CHECK(meshcore_setup_open(&model, true) != NULL && meshcore_setup_snapshot(&w));
    click(w.next);
    click(w.skip_all);
    run(50);
    CHECK(meshcore_setup_current() == NULL && !meshcore_setup_needed());
    meshcore_device_set_prefs(&saved);
}

/* 0.9.41: the assistant's Wi-Fi: the networks found, a password for a
 * secured one, joined; then the time zone screen is left out. */
static void test_setup_wifi(void)
{
    static meshcore_wifi_sim_t wsim;
    static meshcore_wifi_memory_t wmem;
    static meshcore_wifi_t wifi;
    memset(&wsim, 0, sizeof(wsim));
    memset(&wmem, 0, sizeof(wmem));
    meshcore_wifi_backend_t wb = meshcore_wifi_sim_backend(&wsim);
    meshcore_wifi_store_t ws = meshcore_wifi_memory_store(&wmem);
    meshcore_wifi_init(&wifi, &wb, &ws, NULL);
    CHECK(meshcore_connectivity_start(&wifi, &model));
    meshcore_prefs_t saved = *meshcore_device_prefs();
    meshcore_prefs_t p = saved;
    p.setup_done = false;
    p.update_check = false; /* online here: no automatic check of new versions */
    meshcore_device_set_prefs(&p);
    lv_obj_t *sheet = meshcore_setup_open(&model, true);
    meshcore_setup_snapshot_t w;
    CHECK(sheet != NULL && meshcore_setup_snapshot(&w) && w.wifi_available && !w.wifi_online && w.counter_of == 6);
    click(w.next);
    click(w.next);
    /* Entering the screen turns the Wi-Fi on and searches. */
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_WIFI && shown(w.wifi_scan));
    CHECK(meshcore_wifi_status(&wifi)->enabled);
    run(2500);
    CHECK(meshcore_setup_snapshot(&w) && w.wifi_rows[0] != NULL && w.wifi_rows[3] != NULL && w.wifi_rows[4] == NULL);
    CHECK(strncmp(w.wifi_row_text[0], "Core5-Atelier", 13) == 0 && strstr(w.wifi_row_text[0], "sécurisé") != NULL);
    CHECK(strstr(w.note, "Touche ton réseau") != NULL && w.wifi_password == NULL);
    /* Secured, not remembered: the password field and the keyboard. */
    click(w.wifi_rows[0]);
    CHECK(meshcore_setup_snapshot(&w) && w.wifi_password != NULL && w.wifi_connect != NULL);
    CHECK(meshcore_keyboard_shown(w.keyboard) && strstr(w.note, "mot de passe") != NULL);
    CHECK(!shown(lv_obj_get_parent(w.wifi_rows[0])) && find_text(w.wifi_scan, "AUTRES RÉSEAUX") != NULL);
    {   /* the field stays above the keyboard */
        lv_area_t fa, ka;
        lv_obj_update_layout(sheet);
        lv_obj_get_coords(w.wifi_password, &fa);
        lv_obj_get_coords(w.keyboard, &ka);
        CHECK(fa.y2 <= ka.y1);
    }
    click(w.wifi_scan); /* AUTRES RÉSEAUX: back to the list */
    CHECK(meshcore_setup_snapshot(&w) && w.wifi_password == NULL && shown(lv_obj_get_parent(w.wifi_rows[0])));
    CHECK(!meshcore_keyboard_shown(w.keyboard));
    click(w.wifi_rows[0]);
    CHECK(meshcore_setup_snapshot(&w) && w.wifi_password != NULL);
    lv_textarea_set_text(w.wifi_password, "court");
    click(w.wifi_connect);
    CHECK(meshcore_setup_snapshot(&w) && strstr(w.note, "8 à 63") != NULL && w.wifi_password != NULL);
    lv_textarea_set_text(w.wifi_password, MESHCORE_WIFI_SIM_PASSWORD);
    click(w.wifi_connect);
    CHECK(meshcore_setup_snapshot(&w) && w.wifi_password == NULL && !meshcore_keyboard_shown(w.keyboard));
    run(3000);
    CHECK(meshcore_setup_snapshot(&w) && w.wifi_online && strstr(w.note, "Connecté") != NULL);
    CHECK(strstr(w.wifi_row_text[0], "connecté") != NULL);
    /* Five screens now: the zone follows the position. */
    CHECK(w.counter_at == 3 && w.counter_of == 5);
    click(w.next);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_NAME && w.counter_at == 4);
    click(w.back);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_WIFI);
    click(w.next);
    click(w.skip);
    click(w.skip);
    CHECK(meshcore_setup_snapshot(&w) && w.step == MESHCORE_SETUP_READY);
    CHECK(strstr(w.summary_text[2], "connecté à Core5-Atelier") != NULL);
    CHECK(w.summary_step[3] == MESHCORE_SETUP_WIFI); /* the zone line: no zone screen */
    click(w.skip_all); /* hidden on Ready: nothing happens */
    CHECK(meshcore_setup_current() != NULL);
    lv_obj_delete(sheet);
    CHECK(meshcore_setup_current() == NULL);
    meshcore_wifi_disconnect(&wifi);
    meshcore_connectivity_step();
    meshcore_connectivity_stop();
    meshcore_wifi_deinit(&wifi);
    meshcore_map_set_network(false);
    meshcore_model_set_wifi(&model, MESHCORE_WIFI_OFF, false, 0);
    meshcore_device_set_prefs(&saved);
}

/* The curve itself: drawn on a display that renders (0.9.8). */
static void test_battery_curve(void)
{
    static uint16_t band[1280 * 36];
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    /* Its refresh timer kept: lv_refr_now() draws through it. */
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, band, NULL, sizeof(band), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_nothing);
    meshcore_device_set_clock_hook(fake_clock);
    fake_epoch = MIDNIGHT + 8 * 3600;
    for (int i = 0; i < 12; ++i, fake_epoch += 300)
        meshcore_device_battery(true, (uint8_t)(90 - i), i >= 8, i >= 8); /* on the cable at the end */
    lv_obj_t *view = meshcore_battery_view_create(lv_display_get_screen_active(display), false);
    CHECK(view != NULL);
    lv_obj_update_layout(view);
    lv_refr_now(display);
    meshcore_battery_view_snapshot_t bv;
    CHECK(meshcore_battery_view_snapshot(view, &bv) && bv.points >= 12 && bv.curve != NULL);
    CHECK(strcmp(bv.now, "79 % • en charge") == 0 && strcmp(bv.left, "Autonomie : sur le câble") == 0);
    lv_obj_delete(view);
    meshcore_device_set_clock_hook(NULL);
    lv_display_delete(display);
}

/* 0.9.15: the two memory gauges, from a fake Tab5. */
static meshcore_device_memory_t fake_memory;
static bool read_fake_memory(meshcore_device_memory_t *out)
{
    *out = fake_memory;
    return true;
}

static void test_memory_view(int32_t width, int32_t height)
{
    char t[24];
    meshcore_memory_view_size(0, t, sizeof(t));
    CHECK(strcmp(t, "0 Ko") == 0);
    meshcore_memory_view_size(168U * 1024U, t, sizeof(t));
    CHECK(strcmp(t, "168 Ko") == 0);
    meshcore_memory_view_size(23580ULL * 1024U, t, sizeof(t));
    CHECK(strcmp(t, "23,0 Mo") == 0);
    meshcore_memory_view_size(60906ULL * 1024U * 1024U, t, sizeof(t));
    CHECK(strcmp(t, "59,4 Go") == 0);

    static uint16_t band[1280 * 36];
    lv_display_t *display = lv_display_create(width, height);
    CHECK(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, band, NULL, sizeof(band), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_nothing);
    memset(&fake_memory, 0, sizeof(fake_memory));
    fake_memory.ram = (meshcore_space_t){168U * 1024U, 512U * 1024U};
    fake_memory.ram_lowest = 91U * 1024U;
    fake_memory.psram = (meshcore_space_t){23580ULL * 1024U, 32533ULL * 1024U};
    fake_memory.card = (meshcore_space_t){50ULL << 30, 60906ULL << 20};
    meshcore_device_set_memory_hook(read_fake_memory);
    unsigned int timers = timer_count();
    lv_obj_t *view = meshcore_memory_view_create(lv_display_get_screen_active(display), width < 640);
    CHECK(view != NULL && timer_count() == timers + 1);
    lv_obj_update_layout(view);
    lv_refr_now(display);
    meshcore_memory_view_snapshot_t mv;
    CHECK(meshcore_memory_view_snapshot(view, &mv) && mv.device_rings == 2 && mv.card_present);
    CHECK(mv.ram_free_pct == 32 && mv.card_free_pct == 84);
    CHECK(strcmp(mv.ram, "RAM interne : 168 Ko libres sur 512 Ko (au plus bas 91 Ko)") == 0);
    CHECK(strcmp(mv.psram, "PSRAM : 23,0 Mo libres sur 31,7 Mo") == 0);
    CHECK(strcmp(mv.flash, "Stockage interne : inutilisé (il sert quand la Tab5 démarre sans microSD)") == 0);
    CHECK(strcmp(mv.card_line, "50,0 Go libres sur 59,4 Go") == 0);
    CHECK(lv_obj_get_width(mv.device) > 0 && lv_obj_get_height(mv.card) > 0);
    /* Hidden, then shown again: read at once, without waiting 10 s. */
    lv_obj_set_hidden(view, true);
    run(1100);
    fake_memory.ram.free = 256U * 1024U;
    run(1100);
    CHECK(meshcore_memory_view_snapshot(view, &mv) && mv.ram_free_pct == 32); /* not while hidden */
    lv_obj_set_hidden(view, false);
    run(1100);
    CHECK(meshcore_memory_view_snapshot(view, &mv) && mv.ram_free_pct == 50);
    /* Without a card: the internal storage, a third ring; the card empty. */
    fake_memory.card = (meshcore_space_t){0, 0};
    fake_memory.flash = (meshcore_space_t){3500U * 1024U, 3968U * 1024U};
    fake_memory.ram.free = 40U * 1024U; /* less than 15 %: pink */
    meshcore_memory_view_refresh(view);
    lv_refr_now(display);
    CHECK(meshcore_memory_view_snapshot(view, &mv) && mv.device_rings == 3 && !mv.card_present && mv.card_free_pct == 0);
    CHECK(strcmp(mv.flash, "Stockage interne : 3,4 Mo libres sur 3,8 Mo") == 0);
    CHECK(strcmp(mv.card_line, "Pas de microSD") == 0 && mv.ram_free_pct == 7);
    /* Nothing measured at all: no division, dashes. */
    memset(&fake_memory, 0, sizeof(fake_memory));
    meshcore_memory_view_refresh(view);
    lv_refr_now(display);
    CHECK(meshcore_memory_view_snapshot(view, &mv) && mv.ram_free_pct == 0 && strcmp(mv.ram, "RAM interne : non mesurée") == 0);
    lv_obj_delete(view);
    CHECK(timer_count() == timers);
    meshcore_device_set_memory_hook(NULL);
    lv_display_delete(display);
}

/* 0.9.47 (Tab5, 18/12: a white flash on the screensaver at each minute):
 * under the sleep screen or the lock, the app beneath is not drawn any more;
 * it is again once uncovered. On a display that renders. */
static void test_covered_app(void)
{
    static uint16_t band[1280 * 36];
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, band, NULL, sizeof(band), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_nothing);
    CHECK(meshcore_device_attach(display));
    lv_obj_t *probe = lv_obj_create(lv_display_get_screen_active(display));
    unsigned int drawn = 0;
    lv_obj_add_event_cb(probe, count_draws, LV_EVENT_DRAW_MAIN, &drawn);
    lv_refr_now(display);
    CHECK(drawn > 0 && meshcore_device_app_drawn()); /* awake: drawn */
    meshcore_device_snapshot_t dev;
    meshcore_device_sleep_now();
    CHECK(meshcore_device_snapshot(&dev) && dev.asleep && !meshcore_device_app_drawn());
    lv_refr_now(display);
    drawn = 0;
    lv_obj_invalidate(probe);   /* the app changes beneath */
    lv_obj_invalidate(dev.sleep); /* the minute redraws the screensaver */
    lv_refr_now(display);
    CHECK(drawn == 0);
    lv_obj_send_event(dev.sleep, LV_EVENT_PRESSED, NULL); /* woken: drawn again whole */
    CHECK(meshcore_device_app_drawn());
    lv_refr_now(display);
    CHECK(drawn > 0);
    meshcore_device_lock_now(); /* the lock hides it all too */
    CHECK(meshcore_device_snapshot(&dev) && dev.locked && !meshcore_device_app_drawn());
    lv_refr_now(display);
    drawn = 0;
    lv_obj_invalidate(dev.lock);
    lv_refr_now(display);
    CHECK(drawn == 0);
    if (!meshcore_device_pin_set()) {
        lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL); /* a double touch unlocks */
        lv_obj_send_event(dev.lock, LV_EVENT_CLICKED, NULL);
        CHECK(meshcore_device_snapshot(&dev) && !dev.locked && meshcore_device_app_drawn());
        lv_refr_now(display);
        CHECK(drawn > 0);
        meshcore_device_lock_now();
    }
    /* The display goes while covered: nothing left behind. */
    lv_obj_delete(probe);
    lv_display_delete(display);
    CHECK(meshcore_device_app_drawn());
}

static void test_screen(int32_t width, int32_t height)
{
    lv_display_t *display = lv_display_create(width, height);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    bool compact = width < 640;
    unsigned int timers = timer_count();
    CHECK(meshcore_device_attach(display));
    CHECK(meshcore_device_attach(display)); /* again: nothing new */
    CHECK(timer_count() == timers + 2); /* 1.0.9: + the screensaver beam (idle unless the radar shows) */
    nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    settings = meshcore_navigation_get_settings(nav);
    CHECK(nav && settings);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 3));
    CHECK(meshcore_navigation_bind_model(nav, &model));
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS));
    run(1400);
    lv_obj_update_layout(nav);
    { /* 0.9.49: what is learned of a repeater, in the Tab5's memory (here the test card);
       * 0.9.53 (issue #6): at most every 30 s, never inside the radio reading */
        uint8_t key[6] = {0x86, 0xFE, 0x2E, 1, 2, 3};
        char path[300];
        snprintf(path, sizeof(path), "%s/core5/config/nodes.txt", meshcore_device_internal_storage());
        run(MESHCORE_NAVIGATION_SAVE_MS + 1100U); /* what the start learned: written */
        remove(path);
        meshcore_node_details_t *e = meshcore_model_details_edit(&model, key, true);
        CHECK(e != NULL);
        snprintf(e->owner, sizeof(e->owner), "Pierre");
        meshcore_model_details_changed(&model, key);
        CHECK(!meshcore_storage_is_file(path)); /* not from the change itself */
        for (int i = 0; i < 50; ++i) /* a burst of changes: still nothing written */
            meshcore_model_details_changed(&model, key);
        CHECK(!meshcore_storage_is_file(path));
        run(MESHCORE_NAVIGATION_SAVE_MS + 1100U);
        CHECK(meshcore_storage_is_file(path));
        meshcore_model_clear_details(&model); /* none left: the file goes, at the next write */
        CHECK(meshcore_storage_is_file(path));
        meshcore_navigation_save_now(nav);
        CHECK(!meshcore_storage_is_file(path));
    }

    test_display(compact);
    test_mesh();
    test_bluetooth();
    test_tools();
    test_backlight_test();
    test_gps();
    test_update();
    test_v098();
    test_wipe();
    test_setup();
    test_setup_wifi();
    lv_obj_update_layout(nav);
    for (int f = -1; f < MESHCORE_OPTIONS_CATEGORIES; ++f) { /* every page fits, whatever was changed */
        CHECK(meshcore_settings_open(settings, f));
        lv_obj_update_layout(nav);
        check_tree(settings);
    }

    lv_obj_delete(nav);
    /* The display goes: the overlays and their timer with it. */
    lv_display_delete(display);
    meshcore_device_snapshot_t dev;
    CHECK(meshcore_device_snapshot(&dev) && dev.sleep == NULL && dev.lock == NULL && !dev.night && dev.veil == 0);
    CHECK(timer_count() == timers);
}

int main(void)
{
    setenv("TZ", "UTC0", 1); /* the scheduled Ne pas déranger at known hours */
    tzset();
    lv_init();
    lv_tick_set_cb(clock_now);
    snprintf(card, sizeof(card), "/tmp/meshcore-device-XXXXXX");
    CHECK(mkdtemp(card) != NULL);
    meshcore_device_set_storage(card);
    /* These tests were written for the French set-up: AZERTY, 24 h. Since
     * 0.9.9 the defaults are American (QWERTY, 12 h): set as a user would. */
    meshcore_prefs_t legacy = *meshcore_device_prefs();
    legacy.layout = MESHCORE_LAYOUT_AZERTY;
    legacy.clock_24h = true;
    meshcore_device_set_prefs(&legacy);
    static const meshcore_http_transport_t releases = {"test", false, releases_get, NULL, NULL};
    meshcore_update_settings_set_transport(&releases); /* Options > Mise à jour: RECHERCHER */
    test_screen(1280, 720);
    test_screen(320, 480);
    test_screen(1024, 576); /* smaller landscape screen (layout kept from 0.9.0) */
    test_keyboard_redraw();
    test_battery_curve();
    test_covered_app();
    test_memory_view(1280, 720);
    test_memory_view(320, 480);
    test_taps();
    test_keyboard_ascii();
    meshcore_update_settings_shutdown();
    meshcore_device_set_storage(NULL);
    CHECK(meshcore_storage_remove_tree(card));
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_deinit();
    puts("Options 1a: theme, night filter, backlight, keyboard letters, 12/24 h, time, sleep and lock, radio editor, "
         "auto-add, purge, Bluetooth, backup, restore, logs, reset and update passed");
    return EXIT_SUCCESS;
}
