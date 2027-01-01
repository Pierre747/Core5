#include "meshcore_device_settings.h"
#include "app/meshcore_attr.h"
#include "app/meshcore_quick_replies.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_lang.h"
#include "app/meshcore_cjk_file.h"
#include "meshcore_cjk_font.h"
#include "app/meshcore_backup.h"
#include "app/meshcore_backlight_test.h"
#include "app/meshcore_log_export.h"
#include "app/meshcore_logbook.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_trace.h"
#include "app/meshcore_update.h"
#include "app/meshcore_version.h"
#include "meshcore_connectivity.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_map.h"
#include "meshcore_pinpad.h"
#include "meshcore_statusbar.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_wipe_sheet.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define CONFIRM_MS 4000U
/* The update check (0.8.1): one for the program, its thread outlives the
 * screens; a result is shown by the section that asked. */
static meshcore_update_check_t updates MESHCORE_PSRAM_BSS;
static bool updates_ready;
/* Automatic check (0.9.0): when it last ran (lv tick), whether it ever did,
 * the version already announced, and who shows the banner. */
static uint32_t auto_last_ms;
static bool auto_ran;
static char auto_told[24]; /* as meshcore_update_release_t.tag */
static char available_tag[24]; /* 0.9.29: a newer version found, "" when none */
static bool available_beta;     /* it is a pre-release */
static bool net_was;            /* Internet seen at the last tick */
static uint32_t net_since;      /* when it came */
static void (*auto_notice)(void *, const char *, bool);
static void *auto_notice_context;
/* Language packs (0.9.9): one download at a time for the program, its
 * thread outlives the screens like the update check's. */
static meshcore_lang_download_t lang_download MESHCORE_PSRAM_BSS;
static bool lang_download_ready;
/* 0.9.22: the logs sent over USB, one export at a time for the program. */
static meshcore_log_export_t log_export MESHCORE_PSRAM_BSS;
static bool log_export_ready;
#define TICK_MS 300U

typedef enum { DISPLAY, BLUETOOTH, TOOLS, UPDATE } kind_t;

typedef struct {
    kind_t kind;
    bool compact;
    lv_obj_t *holder;
    lv_timer_t *timer;
    meshcore_model_t *model; /* borrowed (tools) */
    /* display */
    lv_obj_t *palette[MESHCORE_PALETTE_COUNT], *palette_note, *palette_restart; /* 1.0.7: colours, at start */
    lv_obj_t *theme[2], *sound, *volume, *volume_text, *touch_sound, *sound_test, *layout[3], *language_note,
        *clock_24h, *zone_less, *zone_more, *zone, *time_auto, *time_row, *hour_less, *hour_more, *minute_less,
        *minute_more, *time, *set_time, *backlight, *backlight_text, *backlight_less, *backlight_more, *sleep_less, *sleep_more, *sleep, *lock_less,
        *lock_more, *lock, *saver, *off_row, *off_less, *off_more, *off;
    lv_obj_t *animations; /* 0.9.42 */
    lv_obj_t *saver_row, *saver_style[MESHCORE_SAVER_STYLES]; /* 1.0.9: CLOCK, RADAR, WATCH BOARD */
    /* 1.0.12: automatic night vision (OFF, HOURS, SUN), its hours, a note. */
    lv_obj_t *night_auto[MESHCORE_NIGHT_AUTO_MODES], *night_times, *night_from_less, *night_from, *night_from_more,
        *night_to_less, *night_to, *night_to_more, *night_note;
    uint32_t night_seen; /* theme and schedule shown: the schedule may switch night vision by itself */
    int hour, minute; /* time being set by hand */
    /* 0.9.9: languages, English then the packs (card, then repository). */
    meshcore_lang_entry_t langs[MESHCORE_LANG_MAX];
    unsigned int lang_count;
    lv_obj_t *lang_pick[MESHCORE_LANG_MAX], *lang_get[MESHCORE_LANG_MAX], *restart;
    bool lang_waiting; /* a download asked from here is running */
    bool lang_reload;  /* the pack in use was updated (0.9.16): a restart applies it */
    char lang_message[160];
    lv_obj_t *cjk_get; /* 1.0.9: the full set of Chinese characters */
    bool cjk_stored;   /* its file is on the storage (in use, or at the next start) */
    /* 0.9.8: automatic time zone; PIN code and its sheet. */
    lv_obj_t *tz_auto, *tz_note, *pin, *pin_change, *pin_note, *pin_sheet, *pin_pad;
    lv_obj_t *wipe, *wipe_note; /* 0.9.21: emergency wipe, a long press */
    lv_obj_t *text_size[2], *text_note, *text_restart; /* 0.9.26: large text, at the next start */
    int pin_step, pin_goal;
    char pin_first[MESHCORE_PIN_MAX + 1];
    /* Bluetooth */
    lv_obj_t *bt, *bt_scan, *bt_status, *bt_paired_box, *bt_found_box, *bt_paired_head, *bt_found_head;
    lv_obj_t *bt_found[MESHCORE_BT_MAX_FOUND], *bt_pair[MESHCORE_BT_MAX_FOUND];
    lv_obj_t *bt_paired[MESHCORE_BT_MAX_PAIRED], *bt_forget[MESHCORE_BT_MAX_PAIRED];
    unsigned int bt_found_rows, bt_paired_rows;
    char bt_seen[512]; /* what the lists show, to rebuild only on a change */
    /* tools */
    lv_obj_t *info, *reset, *export_backup, *restore, *backup_status, *logs, *logs_status, *card_recover, *card_status;
    lv_obj_t *logs_usb, *logs_erase; /* 0.9.24: ERASE THE SENT LOGS, after a send */
    lv_obj_t *backup_usb;            /* 0.9.51: the backups over USB, for a Tab5 without a microSD */
    bool backup_sending;
    lv_obj_t *report_qr;             /* 0.9.26: the report page, to open on a phone or a computer */
    bool logs_sending;
    uint32_t logs_erase_at;
    char card_note[96]; /* the last RÉCUPÉRER, shown under the summary */
    uint32_t reset_at, restore_at;
    /* 1.1.7: the backlight test (a light sheet on the top layer, its steps) */
    lv_obj_t *light_test, *light_status, *light_sheet, *light_big, *light_small;
    lv_timer_t *light_timer;
    uint32_t light_from;
    int light_step; /* shown now, -1 none */
    /* What needs the microSD or a heap walk is read when the section comes
     * into view, after an action, and the memory line every 10 s: on the
     * Tab5 each read blocks the interface (0.3.7: Options sluggish). */
    uint32_t info_at; /* 0: due */
    bool card_known, card, backup_any, was_visible;
    unsigned int card_generation; /* meshcore_device_card_generation() when card_known was set */
    /* update */
    lv_obj_t *check, *update_status, *auto_check, *beta;
    /* 0.9.20: installing over Wi-Fi. offer: the newer release found, with
     * an image the Tab5 may install; installing: a download under way. */
    lv_obj_t *install, *install_status, *install_bar; /* 0.9.22: a bar that fills */
    int install_pct, install_text_pct;                /* shown now; -1 none */
    meshcore_release_t offer;
    bool offered, installing, install_done, restart_pending;
    bool power_told, stop_asked; /* 0.9.33: the battery said why; a stop asked */
    uint32_t install_at, restart_at;
    bool checking;
    bool auto_run; /* the check under way is the automatic one */
    /* Its sections, which Options may move to other pages (0.7.0): the
     * holder is in view when one of them is. */
    lv_obj_t *sections[10];
} holder_t;

static void show(lv_obj_t *o, bool visible)
{
    if (o == NULL) return;
    lv_obj_set_hidden(o, !visible);
}

static holder_t *state(lv_obj_t *holder) { return holder ? lv_obj_get_user_data(holder) : NULL; }

static holder_t *the_update; /* the one Update section (meshcore_update_settings_reset_install) */

static void holder_deleted(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != obj)
        return;
    holder_t *h = lv_obj_get_user_data(obj);
    if (h == NULL)
        return;
    if (h->timer != NULL)
        lv_timer_delete(h->timer);
    if (h->pin_sheet != NULL) /* on the top layer: it goes with its holder */
        lv_obj_delete(h->pin_sheet);
    if (h->light_timer != NULL) /* 1.1.7: a test under way ends with the page */
        lv_timer_delete(h->light_timer);
    if (h->light_sheet != NULL) {
        lv_obj_delete(h->light_sheet);
        (void)meshcore_device_backlight_test(0, 0);
    }
    memset(h->pin_first, 0, sizeof(h->pin_first));
    if (the_update == h)
        the_update = NULL;
    lv_obj_set_user_data(obj, NULL);
    lv_free(h);
}

static holder_t *new_holder(lv_obj_t *column, kind_t kind, bool compact)
{
    holder_t *h = column ? lv_zalloc(sizeof(*h)) : NULL;
    if (h == NULL)
        return NULL;
    h->holder = lv_obj_create(column);
    if (h->holder == NULL || lv_obj_add_event_cb(h->holder, holder_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        if (h->holder != NULL)
            lv_obj_delete(h->holder);
        lv_free(h);
        return NULL;
    }
    lv_obj_set_user_data(h->holder, h);
    h->kind = kind;
    h->compact = compact;
    meshcore_ui_surface(h->holder);
    lv_obj_set_size(h->holder, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(h->holder, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(h->holder, compact ? 3 : 10, 0);
    return h;
}

static lv_obj_t *fail(holder_t *h, const char *what)
{
    LV_LOG_ERROR("Options: cannot build %s", what);
    if (h != NULL && h->holder != NULL)
        lv_obj_delete(h->holder); /* frees h */
    return NULL;
}

static void remember_sections(holder_t *h)
{
    uint32_t n = lv_obj_get_child_count(h->holder);
    for (uint32_t i = 0; i < n && i < sizeof(h->sections) / sizeof(h->sections[0]); ++i)
        h->sections[i] = lv_obj_get_child(h->holder, (int32_t)i);
}

static meshcore_prefs_t prefs_copy(void) { return *meshcore_device_prefs(); }

/* ---- Affichage et verrouillage -------------------------------------------------------- */

/* ---- Langue (0.9.9) -------------------------------------------------------------------- */

static void language_clicked(lv_event_t *e);
static void refresh_display(holder_t *h);

static const char *download_text(meshcore_lang_state_t s)
{
    switch (s) {
    case MESHCORE_LANG_RUNNING: return _("Downloading…");
    case MESHCORE_LANG_NO_CARD: return _("Download failed: no microSD, or it cannot be written.");
    case MESHCORE_LANG_NOT_FOUND: return _("Download failed: this pack is not in the CORE5 repository.");
    case MESHCORE_LANG_BAD_PACK: return _("Download refused: the file is not a valid pack of this language.");
    case MESHCORE_LANG_FAILED: return _("Download failed: no Internet access or no answer.");
    default: return "";
    }
}

static bool cjk_file_stored(void)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    return meshcore_cjk_file_path(meshcore_device_storage(), path, sizeof(path)) && meshcore_storage_is_file(path);
}

static void refresh_language(holder_t *h, const meshcore_prefs_t *p)
{
    unsigned int chosen = 0;
    for (unsigned int i = 0; i < h->lang_count; ++i) {
        const meshcore_lang_entry_t *l = &h->langs[i];
        if (strcmp(l->code, p->language) == 0)
            chosen = i;
        lv_obj_set_hidden(h->lang_pick[i], !(l->on_card || l->built_in)); /* 0.9.26: built in */
        /* 0.9.16: a pack on the card can be fetched again, with the texts
         * of the newer versions. */
        lv_obj_set_hidden(h->lang_get[i], !l->downloadable);
        char label[MESHCORE_I18N_NAME_SIZE + 24];
        /* 1.0.9: greyed while the pack in use already has this CORE5's
         * texts; it lights up only when there is something to fetch. */
        bool have = l->on_card || l->built_in, current = have && l->current && !meshcore_lang_test_outdated_on();
        if (current)
            snprintf(label, sizeof(label), _("%s UP TO DATE"), l->name);
        else
            snprintf(label, sizeof(label), have ? _("UPDATE %s") : _("GET %s"), l->name);
        meshcore_form_set_button(h->lang_get[i], label);
        lv_obj_set_state(h->lang_get[i], LV_STATE_DISABLED, current || h->lang_waiting || !lang_download_ready ||
                                                                meshcore_device_storage()[0] == '\0');
    }
    meshcore_form_choose(h->lang_pick, h->lang_count, chosen);
    /* The pack is read at start: a new choice waits for a restart. */
    bool pending = strcmp(p->language, meshcore_i18n_code()) != 0;
    lv_obj_set_hidden(h->restart, !(pending || h->lang_reload) || !meshcore_device_can_restart());
    char note[640];
    int n = snprintf(note, sizeof(note), _("In use: %s. A pack lives on the microSD (core5/lang); a new language applies after a restart."),
                     meshcore_i18n_name());
    if (pending && n > 0 && (size_t)n < sizeof(note))
        n += snprintf(note + n, sizeof(note) - (size_t)n, "%s",
                      meshcore_device_can_restart() ? _(" Restart to switch.") : _(" Restart CORE5 to switch."));
    /* A pack older than this CORE5: its newest texts are still in English. */
    const char *made_for = meshcore_i18n_version();
    if (strcmp(meshcore_i18n_code(), "en") != 0 && meshcore_i18n_version_compare(made_for, MESHCORE_CORE5_TEXTS_VERSION) < 0 &&
        n > 0 && (size_t)n < sizeof(note)) {
        n += snprintf(note + n, sizeof(note) - (size_t)n, "\n");
        if (n > 0 && (size_t)n < sizeof(note))
            n += made_for[0] != '\0'
                     ? snprintf(note + n, sizeof(note) - (size_t)n,
                                _("The %s pack was made for CORE5 %s and this is %s: the newest texts stay in English. UPDATE fetches the current pack."),
                                meshcore_i18n_name(), made_for, MESHCORE_CORE5_VERSION)
                     : snprintf(note + n, sizeof(note) - (size_t)n,
                                _("The %s pack is older than CORE5 %s: the newest texts stay in English. UPDATE fetches the current pack."),
                                meshcore_i18n_name(), MESHCORE_CORE5_VERSION);
    }
    /* 1.0.9: the full set of Chinese characters, read at start. */
    uint32_t cjk_in_use = meshcore_cjk_font_chars();
    meshcore_form_set_button(h->cjk_get, cjk_in_use > 0 ? _("CHINESE CHARACTERS INSTALLED")
                                         : h->cjk_stored ? _("CHINESE CHARACTERS DOWNLOADED")
                                                         : _("GET CHINESE CHARACTERS"));
    lv_obj_set_state(h->cjk_get, LV_STATE_DISABLED, cjk_in_use > 0 || h->cjk_stored || h->lang_waiting ||
                                                        !lang_download_ready || meshcore_device_storage()[0] == '\0');
    if (n > 0 && (size_t)n < sizeof(note)) {
        if (cjk_in_use > 0)
            n += snprintf(note + n, sizeof(note) - (size_t)n, "\n");
        if (cjk_in_use > 0 && n > 0 && (size_t)n < sizeof(note))
            n += snprintf(note + n, sizeof(note) - (size_t)n, _("%u more Chinese characters in use, for names and messages."),
                          (unsigned)cjk_in_use);
        else if (!h->cjk_stored)
            n += snprintf(note + n, sizeof(note) - (size_t)n, "\n%s",
                          _("Chinese names and messages: GET CHINESE CHARACTERS adds the 3,000 most common ones (about "
                            "0.9 MB, on the microSD or in the Tab5's memory), used after a restart."));
    }
    if (h->lang_message[0] != '\0' && n > 0 && (size_t)n < sizeof(note))
        snprintf(note + n, sizeof(note) - (size_t)n, "\n%s", h->lang_message);
    meshcore_form_set(h->language_note, note);
}

static void language_list(holder_t *h)
{
    h->lang_count = (unsigned int)meshcore_lang_list(meshcore_device_storage(), h->langs, MESHCORE_LANG_MAX);
}

static bool language_section(holder_t *h, lv_obj_t *sec, lv_obj_t *row)
{
    bool c = h->compact;
    language_list(h);
    lv_obj_t *get_row = meshcore_form_row(sec, c);
    if (get_row == NULL)
        return false;
    /* Every language listed gets both buttons, shown as the card allows:
     * a download only changes which one is visible. */
    for (unsigned int i = 0; i < h->lang_count; ++i) {
        char label[MESHCORE_I18N_NAME_SIZE + 24];
        snprintf(label, sizeof(label), _("GET %s"), h->langs[i].name);
        if ((h->lang_pick[i] = meshcore_form_button(row, h->langs[i].name, false, c, language_clicked, h)) == NULL ||
            (h->lang_get[i] = meshcore_form_button(get_row, label, false, c, language_clicked, h)) == NULL)
            return false;
    }
    h->cjk_stored = cjk_file_stored();
    lv_obj_t *cjk_row = meshcore_form_row(sec, c);
    if (cjk_row == NULL ||
        (h->cjk_get = meshcore_form_button(cjk_row, _("GET CHINESE CHARACTERS"), false, c, language_clicked, h)) == NULL)
        return false;
    return (h->language_note = meshcore_form_text(sec, "", true, 0x81758E, true, c)) != NULL &&
           (h->restart = meshcore_form_button(sec, _("RESTART"), true, c, language_clicked, h)) != NULL;
}

static void language_clicked(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    if (t == h->restart) {
        meshcore_device_restart("RESTART, Keyboard and language");
        return;
    }
    if (t == h->cjk_get) {
        if (!h->lang_waiting && meshcore_lang_download_font_start(&lang_download, meshcore_device_storage())) {
            h->lang_waiting = true;
            snprintf(h->lang_message, sizeof(h->lang_message), "%s", download_text(MESHCORE_LANG_RUNNING));
        } else if (!h->lang_waiting) {
            snprintf(h->lang_message, sizeof(h->lang_message), "%s", download_text(MESHCORE_LANG_FAILED));
        }
        refresh_display(h);
        return;
    }
    for (unsigned int i = 0; i < h->lang_count; ++i) {
        if (t == h->lang_pick[i]) {
            meshcore_prefs_t p = prefs_copy();
            snprintf(p.language, sizeof(p.language), "%s", h->langs[i].code);
            meshcore_device_set_prefs(&p);
            h->lang_message[0] = '\0';
        } else if (t == h->lang_get[i] && !h->lang_waiting) {
            if (meshcore_lang_download_start(&lang_download, meshcore_device_storage(), h->langs[i].code)) {
                h->lang_waiting = true;
                snprintf(h->lang_message, sizeof(h->lang_message), "%s", download_text(MESHCORE_LANG_RUNNING));
            } else {
                snprintf(h->lang_message, sizeof(h->lang_message), "%s", download_text(MESHCORE_LANG_FAILED));
            }
        }
    }
    refresh_display(h);
}

/* Display holder timer: follows a download asked from it. */
static void display_tick(lv_timer_t *timer)
{
    holder_t *h = lv_timer_get_user_data(timer);
    /* 1.0.12: night vision switched by the schedule (or the quick button)
     * while this page shows: NORMAL and NIGHT VISION follow. */
    const meshcore_prefs_t *p = meshcore_device_prefs();
    uint32_t seen = 1U | (uint32_t)p->theme << 1 | (uint32_t)p->night_auto << 3 | p->night_from << 6 | p->night_to << 17;
    if (h->night_auto[0] != NULL && seen != h->night_seen) {
        h->night_seen = seen;
        refresh_display(h);
    }
    if (!h->lang_waiting)
        return;
    meshcore_lang_result_t r = meshcore_lang_download_result(&lang_download);
    if (r.state == MESHCORE_LANG_RUNNING)
        return;
    h->lang_waiting = false;
    if (strcmp(r.code, MESHCORE_LANG_FONT_CODE) == 0) { /* 1.0.9 */
        char line[96];
        if (r.state == MESHCORE_LANG_DONE) {
            h->cjk_stored = true;
            h->lang_reload = true;
            snprintf(h->lang_message, sizeof(h->lang_message),
                     _("Chinese characters downloaded: %u characters. Restart to use them."), r.taken);
            snprintf(line, sizeof(line), "Chinese characters downloaded: %u", r.taken);
        } else {
            snprintf(h->lang_message, sizeof(h->lang_message), "%s",
                     r.state == MESHCORE_LANG_BAD_PACK ? _("Download refused: the file is not a CORE5 font.")
                                                       : download_text(r.state));
            snprintf(line, sizeof(line), "Chinese characters not downloaded (state %d, HTTP %d)", (int)r.state,
                     r.http_status);
        }
        meshcore_logbook_add("options", line);
        refresh_display(h);
        return;
    }
    if (r.state == MESHCORE_LANG_DONE) {
        bool had = false;
        for (unsigned int i = 0; i < h->lang_count; ++i)
            had = had || (strcmp(h->langs[i].code, r.code) == 0 && h->langs[i].on_card);
        if (!had)
            snprintf(h->lang_message, sizeof(h->lang_message), _("Pack %s downloaded: %u texts. Choose it, then restart."),
                     r.code, r.taken);
        else if (strcmp(r.code, meshcore_i18n_code()) == 0) { /* the language in use: read again at start */
            h->lang_reload = true;
            snprintf(h->lang_message, sizeof(h->lang_message), _("Pack %s updated: %u texts. Restart to use them."), r.code,
                     r.taken);
        } else
            snprintf(h->lang_message, sizeof(h->lang_message), _("Pack %s updated: %u texts."), r.code, r.taken);
        char line[96];
        snprintf(line, sizeof(line), "language pack %s downloaded: %u texts, %u set aside", r.code, r.taken, r.refused);
        meshcore_logbook_add("options", line);
        for (unsigned int i = 0; i < h->lang_count; ++i) /* the same buttons: one more on the card */
            if (strcmp(h->langs[i].code, r.code) == 0) {
                h->langs[i].on_card = true;
                h->langs[i].current = meshcore_lang_current(meshcore_device_storage(), r.code); /* 1.0.9 */
            }
    } else {
        snprintf(h->lang_message, sizeof(h->lang_message), "%s", download_text(r.state));
        char line[96];
        snprintf(line, sizeof(line), "language pack %s not downloaded (state %d, HTTP %d)", r.code, (int)r.state, r.http_status);
        meshcore_logbook_add("options", line);
    }
    refresh_display(h);
}

static void refresh_display(holder_t *h)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    char t[96];
    meshcore_form_choose(h->theme, 2, p->theme);
    /* 1.0.12: automatic night vision. */
    meshcore_form_choose(h->night_auto, MESHCORE_NIGHT_AUTO_MODES, p->night_auto);
    lv_obj_set_hidden(h->night_times, p->night_auto == MESHCORE_NIGHT_AUTO_OFF);
    {
        char from[16], to[16], note[256];
        meshcore_statusbar_hm_text(p->night_from / 60U, p->night_from % 60U, from, sizeof(from));
        meshcore_statusbar_hm_text(p->night_to / 60U, p->night_to % 60U, to, sizeof(to));
        meshcore_form_set(h->night_from, from);
        meshcore_form_set(h->night_to, to);
        meshcore_map_position_t pos;
        meshcore_map_position(&pos);
        if (p->night_auto == MESHCORE_NIGHT_AUTO_HOURS)
            snprintf(note, sizeof(note), _("Night vision by itself from %s to %s; the quick button still switches it by hand "
                                           "until the next turn."),
                     from, to);
        else if (p->night_auto == MESHCORE_NIGHT_AUTO_SUN && pos.source != MESHCORE_MAP_POSITION_NONE)
            snprintf(note, sizeof(note), "%s",
                     _("Night vision by itself from sunset to sunrise, worked out from the Tab5's position and the date; the "
                       "quick button still switches it by hand until the next turn."));
        else if (p->night_auto == MESHCORE_NIGHT_AUTO_SUN)
            snprintf(note, sizeof(note), _("Sunset and sunrise need a position (GPS, fixed or from the Internet): until there "
                                           "is one, from %s to %s."),
                     from, to);
        else
            snprintf(note, sizeof(note), "%s", _("Automatic night vision off: only the buttons switch it."));
        meshcore_form_set(h->night_note, note);
    }
    meshcore_form_choose(h->palette, MESHCORE_PALETTE_COUNT, p->palette);
    {
        /* 1.0.7: the screens are coloured when built: a new palette waits for a restart. */
        bool pending = p->palette != meshcore_theme_used();
        meshcore_form_set(h->palette_note,
                          pending ? (meshcore_device_can_restart() ? _("The new colours apply after a restart.")
                                                                   : _("The new colours apply when CORE5 starts again."))
                                  : _("Amber, glacier or day: the same screens in other colours. Day is light, to read in "
                                      "full sun. Applies after a restart."));
        lv_obj_set_hidden(h->palette_restart, !pending || !meshcore_device_can_restart());
    }
    meshcore_form_choose(h->text_size, 2, p->text_large ? 1 : 0);
    {
        /* The fonts are chosen at start: a new size waits for a restart. */
        bool pending = p->text_large != meshcore_typography_large();
        meshcore_form_set(h->text_note, pending ? (meshcore_device_can_restart() ? _("The new text size applies after a restart.")
                                                                                 : _("The new text size applies when CORE5 starts again."))
                                                : _("Large: bigger letters everywhere, drawn sharp at their size. Applies after a restart."));
        lv_obj_set_hidden(h->text_restart, !pending || !meshcore_device_can_restart());
    }
    lv_obj_set_state(h->sound, LV_STATE_CHECKED, p->sound);
    lv_slider_set_value(h->volume, (int32_t)p->volume, LV_ANIM_OFF);
    lv_obj_set_state(h->volume, LV_STATE_DISABLED, !p->sound);
    snprintf(t, sizeof(t), "%u %%", p->volume);
    meshcore_form_set(h->volume_text, t);
    lv_obj_set_state(h->touch_sound, LV_STATE_CHECKED, p->touch_sound);
    lv_obj_set_state(h->touch_sound, LV_STATE_DISABLED, !p->sound);
    lv_obj_set_state(h->sound_test, LV_STATE_DISABLED, p->volume == 0);
    meshcore_form_choose(h->layout, 3, p->layout);
    refresh_language(h, p);
    lv_obj_set_state(h->clock_24h, LV_STATE_CHECKED, p->clock_24h);
    meshcore_form_set(h->zone, _(meshcore_prefs_timezone(p->timezone)->label));
    lv_obj_set_state(h->zone_less, LV_STATE_DISABLED, p->timezone == 0 || p->timezone_auto);
    lv_obj_set_state(h->zone_more, LV_STATE_DISABLED,
                     p->timezone + 1 >= meshcore_prefs_timezone_count() || p->timezone_auto);
    lv_obj_set_state(h->tz_auto, LV_STATE_CHECKED, p->timezone_auto);
    meshcore_form_set(h->tz_note, p->timezone_auto
                                      ? _("The time zone follows the position (GPS, fixed or approximate): France, Europe, United Kingdom, "
                                          "Portugal, French overseas territories and eastern North America. Anywhere else, it stays as it "
                                          "is.")
                                      : _("Time zone chosen by hand with − and +."));
    bool pin = meshcore_device_pin_set();
    lv_obj_set_state(h->pin, LV_STATE_CHECKED, pin);
    lv_obj_set_hidden(h->pin_change, !pin);
    meshcore_form_set(h->pin_note,
                      pin ? (p->lock_s == 0 ? _("Code asked at startup. Set “Lock after” to have it asked after a while untouched too.")
                                            : _("Code asked at startup and to unlock. It protects the screen, not the files "
                                                "of the microSD. Kept with or without a card."))
                          : _("4 to 6 digits, asked at startup and to unlock. After 5 mistakes, you have to wait 30 s."));
    lv_obj_set_state(h->time_auto, LV_STATE_CHECKED, p->time_auto);
    lv_obj_set_hidden(h->time_row, p->time_auto);
    meshcore_statusbar_hm_text((unsigned int)h->hour, (unsigned int)h->minute, t, sizeof(t));
    meshcore_form_set(h->time, t);
    lv_slider_set_value(h->backlight, (int32_t)p->backlight, LV_ANIM_OFF);
    snprintf(t, sizeof(t), "%u %%", p->backlight);
    meshcore_form_set(h->backlight_text, t);
    meshcore_prefs_duration_text(p->sleep_s, t, sizeof(t));
    meshcore_form_set(h->sleep, t);
    meshcore_prefs_duration_text(p->lock_s, t, sizeof(t));
    meshcore_form_set(h->lock, t);
    lv_obj_set_state(h->sleep_less, LV_STATE_DISABLED, p->sleep_s == 0);
    lv_obj_set_state(h->sleep_more, LV_STATE_DISABLED, meshcore_prefs_sleep_step(p->sleep_s, 1) == p->sleep_s);
    lv_obj_set_state(h->lock_less, LV_STATE_DISABLED, p->lock_s == 0);
    lv_obj_set_state(h->lock_more, LV_STATE_DISABLED, meshcore_prefs_lock_step(p->lock_s, 1) == p->lock_s);
    lv_obj_set_state(h->saver, LV_STATE_CHECKED, p->screensaver);
    lv_obj_set_state(h->animations, LV_STATE_CHECKED, p->animations);
    lv_obj_set_hidden(h->off_row, !p->screensaver);
    lv_obj_set_hidden(h->saver_row, !p->screensaver);
    meshcore_form_choose(h->saver_style, MESHCORE_SAVER_STYLES, p->saver_style);
    meshcore_prefs_duration_text(p->screen_off_s, t, sizeof(t));
    meshcore_form_set(h->off, t);
    lv_obj_set_state(h->off_less, LV_STATE_DISABLED, p->screen_off_s == 0);
    lv_obj_set_state(h->off_more, LV_STATE_DISABLED, meshcore_prefs_screen_off_step(p->screen_off_s, 1) == p->screen_off_s);
}

/* ---- Code PIN (0.9.8): a sheet over everything, its keypad ------------------------------ */

enum { PIN_CURRENT = 1, PIN_NEW, PIN_CONFIRM };
enum { PIN_GOAL_SET = 1, PIN_GOAL_CHANGE, PIN_GOAL_REMOVE };

static void pin_close(holder_t *h)
{
    memset(h->pin_first, 0, sizeof(h->pin_first));
    h->pin_step = h->pin_goal = 0;
    if (h->pin_sheet != NULL) {
        lv_obj_t *sheet = h->pin_sheet;
        h->pin_sheet = h->pin_pad = NULL;
        lv_obj_delete_async(sheet); /* may be called from one of its keys */
    }
    refresh_display(h);
}

static void pin_show_step(holder_t *h, const char *message, bool error)
{
    meshcore_pinpad_set_title(h->pin_pad, h->pin_step == PIN_CURRENT ? _("CURRENT CODE")
                                          : h->pin_step == PIN_NEW   ? _("NEW CODE")
                                                                     : _("CONFIRM THE CODE"));
    meshcore_pinpad_set_message(h->pin_pad, message, error);
}

static void pin_entered(lv_obj_t *pad, const char *pin, void *user_data)
{
    (void)pad;
    holder_t *h = user_data;
    if (h->pin_step == PIN_CURRENT) {
        if (!meshcore_device_pin_check(pin)) {
            unsigned int wait = meshcore_device_pin_wait();
            char text[64];
            snprintf(text, sizeof(text), wait > 0 ? _("Too many tries: wait %u s") : _("Wrong code"), wait);
            pin_show_step(h, text, true);
            return;
        }
        if (h->pin_goal == PIN_GOAL_REMOVE) {
            bool ok = meshcore_device_pin_change(NULL);
            pin_close(h);
            if (!ok)
                meshcore_form_set(h->pin_note, _("The code could not be removed from the microSD."));
            return;
        }
        h->pin_step = PIN_NEW;
        pin_show_step(h, "", false);
    } else if (h->pin_step == PIN_NEW) {
        snprintf(h->pin_first, sizeof(h->pin_first), "%s", pin);
        h->pin_step = PIN_CONFIRM;
        pin_show_step(h, "", false);
    } else if (h->pin_step == PIN_CONFIRM) {
        bool same = strcmp(pin, h->pin_first) == 0;
        memset(h->pin_first, 0, sizeof(h->pin_first));
        if (!same) {
            h->pin_step = PIN_NEW;
            pin_show_step(h, _("The two codes differ: try again"), true);
            return;
        }
        bool ok = meshcore_device_pin_change(pin);
        pin_close(h);
        if (!ok)
            meshcore_form_set(h->pin_note, _("The code could not be saved to the microSD."));
    }
}

static void pin_cancel(lv_event_t *e) { pin_close(lv_event_get_user_data(e)); }

static void pin_open(holder_t *h, int goal)
{
    if (h->pin_sheet != NULL)
        return;
    lv_obj_t *top = lv_layer_top();
    lv_obj_t *sheet = top != NULL ? lv_obj_create(top) : NULL;
    if (sheet == NULL)
        return;
    meshcore_ui_surface(sheet);
    lv_obj_set_size(sheet, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(sheet, lv_color_hex(0x05030A), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_90, 0);
    lv_obj_set_clickable(sheet, true); /* nothing under it takes the touches */
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(sheet, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(sheet, h->compact ? 8 : 16, 0);
    lv_obj_t *pad = meshcore_pinpad_create(sheet, h->compact, pin_entered, h);
    if (pad == NULL || meshcore_form_button(sheet, _("CANCEL"), false, h->compact, pin_cancel, h) == NULL) {
        lv_obj_delete(sheet);
        return;
    }
    h->pin_sheet = sheet;
    h->pin_pad = pad;
    h->pin_goal = goal;
    h->pin_step = goal == PIN_GOAL_SET ? PIN_NEW : PIN_CURRENT;
    pin_show_step(h, goal == PIN_GOAL_REMOVE ? _("To remove the code") : "", false);
}

static void pin_switched(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    bool want = lv_obj_has_state(h->pin, LV_STATE_CHECKED), have = meshcore_device_pin_set();
    if (want != have)
        pin_open(h, want ? PIN_GOAL_SET : PIN_GOAL_REMOVE);
    refresh_display(h); /* the switch shows the code in force until the sheet is done */
}

static void pin_change_clicked(lv_event_t *e) { pin_open(lv_event_get_user_data(e), PIN_GOAL_CHANGE); }

/* ---- Effacement d'urgence (0.9.21): a long press, then the sheet ------------------------ */

static void wipe_pressed(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) {
        if (meshcore_wipe_sheet_open(h->compact) == NULL)
            meshcore_notice("wipe", "the sheet could not open");
    } else if (meshcore_wipe_sheet_current() == NULL) { /* a short touch: say how */
        meshcore_form_set(h->wipe_note, _("Hold the button for a moment to erase everything."));
    }
}

static void display_clicked(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_prefs_t p = prefs_copy();
    for (unsigned int i = 0; i < 2; ++i) {
        if (t == h->theme[i])
            p.theme = (meshcore_theme_t)i;
    }
    for (unsigned int i = 0; i < MESHCORE_NIGHT_AUTO_MODES; ++i) /* 1.0.12 */
        if (t == h->night_auto[i])
            p.night_auto = (meshcore_night_auto_t)i;
    if (t == h->night_from_less || t == h->night_from_more)
        p.night_from = meshcore_prefs_dnd_step(p.night_from, t == h->night_from_more ? 1 : -1);
    if (t == h->night_to_less || t == h->night_to_more)
        p.night_to = meshcore_prefs_dnd_step(p.night_to, t == h->night_to_more ? 1 : -1);
    for (unsigned int i = 0; i < MESHCORE_PALETTE_COUNT; ++i)
        if (t == h->palette[i])
            p.palette = (meshcore_palette_t)i;
    if (t == h->palette_restart) {
        meshcore_device_restart("RESTART, theme");
        return;
    }
    if (t == h->backlight_less || t == h->backlight_more) /* 1.1.5 */
        p.backlight = meshcore_prefs_backlight_step(p.backlight, t == h->backlight_more ? 1 : -1);
    for (unsigned int i = 0; i < 3; ++i)
        if (t == h->layout[i])
            p.layout = (meshcore_layout_t)i;
    for (unsigned int i = 0; i < MESHCORE_SAVER_STYLES; ++i)
        if (t == h->saver_style[i])
            p.saver_style = (meshcore_saver_style_t)i;
    for (unsigned int i = 0; i < 2; ++i)
        if (t == h->text_size[i])
            p.text_large = i == 1;
    if (t == h->text_restart) {
        meshcore_device_restart("RESTART, text size");
        return;
    }
    if (t == h->zone_less && p.timezone > 0)
        --p.timezone;
    else if (t == h->zone_more)
        ++p.timezone;
    else if (t == h->sleep_less || t == h->sleep_more)
        p.sleep_s = meshcore_prefs_sleep_step(p.sleep_s, t == h->sleep_more ? 1 : -1);
    else if (t == h->lock_less || t == h->lock_more)
        p.lock_s = meshcore_prefs_lock_step(p.lock_s, t == h->lock_more ? 1 : -1);
    else if (t == h->off_less || t == h->off_more)
        p.screen_off_s = meshcore_prefs_screen_off_step(p.screen_off_s, t == h->off_more ? 1 : -1);
    else if (t == h->hour_less || t == h->hour_more)
        h->hour = (h->hour + (t == h->hour_more ? 1 : 23)) % 24;
    else if (t == h->minute_less || t == h->minute_more)
        h->minute = (h->minute + (t == h->minute_more ? 1 : 59)) % 60;
    else if (t == h->set_time)
        meshcore_device_set_time(h->hour, h->minute);
    meshcore_device_set_prefs(&p);
    refresh_display(h);
}

/* ESSAYER: the message chime at the chosen volume, even in Ne pas déranger. */
static void sound_test(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
        meshcore_device_play(MESHCORE_SOUND_MESSAGE, true);
}

static void display_changed(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_prefs_t p = prefs_copy();
    bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
    if (t == h->sound)
        p.sound = on;
    else if (t == h->touch_sound)
        p.touch_sound = on;
    else if (t == h->clock_24h)
        p.clock_24h = on;
    else if (t == h->time_auto)
        p.time_auto = on;
    else if (t == h->tz_auto)
        p.timezone_auto = on;
    else if (t == h->saver)
        p.screensaver = on;
    else if (t == h->animations)
        p.animations = on;
    else if (t == h->volume)
        p.volume = (unsigned int)lv_slider_get_value(t);
    else if (t == h->backlight)
        p.backlight = (unsigned int)lv_slider_get_value(t);
    meshcore_device_set_prefs(&p);
    if (t == h->touch_sound && on)
        meshcore_device_tap(); /* switched on: the click, to hear it (the touch came before) */
    refresh_display(h);
}

static bool stepper(holder_t *h, lv_obj_t *parent, const char *label, lv_obj_t **less, lv_obj_t **value, lv_obj_t **more)
{
    return meshcore_form_stepper(parent, label, h->compact, display_clicked, h, less, value, more);
}

lv_obj_t *meshcore_display_settings_create(lv_obj_t *column, bool compact)
{
    holder_t *h = new_holder(column, DISPLAY, compact);
    if (h == NULL)
        return NULL;
    bool c = compact;
    lv_obj_t *sec, *row;
    /* Thème */
    static const char *const palettes[MESHCORE_PALETTE_COUNT] = {N_("VIOLET"), N_("AMBER"), N_("GLACIER"), N_("DAY")};
    if ((sec = meshcore_form_section(h->holder, _("Theme"), c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL)
        return fail(h, "Theme");
    for (unsigned int i = 0; i < MESHCORE_PALETTE_COUNT; ++i)
        if ((h->palette[i] = meshcore_form_button(row, _(palettes[i]), false, c, display_clicked, h)) == NULL)
            return fail(h, "Theme");
    if ((h->palette_restart = meshcore_form_button(row, _("RESTART"), true, c, display_clicked, h)) == NULL ||
        (h->palette_note = meshcore_form_text(sec, "", true, 0x81758E, true, c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL ||
        (h->theme[0] = meshcore_form_button(row, _("NORMAL"), false, c, display_clicked, h)) == NULL ||
        (h->theme[1] = meshcore_form_button(row, _("NIGHT VISION"), false, c, display_clicked, h)) == NULL ||
        meshcore_form_text(sec, _("Night vision: a red filter over the whole screen keeps your eyes adapted to the dark."), true,
                           0x81758E, true, c) == NULL)
        return fail(h, "Theme");
    /* 1.0.12: automatic night vision, an option (OFF by default). */
    static const char *const autos[MESHCORE_NIGHT_AUTO_MODES] = {N_("OFF"), N_("HOURS"), N_("SUN")};
    if (meshcore_form_text(sec, _("Automatic night vision"), true, 0xE6DCF7, false, c) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL)
        return fail(h, "Theme");
    for (unsigned int i = 0; i < MESHCORE_NIGHT_AUTO_MODES; ++i)
        if ((h->night_auto[i] = meshcore_form_button(row, _(autos[i]), false, c, display_clicked, h)) == NULL)
            return fail(h, "Theme");
    if ((h->night_times = lv_obj_create(sec)) == NULL)
        return fail(h, "Theme");
    meshcore_ui_surface(h->night_times);
    lv_obj_set_size(h->night_times, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(h->night_times, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_clickable(h->night_times, false);
    if (!stepper(h, h->night_times, _("From"), &h->night_from_less, &h->night_from, &h->night_from_more) ||
        !stepper(h, h->night_times, _("To"), &h->night_to_less, &h->night_to, &h->night_to_more) ||
        (h->night_note = meshcore_form_text(sec, "", true, 0x81758E, true, c)) == NULL)
        return fail(h, "Theme");
    /* Son */
    if ((sec = meshcore_form_section(h->holder, _("Sound"), c)) == NULL ||
        (h->sound = meshcore_form_switch(sec, _("Sounds"), c, display_changed, h)) == NULL || (row = meshcore_form_row(sec, c)) == NULL ||
        meshcore_form_text(row, _("Volume"), true, 0xE6DCF7, false, c) == NULL ||
        (h->volume = meshcore_form_slider(row, 0, 100, c, display_changed, h)) == NULL ||
        (h->volume_text = meshcore_form_text(row, "", true, 0xF0E8FF, false, c)) == NULL ||
        (h->touch_sound = meshcore_form_switch(sec, _("Click on every touch"), c, display_changed, h)) == NULL ||
        (h->sound_test = meshcore_form_button(sec, _("TRY"), false, c, sound_test, h)) == NULL ||
        meshcore_form_text(sec, _("A chime for every new message or new contact, through the Tab5 speaker. Silent in Do Not "
                                  "Disturb and in the open conversation. The click, a short dry sound on every key and button, is "
                                  "silent in Do Not Disturb too. The simulator stays silent."),
                           true, 0x81758E, true, c) == NULL)
        return fail(h, "Sound");
    /* Clavier */
    if ((sec = meshcore_form_section(h->holder, _("Keyboard"), c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL)
        return fail(h, "Keyboard");
    for (unsigned int i = 0; i < 3; ++i)
        if ((h->layout[i] = meshcore_form_button(row, meshcore_prefs_layout_name((meshcore_layout_t)i), false, c,
                                                 display_clicked, h)) == NULL)
            return fail(h, "Keyboard");
    if (meshcore_form_text(sec, _("Layout of the CORE5 on-screen keyboard and of Bluetooth keyboards."), true, 0x81758E, true, c) == NULL)
        return fail(h, "Keyboard");
    /* Langue */
    if ((sec = meshcore_form_section(h->holder, _("Language"), c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL ||
        !language_section(h, sec, row))
        return fail(h, "Language");
    /* Horloge et heure */
    if ((sec = meshcore_form_section(h->holder, _("Clock and time"), c)) == NULL ||
        (h->clock_24h = meshcore_form_switch(sec, _("24-hour format"), c, display_changed, h)) == NULL ||
        !stepper(h, sec, _("Time zone"), &h->zone_less, &h->zone, &h->zone_more) ||
        (h->tz_auto = meshcore_form_switch(sec, _("Time zone from the position"), c, display_changed, h)) == NULL ||
        (h->tz_note = meshcore_form_text(sec, "", true, 0x81758E, true, c)) == NULL ||
        (h->time_auto = meshcore_form_switch(sec, _("Automatic time (Internet or mesh)"), c, display_changed, h)) == NULL ||
        (h->time_row = meshcore_form_row(sec, c)) == NULL)
        return fail(h, "Clock");
    lv_obj_set_style_text_font(h->zone, c ? meshcore_typography_micro() : meshcore_typography_mono(), 0);
    if (!stepper(h, h->time_row, _("Time"), &h->hour_less, &h->time, &h->hour_more) ||
        (h->minute_less = meshcore_form_button(h->time_row, _("− MIN"), false, c, display_clicked, h)) == NULL ||
        (h->minute_more = meshcore_form_button(h->time_row, _("+ MIN"), false, c, display_clicked, h)) == NULL ||
        (h->set_time = meshcore_form_button(h->time_row, _("SET"), true, c, display_clicked, h)) == NULL)
        return fail(h, "Clock");
    /* Affichage */
    /* 1.1.5: a roomier row, − and + for exact steps (1 % under 10). */
    if ((sec = meshcore_form_section(h->holder, _("Display"), c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL ||
        meshcore_form_text(row, _("Backlight"), true, 0xE6DCF7, false, c) == NULL ||
        (h->backlight_less = meshcore_form_button(row, LV_SYMBOL_MINUS, false, c, display_clicked, h)) == NULL ||
        (h->backlight = meshcore_form_slider(row, MESHCORE_PREFS_BACKLIGHT_MIN, 100, c, display_changed, h)) == NULL ||
        (h->backlight_more = meshcore_form_button(row, LV_SYMBOL_PLUS, false, c, display_clicked, h)) == NULL ||
        (h->backlight_text = meshcore_form_text(row, "", true, 0xF0E8FF, false, c)) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL || meshcore_form_text(row, _("Text size"), true, 0xE6DCF7, false, c) == NULL ||
        (h->text_size[0] = meshcore_form_button(row, _("NORMAL"), false, c, display_clicked, h)) == NULL ||
        (h->text_size[1] = meshcore_form_button(row, _("LARGE"), false, c, display_clicked, h)) == NULL ||
        (h->text_restart = meshcore_form_button(row, _("RESTART"), true, c, display_clicked, h)) == NULL ||
        (h->text_note = meshcore_form_text(sec, "", true, 0x81758E, true, c)) == NULL ||
        (h->animations = meshcore_form_switch(sec, _("Animations"), c, display_changed, h)) == NULL ||
        meshcore_form_text(sec, _("Start-up and closing fades, banners sliding in. Light: no full repaint."), true, 0x81758E,
                           true, c) == NULL)
        return fail(h, "Display");
    /* 1.1.5: − and + as wide as a fingertip, and air above and below the row. */
    lv_obj_set_size(h->backlight_less, c ? 40 : 64, c ? 32 : 48);
    lv_obj_set_size(h->backlight_more, c ? 40 : 64, c ? 32 : 48);
    lv_obj_t *backlight_row = lv_obj_get_parent(h->backlight);
    lv_obj_set_style_pad_ver(backlight_row, c ? 6 : 14, 0);
    if (lv_obj_get_child(h->backlight_less, 0) != NULL)
        lv_obj_center(lv_obj_get_child(h->backlight_less, 0));
    if (lv_obj_get_child(h->backlight_more, 0) != NULL)
        lv_obj_center(lv_obj_get_child(h->backlight_more, 0));
    /* Veille et verrouillage */
    if ((sec = meshcore_form_section(h->holder, _("Sleep and lock"), c)) == NULL ||
        !stepper(h, sec, _("Sleep after"), &h->sleep_less, &h->sleep, &h->sleep_more) ||
        (h->saver = meshcore_form_switch(sec, _("Screensaver: time and summary"), c, display_changed, h)) == NULL ||
        (h->saver_row = meshcore_form_row(sec, c)) == NULL)
        return fail(h, "Sleep");
    static const char *const styles[MESHCORE_SAVER_STYLES] = {N_("CLOCK"), N_("RADAR"), N_("WATCH BOARD")};
    for (unsigned int i = 0; i < MESHCORE_SAVER_STYLES; ++i)
        if ((h->saver_style[i] = meshcore_form_button(h->saver_row, _(styles[i]), false, c, display_clicked, h)) == NULL)
            return fail(h, "Sleep");
    if ((h->off_row = lv_obj_create(sec)) == NULL)
        return fail(h, "Sleep");
    meshcore_ui_surface(h->off_row);
    lv_obj_set_size(h->off_row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(h->off_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_clickable(h->off_row, false);
    if (!stepper(h, h->off_row, _("Then screen off after"), &h->off_less, &h->off, &h->off_more) ||
        !stepper(h, sec, _("Lock after"), &h->lock_less, &h->lock, &h->lock_more) ||
        meshcore_form_text(sec, _("Sleep: the time, the date and a summary on a dimmed screen, then the screen turns off (without "
                                  "the screensaver: off at once). The first touch wakes it without triggering anything. Lock: "
                                  "double-tap the screen to unlock it, or enter the PIN code."),
                           true, 0x81758E, true, c) == NULL ||
        (h->pin = meshcore_form_switch(sec, _("PIN code"), c, pin_switched, h)) == NULL ||
        (h->pin_change = meshcore_form_button(sec, _("CHANGE THE CODE"), false, c, pin_change_clicked, h)) == NULL ||
        (h->pin_note = meshcore_form_text(sec, "", true, 0x81758E, true, c)) == NULL)
        return fail(h, "Sleep");
    /* Effacement d'urgence (0.9.21) */
    if ((sec = meshcore_form_section(h->holder, _("Emergency wipe"), c)) == NULL ||
        (h->wipe = meshcore_form_button(sec, _("HOLD TO ERASE EVERYTHING"), false, c, wipe_pressed, h)) == NULL ||
        lv_obj_add_event_cb(h->wipe, wipe_pressed, LV_EVENT_LONG_PRESSED, h) == NULL ||
        (h->wipe_note = meshcore_form_text(sec,
                                           _("Messages, contacts of the radio module, positions heard, Wi-Fi passwords, map keys, backups, "
                                             "logs and map cache, in one go, then CORE5 restarts. Settings and PIN code stay."),
                                           true, 0x81758E, true, c)) == NULL)
        return fail(h, "Emergency wipe");
    lv_obj_set_style_border_color(h->wipe, lv_color_hex(0xFF5A6E), 0);
    lv_obj_set_style_bg_color(h->wipe, lv_color_hex(0x3A0E18), 0);
    lv_obj_set_style_bg_color(h->wipe, lv_color_hex(0x8A1E33), LV_STATE_PRESSED);
    h->hour = 12;
    if ((h->timer = lv_timer_create(display_tick, TICK_MS, h)) == NULL)
        return fail(h, "Display");
    remember_sections(h);
    refresh_display(h);
    return h->holder;
}

/* ---- Bluetooth ------------------------------------------------------------------------ */

static void bt_clicked(lv_event_t *e);

static void bt_signature(const meshcore_bt_t *bt, char *out, size_t size)
{
    size_t n = (size_t)snprintf(out, size, "%d%d|", bt->enabled, bt->scanning);
    for (size_t i = 0; i < bt->found_count && n < size; ++i)
        n += (size_t)snprintf(out + n, size - n, "%s%d;", bt->found[i].address, bt->found[i].state);
    for (size_t i = 0; i < bt->paired_count && n < size; ++i)
        n += (size_t)snprintf(out + n, size - n, "P%s%d;", bt->paired[i].address, bt->paired[i].state);
}

static void refresh_bt(holder_t *h)
{
    meshcore_bt_t *bt = meshcore_device_bt();
    lv_obj_set_state(h->bt, LV_STATE_CHECKED, bt->enabled);
    lv_obj_set_state(h->bt_scan, LV_STATE_DISABLED, !bt->enabled || bt->scanning);
    meshcore_form_set_button(h->bt_scan, bt->scanning ? _("SEARCHING…") : _("SEARCH"));
    char status[160];
    if (!bt->enabled)
        snprintf(status, sizeof(status), "%s", _("Bluetooth off."));
    else
        snprintf(status, sizeof(status), "%s", bt->message[0] ? bt->message : _("Bluetooth on: start a search."));
    meshcore_form_set(h->bt_status, status);
    char seen[sizeof(h->bt_seen)];
    bt_signature(bt, seen, sizeof(seen));
    if (strcmp(seen, h->bt_seen) == 0)
        return;
    snprintf(h->bt_seen, sizeof(h->bt_seen), "%s", seen);
    lv_obj_clean(h->bt_paired_box);
    lv_obj_clean(h->bt_found_box);
    memset(h->bt_paired, 0, sizeof(h->bt_paired));
    memset(h->bt_forget, 0, sizeof(h->bt_forget));
    memset(h->bt_found, 0, sizeof(h->bt_found));
    memset(h->bt_pair, 0, sizeof(h->bt_pair));
    h->bt_paired_rows = h->bt_found_rows = 0;
    char line[128];
    for (size_t i = 0; i < bt->paired_count; ++i) {
        lv_obj_t *r = meshcore_form_row(h->bt_paired_box, h->compact);
        const meshcore_bt_device_t *d = &bt->paired[i];
        snprintf(line, sizeof(line), "%s • %s • %s", d->name, meshcore_bt_kind_name(d->kind), meshcore_bt_state_name(d->state));
        h->bt_paired[i] = r ? meshcore_form_text(r, line, true, d->state == MESHCORE_BT_CONNECTED ? 0x7FE0B0 : 0xCBB8EA,
                                                 false, h->compact)
                            : NULL;
        h->bt_forget[i] = h->bt_paired[i] ? meshcore_form_button(r, _("FORGET"), false, h->compact, bt_clicked, h) : NULL;
        if (h->bt_forget[i] != NULL)
            h->bt_paired_rows = (unsigned int)i + 1U;
    }
    for (size_t i = 0; i < bt->found_count; ++i) {
        const meshcore_bt_device_t *d = &bt->found[i];
        lv_obj_t *r = meshcore_form_row(h->bt_found_box, h->compact);
        snprintf(line, sizeof(line), "%s • %s • %d dBm%s%s", d->name, meshcore_bt_kind_name(d->kind), d->rssi,
                 d->state != MESHCORE_BT_SEEN ? " • " : "", d->state != MESHCORE_BT_SEEN ? meshcore_bt_state_name(d->state) : "");
        h->bt_found[i] = r ? meshcore_form_text(r, line, true, d->kind == MESHCORE_BT_OTHER ? 0x81758E : 0xE6DCF7, false,
                                                h->compact)
                           : NULL;
        h->bt_pair[i] = h->bt_found[i] ? meshcore_form_button(r, _("PAIR"), true, h->compact, bt_clicked, h) : NULL;
        if (h->bt_pair[i] == NULL)
            continue;
        h->bt_found_rows = (unsigned int)i + 1U;
        lv_obj_set_state(h->bt_pair[i], LV_STATE_DISABLED,
                         d->kind == MESHCORE_BT_OTHER || d->state == MESHCORE_BT_CONNECTED || d->state == MESHCORE_BT_AWAY ||
                             d->state == MESHCORE_BT_PAIRING || bt->pairing[0] != '\0');
    }
    if (bt->found_count == 0 && bt->enabled)
        meshcore_form_text(h->bt_found_box, bt->scanning ? _("Searching…") : _("No device found yet."),
                           true, 0x81758E, true, h->compact);
    /* An empty list takes no room (and has no zero-height box in the layout). */
    show(h->bt_paired_box, lv_obj_get_child_count(h->bt_paired_box) > 0);
    show(h->bt_found_box, lv_obj_get_child_count(h->bt_found_box) > 0);
    show(h->bt_paired_head, lv_obj_get_child_count(h->bt_paired_box) > 0); /* no heading over nothing */
    show(h->bt_found_head, lv_obj_get_child_count(h->bt_found_box) > 0);
}

static void bt_clicked(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    meshcore_bt_t *bt = meshcore_device_bt();
    if (t == h->bt_scan)
        meshcore_bt_scan(bt, lv_tick_get());
    for (unsigned int i = 0; i < h->bt_found_rows; ++i)
        if (t == h->bt_pair[i])
            meshcore_bt_pair(bt, i, lv_tick_get());
    for (unsigned int i = 0; i < h->bt_paired_rows; ++i)
        if (t == h->bt_forget[i])
            meshcore_bt_forget(bt, i);
    refresh_bt(h);
}

static void bt_switched(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    meshcore_prefs_t p = prefs_copy();
    p.bluetooth = lv_obj_has_state(h->bt, LV_STATE_CHECKED);
    meshcore_device_set_prefs(&p);
    refresh_bt(h);
}

static void update_holder(holder_t *h);

static void auto_update(holder_t *h);
static void refresh_update(holder_t *h);
static void refresh_install(holder_t *h);
static bool power_text(char *out, size_t size);

static void tick(lv_timer_t *timer)
{
    holder_t *h = lv_timer_get_user_data(timer);
    if (h->kind == UPDATE) { /* the automatic check runs out of view too */
        auto_update(h);
        if (h->checking)
            refresh_update(h);
        else if (h->installing || h->restart_pending || h->install_at != 0 || h->offered)
            refresh_install(h); /* the progress, the restart, the confirmation running out, the battery */
    }
    bool visible = false;
    for (unsigned int i = 0; i < sizeof(h->sections) / sizeof(h->sections[0]) && h->sections[i] != NULL; ++i)
        visible = visible || lv_obj_is_visible(h->sections[i]);
    if (visible && !h->was_visible) { /* coming into view: read the card again */
        h->card_known = false;
        h->info_at = 0;
    }
    h->was_visible = visible;
    if (!visible)
        return;
    if (h->kind == BLUETOOTH)
        refresh_bt(h);
    update_holder(h); /* the cached reads stay cached */
}

lv_obj_t *meshcore_bluetooth_settings_create(lv_obj_t *column, bool compact)
{
    holder_t *h = new_holder(column, BLUETOOTH, compact);
    if (h == NULL)
        return NULL;
    bool c = compact;
    lv_obj_t *sec = meshcore_form_section(h->holder, _("Bluetooth"), c), *row;
    if (sec == NULL || (h->bt = meshcore_form_switch(sec, _("Bluetooth: keyboard and mouse"), c, bt_switched, h)) == NULL ||
        (h->bt_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL ||
        (h->bt_scan = meshcore_form_button(row, _("SEARCH"), true, c, bt_clicked, h)) == NULL ||
        (h->bt_paired_head = meshcore_form_text(sec, _("PAIRED"), true, 0x9D8CBD, false, c)) == NULL ||
        (h->bt_paired_box = meshcore_form_section(sec, NULL, c)) == NULL ||
        (h->bt_found_head = meshcore_form_text(sec, _("NEARBY"), true, 0x9D8CBD, false, c)) == NULL ||
        (h->bt_found_box = meshcore_form_section(sec, NULL, c)) == NULL ||
        meshcore_form_text(sec, _("Bluetooth Low Energy keyboards and mice (HID), through the ESP32-C6 module. The keyboard "
                                  "follows the layout chosen in Display. Simulator: made-up devices."),
                           true, 0x81758E, true, c) == NULL ||
        (h->timer = lv_timer_create(tick, TICK_MS, h)) == NULL)
        return fail(h, "Bluetooth");
    lv_obj_set_style_border_width(h->bt_paired_box, 0, 0);
    lv_obj_set_style_border_width(h->bt_found_box, 0, 0);
    lv_obj_set_style_pad_all(h->bt_paired_box, 0, 0);
    lv_obj_set_style_pad_all(h->bt_found_box, 0, 0);
    remember_sections(h);
    refresh_bt(h);
    return h->holder;
}

/* ---- Outils, sauvegardes, journaux ---------------------------------------------------------- */

static bool card_dir(const char *sub, char *out, size_t size)
{
    const char *root = meshcore_device_storage();
    int n = snprintf(out, size, "%s/core5/%s", root, sub);
    return root[0] != '\0' && meshcore_storage_is_dir(root) && n > 0 && (size_t)n < size;
}

/* "Données de la microSD": what the card holds for this Tab5. */
static void refresh_card_secrets(holder_t *h)
{
    char line[320];
    meshcore_card_secrets_t c;
    bool on_card = meshcore_device_card_secrets(&c);
    lv_obj_set_state(h->card_recover, LV_STATE_DISABLED, !on_card);
    if (!meshcore_device_card_secrets_available()) {
        snprintf(line, sizeof(line), "%s", _("Simulator: nothing encrypted on a microSD here."));
    } else if (!on_card) {
        snprintf(line, sizeof(line), "%s", _("No usable microSD or internal storage: keys and passwords kept until the next restart."));
    } else {
        char keys[80], wifi[80];
        if (!c.keys_readable)
            snprintf(keys, sizeof(keys), "%s", _("API keys unreadable (another Tab5 or a damaged file)"));
        else if (c.keys == 0)
            snprintf(keys, sizeof(keys), "%s", _("no API key"));
        else
            snprintf(keys, sizeof(keys), _("%u API key%s"), c.keys, meshcore_i18n_plural_s(c.keys > 1));
        if (!c.wifi_known)
            snprintf(wifi, sizeof(wifi), "%s", _("Wi-Fi not started yet"));
        else if (!c.wifi_readable)
            snprintf(wifi, sizeof(wifi), "%s", _("Wi-Fi passwords unreadable (another Tab5 or a damaged file)"));
        else
            snprintf(wifi, sizeof(wifi), _("%u Wi-Fi network%s"), c.wifi_networks, meshcore_i18n_plural_s(c.wifi_networks > 1));
        snprintf(line, sizeof(line),
                 meshcore_device_storage_internal() ? _("In the Tab5 memory (no microSD): %s, %s.%s%s")
                                                    : _("On the microSD: %s, %s.%s%s"),
                 keys, wifi, h->card_note[0] ? " " : "", h->card_note);
    }
    meshcore_form_set(h->card_status, line);
}

static void refresh_tools(holder_t *h)
{
    if (h->info_at == 0 || lv_tick_elaps(h->info_at) >= 10000U) {
        h->info_at = lv_tick_get() | 1U;
        lv_mem_monitor_t mem;
        lv_mem_monitor(&mem);
        uint32_t up = lv_tick_get() / 1000U;
        char info[160];
        snprintf(info, sizeof(info), _("CORE5 %s • LVGL %d.%d • free memory %lu KiB • up for %lu h %02lu min"),
                 MESHCORE_CORE5_VERSION, LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, (unsigned long)(mem.free_size / 1024U),
                 (unsigned long)(up / 3600U), (unsigned long)(up / 60U % 60U));
        meshcore_form_set(h->info, info);
    }
    bool resetting = meshcore_form_armed(h->reset_at, CONFIRM_MS);
    bool restoring = meshcore_form_armed(h->restore_at, CONFIRM_MS);
    if (!resetting)
        h->reset_at = 0;
    if (!restoring)
        h->restore_at = 0;
    meshcore_form_set_button(h->reset, resetting ? _("CONFIRM") : _("RESET SETTINGS"));
    meshcore_form_set_button(h->restore, restoring ? _("CONFIRM") : _("RESTORE"));
    if (h->card_generation != meshcore_device_card_generation()) /* pulled out or put back */
        h->card_known = false;
    if (!h->card_known) {
        h->card_generation = meshcore_device_card_generation();
        char dir[MESHCORE_STORAGE_PATH_SIZE + 32];
        char latest[MESHCORE_STORAGE_PATH_SIZE + 64];
        h->card = card_dir("backup", dir, sizeof(dir));
        h->backup_any = h->card && meshcore_backup_latest_path(dir, latest, sizeof(latest));
        h->card_known = true;
    }
    lv_obj_set_state(h->export_backup, LV_STATE_DISABLED, !h->card);
    /* 0.9.51: without a card, in the Tab5's memory (the 3 latest kept). */
    lv_obj_set_state(h->logs, LV_STATE_DISABLED, !h->card);
    /* 0.9.22: the files of core5/logs over USB, for core5_log.py --sd. */
    if (h->backup_sending) { /* 0.9.51 */
        int files = 0;
        if (meshcore_log_export_state(&log_export, &files) == MESHCORE_LOG_EXPORT_DONE) {
            h->backup_sending = false;
            char line[200];
            if (files > 0)
                snprintf(line, sizeof(line), _("%d backup(s) sent over USB: keep them on the computer."), files);
            else
                snprintf(line, sizeof(line), "%s", _("No backup to send: EXPORT first."));
            meshcore_form_set(h->backup_status, line);
            meshcore_notice("options", "backups sent over USB: %d file(s)", files);
        }
    }
    if (h->logs_sending) {
        int files = 0;
        if (meshcore_log_export_state(&log_export, &files) == MESHCORE_LOG_EXPORT_DONE) {
            h->logs_sending = false;
            char line[200];
            if (files > 0)
                snprintf(line, sizeof(line), _("%d log file(s) sent over USB."), files);
            else
                snprintf(line, sizeof(line), "%s", _("No log to send: WRITE THE LOGS first."));
            meshcore_form_set(h->logs_status, line);
            meshcore_notice("options", "logs sent over USB: %d file(s)", files);
        }
    }
    /* 0.9.51: from the Tab5's own memory too. */
    bool sending = h->logs_sending || h->backup_sending;
    lv_obj_set_state(h->logs_usb, LV_STATE_DISABLED, !h->card || sending);
    lv_obj_set_state(h->backup_usb, LV_STATE_DISABLED, !h->card || !h->backup_any || sending);
    /* 0.9.24: once the computer has them, the files sent can go (CONFIRM). */
    bool erasing = meshcore_form_armed(h->logs_erase_at, CONFIRM_MS);
    if (!erasing)
        h->logs_erase_at = 0;
    bool sent = !h->logs_sending && log_export_ready && meshcore_log_export_sent_count(&log_export) > 0;
    meshcore_form_set_button(h->logs_erase, erasing ? _("CONFIRM") : _("ERASE THE SENT LOGS"));
    lv_obj_set_hidden(lv_obj_get_parent(h->logs_erase), !sent);
    lv_obj_set_state(h->restore, LV_STATE_DISABLED, !h->card || !h->backup_any);
    refresh_card_secrets(h);
}

static void backup_now(holder_t *h)
{
    char dir[MESHCORE_STORAGE_PATH_SIZE + 32], path[MESHCORE_STORAGE_PATH_SIZE + 64], line[200];
    /* 0.9.44: with the names given, too big for the UI task's stack. */
    static char text[MESHCORE_BACKUP_MAX] MESHCORE_PSRAM_BSS;
    static meshcore_backup_t b MESHCORE_PSRAM_BSS;
    memset(&b, 0, sizeof(b));
    b.prefs = *meshcore_device_prefs();
    b.map = *meshcore_map_config();
    const meshcore_autoadd_t *a = h->model != NULL ? meshcore_model_autoadd(h->model) : NULL;
    if (a != NULL) {
        b.autoadd = *a;
        b.has_autoadd = true;
    }
    if (h->model != NULL) { /* 0.9.44: the names given to nodes */
        b.has_names = true;
        for (size_t i = 0; i < meshcore_model_alias_count(h->model) && i < MESHCORE_MODEL_MAX_ALIASES; ++i)
            b.names[b.name_count++] = *meshcore_model_alias_at(h->model, i);
    }
    b.has_replies = meshcore_quick_replies_custom(); /* 0.9.44: the examples are not saved */
    for (size_t i = 0; b.has_replies && i < meshcore_quick_replies_count(); ++i)
        snprintf(b.replies[b.reply_count++], sizeof(b.replies[0]), "%s", meshcore_quick_replies_at(i));
    size_t n = meshcore_backup_compose(&b, text, sizeof(text));
    bool ok = n > 0 && card_dir("backup", dir, sizeof(dir)) && meshcore_storage_make_dirs(dir) &&
              meshcore_backup_next_path(dir, path, sizeof(path)) && meshcore_storage_write_atomic(path, text, n);
    if (ok)
        snprintf(line, sizeof(line), _("Backup written: %s"), strrchr(path, '/') + 1);
    else
        snprintf(line, sizeof(line), "%s", _("Backup failed: storage missing, full or write-protected."));
    meshcore_form_set(h->backup_status, line);
    meshcore_logbook_add("options", ok ? "backup written to the microSD" : "backup failed");
}

static void restore_now(holder_t *h)
{
    char dir[MESHCORE_STORAGE_PATH_SIZE + 32], path[MESHCORE_STORAGE_PATH_SIZE + 64], line[200];
    static uint8_t text[MESHCORE_BACKUP_MAX + 1] MESHCORE_PSRAM_BSS;
    size_t size = 0;
    static meshcore_backup_t b MESHCORE_PSRAM_BSS; /* 0.9.44: with the names, too big for the stack */
    memset(&b, 0, sizeof(b));
    b.prefs = *meshcore_device_prefs();
    b.map = *meshcore_map_config();
    unsigned int sections = 0;
    bool ok = card_dir("backup", dir, sizeof(dir)) && meshcore_backup_latest_path(dir, path, sizeof(path)) &&
              meshcore_storage_read(path, text, sizeof(text) - 1, &size);
    if (ok) {
        text[size] = '\0';
        ok = meshcore_backup_parse((const char *)text, &b, &sections);
    }
    if (ok) {
        meshcore_device_set_prefs(&b.prefs);
        meshcore_map_set_config(&b.map);
        if (b.has_autoadd && h->model != NULL)
            meshcore_model_set_autoadd(h->model, &b.autoadd); /* sent to the radio */
        if (b.has_names && h->model != NULL) { /* 0.9.44: the backup's names replace the current ones */
            meshcore_model_clear_aliases(h->model);
            for (size_t i = 0; i < b.name_count; ++i)
                (void)meshcore_model_set_alias(h->model, b.names[i].key, b.names[i].name);
        }
        if (b.has_replies) { /* 0.9.44 */
            const char *texts[MESHCORE_QUICK_REPLIES_MAX];
            for (size_t i = 0; i < b.reply_count; ++i)
                texts[i] = b.replies[i];
            meshcore_quick_replies_replace(texts, b.reply_count);
        }
        snprintf(line, sizeof(line), _("Restored from %s (%u parts). Keys and passwords still have to be entered."),
                 strrchr(path, '/') + 1, sections);
    } else {
        snprintf(line, sizeof(line), "%s", _("Restore failed: no readable CORE5 backup on the microSD."));
    }
    meshcore_form_set(h->backup_status, line);
    meshcore_logbook_add("options", ok ? "backup restored" : "restore failed");
}

static void logs_now(holder_t *h)
{
    char dir[MESHCORE_STORAGE_PATH_SIZE + 32], path[MESHCORE_STORAGE_PATH_SIZE + 64], header[1600], line[200];
    bool ok = card_dir("logs", dir, sizeof(dir)) && meshcore_storage_make_dirs(dir);
    /* 0.9.51: rotating in the Tab5's memory, numbered on a card. */
    bool internal = meshcore_device_storage_internal();
    ok = ok && meshcore_logbook_next_path(dir, internal ? MESHCORE_LOGBOOK_KEEP_INTERNAL : 0, path, sizeof(path));
    if (ok) {
        char prefs[1024];
        meshcore_prefs_write(meshcore_device_prefs(), prefs, sizeof(prefs));
        const meshcore_radio_config_t *r = h->model != NULL ? meshcore_model_radio(h->model) : NULL;
        snprintf(header, sizeof(header),
                 "# CORE5 log %s (no keys, no passwords)\n# radio: %lu Hz, BW %lu Hz, SF%u, CR 4/%u\n%s",
                 MESHCORE_CORE5_VERSION, r ? (unsigned long)r->frequency_hz : 0UL, r ? (unsigned long)r->bandwidth_hz : 0UL,
                 r ? r->spreading_factor : 0U, r ? r->coding_rate : 0U, prefs);
        meshcore_logbook_add("options", internal ? "log written to the Tab5 memory" : "log written to the microSD");
        ok = meshcore_logbook_write(path, header);
    }
    if (ok)
        snprintf(line, sizeof(line), _("Log written: %s (%u lines)."), strrchr(path, '/') + 1,
                 (unsigned int)meshcore_logbook_count());
    else
        snprintf(line, sizeof(line), "%s", _("Log failed: microSD missing, full or write-protected."));
    meshcore_form_set(h->logs_status, line);
}

/* ---- 1.1.7: backlight test ------------------------------------------------------------------ */

static void light_end(holder_t *h, bool stopped)
{
    if (h->light_timer != NULL)
        lv_timer_delete(h->light_timer);
    h->light_timer = NULL;
    if (h->light_sheet != NULL)
        lv_obj_delete(h->light_sheet);
    h->light_sheet = h->light_big = h->light_small = NULL;
    h->light_step = -1;
    (void)meshcore_device_backlight_test(0, 0);
    char over[240];
    snprintf(over, sizeof(over), _("Test over: which frequency really darkened the screen at %u %%? The steps are in the logs, with the time."), 1U);
    meshcore_form_set(h->light_status, stopped ? _("Test stopped: the usual backlight is back.") : over);
}

static void light_tick(lv_timer_t *timer)
{
    holder_t *h = lv_timer_get_user_data(timer);
    int step = meshcore_backlight_test_at(lv_tick_elaps(h->light_from));
    if (step < 0) {
        light_end(h, false);
        return;
    }
    if (step == h->light_step)
        return;
    h->light_step = step;
    const meshcore_backlight_step_t *s = meshcore_backlight_test_step((unsigned int)step);
    (void)meshcore_device_backlight_test(s->hz, s->percent);
    char big[32], small[16];
    if (s->hz >= 1000U)
        snprintf(big, sizeof(big), "%u kHz · %u %%", s->hz / 1000U, s->percent);
    else
        snprintf(big, sizeof(big), "%u Hz · %u %%", s->hz, s->percent);
    snprintf(small, sizeof(small), "%d/%u", step + 1, MESHCORE_BACKLIGHT_TEST_STEPS);
    lv_label_set_text(h->light_big, big);
    lv_label_set_text(h->light_small, small);
    lv_display_trigger_activity(NULL); /* the screen does not go to sleep during the test */
}

static void light_touched(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    if (h->light_sheet != NULL)
        light_end(h, true);
}

static void light_start(holder_t *h)
{
    if (h->light_sheet != NULL)
        return;
    /* A light grey sheet over everything: the brightness is easy to judge,
     * and the texts need no language (frequency, level, step). */
    lv_obj_t *sheet = lv_obj_create(lv_layer_top());
    if (sheet == NULL)
        return;
    meshcore_ui_surface(sheet);
    lv_obj_set_size(sheet, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(sheet, lv_color_hex(0xDADADA), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_clickable(sheet, true);
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(sheet, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(sheet, h->compact ? 6 : 16, 0);
    lv_obj_t *big = lv_label_create(sheet), *small = big != NULL ? lv_label_create(sheet) : NULL;
    if (small == NULL || lv_obj_add_event_cb(sheet, light_touched, LV_EVENT_CLICKED, h) == NULL ||
        (h->light_timer = lv_timer_create(light_tick, 100, h)) == NULL) {
        lv_obj_delete(sheet);
        return;
    }
    lv_obj_set_style_text_font(big, meshcore_typography_title(), 0);
    lv_obj_set_style_text_color(big, lv_color_hex(0x16101F), 0);
    lv_obj_set_style_text_font(small, meshcore_typography_body(), 0);
    lv_obj_set_style_text_color(small, lv_color_hex(0x3A2C58), 0);
    h->light_sheet = sheet;
    h->light_big = big;
    h->light_small = small;
    h->light_from = lv_tick_get();
    h->light_step = -1;
    meshcore_form_set(h->light_status, "");
    light_tick(h->light_timer);
}

static void tools_clicked(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    if (t == h->reset) {
        if (!meshcore_form_armed(h->reset_at, CONFIRM_MS)) { /* first touch, or too late */
            h->reset_at = meshcore_form_arm();
        } else {
            h->reset_at = 0;
            meshcore_prefs_t p;
            meshcore_prefs_defaults(&p);
            meshcore_device_set_prefs(&p);
            meshcore_form_set(h->backup_status, _("Display and system settings back to their defaults."));
        }
    } else if (t == h->restore) {
        if (!meshcore_form_armed(h->restore_at, CONFIRM_MS)) {
            h->restore_at = meshcore_form_arm();
        } else {
            h->restore_at = 0;
            restore_now(h);
        }
    } else if (t == h->export_backup) {
        backup_now(h);
    } else if (t == h->logs) {
        logs_now(h);
    } else if (t == h->light_test) { /* 1.1.7 */
        light_start(h);
    } else if (t == h->backup_usb) { /* 0.9.51 */
        if (!log_export_ready)
            log_export_ready = meshcore_log_export_init(&log_export);
        if (log_export_ready &&
            meshcore_log_export_start_folder(&log_export, meshcore_device_storage(), MESHCORE_LOG_EXPORT_BACKUP, stdout)) {
            h->backup_sending = true;
            meshcore_form_set(h->backup_status, _("Sending the backups over USB… On the computer: python3 core5_log.py --sd"));
        }
    } else if (t == h->logs_usb) {
        if (!log_export_ready)
            log_export_ready = meshcore_log_export_init(&log_export);
        if (log_export_ready && meshcore_log_export_start(&log_export, meshcore_device_storage(), stdout)) {
            h->logs_sending = true;
            meshcore_form_set(h->logs_status, _("Sending the logs over USB… On the computer: python3 core5_log.py --sd"));
        }
    } else if (t == h->logs_erase) {
        if (!meshcore_form_armed(h->logs_erase_at, CONFIRM_MS)) {
            h->logs_erase_at = meshcore_form_arm();
            meshcore_form_set(h->logs_status, _("Check that the computer received them (core5_log.py says how many), then CONFIRM."));
        } else {
            h->logs_erase_at = 0;
            int n = meshcore_log_export_erase_sent(&log_export);
            char line[200];
            if (n >= 0)
                snprintf(line, sizeof(line),
                         meshcore_device_storage_internal() ? _("%d sent file(s) erased from the Tab5 memory.")
                                                            : _("%d sent file(s) erased from the microSD."),
                         n);
            else
                snprintf(line, sizeof(line), "%s", _("Erase failed: try again."));
            meshcore_form_set(h->logs_status, line);
            meshcore_notice("options", "sent logs erased: %d file(s)", n);
        }
    } else if (t == h->card_recover) {
        meshcore_card_secrets_t c;
        snprintf(h->card_note, sizeof(h->card_note), "%s",
                 meshcore_device_card_recover(&c) ? _("Read again just now.") : _("Could not read it again."));
    }
    h->card_known = false; /* an export may have added a backup, a card may have gone */
    refresh_tools(h);
}

/* 0.9.26: Report a problem, the QR code of the report page beside the way
 * to go: the Tab5 on a computer by USB-C, the page in Chrome, Edge or Opera. */
static bool report_row(holder_t *h, lv_obj_t *sec)
{
    bool c = h->compact;
    lv_obj_t *row = meshcore_form_row(sec, c), *words;
    if (row == NULL)
        return false;
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_top(row, c ? 4 : 10, 0);
    if ((h->report_qr = lv_qrcode_create(row)) == NULL || (words = meshcore_ui_panel(row)) == NULL)
        return false;
    lv_qrcode_set_size(h->report_qr, c ? 96 : 148);
    lv_qrcode_set_dark_color(h->report_qr, lv_color_hex(0x120C1E));
    lv_qrcode_set_light_color(h->report_qr, lv_color_hex(0xF4F0FF));
    lv_qrcode_set_quiet_zone(h->report_qr, true);
    if (lv_qrcode_update(h->report_qr, MESHCORE_CORE5_REPORT_URL, (uint32_t)strlen(MESHCORE_CORE5_REPORT_URL)) != LV_RESULT_OK)
        return false;
    lv_obj_set_height(words, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(words, 1);
    lv_obj_set_width(words, 1);
    lv_obj_set_flex_flow(words, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(words, c ? 2 : 6, 0);
    return meshcore_form_text(words, _("Report a problem"), false, 0xE6DCF7, true, c) != NULL &&
           meshcore_form_text(words, _("Scan the code, or open the address in Chrome, Edge or Opera on a computer. Plug the "
                                       "Tab5 into it with a USB-C cable and touch CONNECT on the page: it records the log, "
                                       "keeps what helps and prepares the report."),
                              true, 0x81758E, true, c) != NULL &&
           meshcore_form_text(words, MESHCORE_CORE5_REPORT_URL, true, 0xCBB8EA, true, c) != NULL;
}

lv_obj_t *meshcore_tools_settings_create(lv_obj_t *column, bool compact)
{
    holder_t *h = new_holder(column, TOOLS, compact);
    if (h == NULL)
        return NULL;
    bool c = compact;
    lv_obj_t *sec, *row;
    if ((sec = meshcore_form_section(h->holder, _("Tools"), c)) == NULL ||
        (h->info = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL || (row = meshcore_form_row(sec, c)) == NULL ||
        (h->reset = meshcore_form_button(row, _("RESET SETTINGS"), false, c, tools_clicked, h)) == NULL)
        return fail(h, "Tools");
    if ((sec = meshcore_form_section(h->holder, _("Backups"), c)) == NULL ||
        meshcore_form_text(sec, _("Settings of CORE5, of the map and of auto-add, the names given to nodes and the quick replies, in "
                                  "core5/backup on the microSD (without a card: in the Tab5 memory). Never an API key, a Wi-Fi password "
                                  "or a channel key."),
                           true, 0x81758E, true, c) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL ||
        (h->export_backup = meshcore_form_button(row, _("EXPORT"), true, c, tools_clicked, h)) == NULL ||
        (h->restore = meshcore_form_button(row, _("RESTORE"), false, c, tools_clicked, h)) == NULL ||
        (h->backup_usb = meshcore_form_button(row, _("SEND OVER USB"), false, c, tools_clicked, h)) == NULL ||
        (h->backup_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL)
        return fail(h, "Backups");
    if ((sec = meshcore_form_section(h->holder, _("microSD data"), c)) == NULL ||
        meshcore_form_text(sec, _("Map API keys and Wi-Fi passwords, encrypted for this Tab5 in core5 on the microSD: read at "
                                  "every startup, after an update too. RECOVER reads them now (a card inserted after startup, for "
                                  "example)."),
                           true, 0x81758E, true, c) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL ||
        (h->card_recover = meshcore_form_button(row, _("RECOVER"), true, c, tools_clicked, h)) == NULL ||
        (h->card_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL)
        return fail(h, "microSD data");
    if ((sec = meshcore_form_section(h->holder, _("Logs"), c)) == NULL ||
        meshcore_form_text(sec, _("The latest events (map, network, settings) in core5/logs, for a bug report: on the microSD, or "
                                  "without a card in the Tab5 memory (the 3 latest kept). Keys and passwords are wiped from every "
                                  "line."),
                           true, 0x81758E, true, c) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL ||
        (h->logs = meshcore_form_button(row, _("WRITE THE LOGS"), true, c, tools_clicked, h)) == NULL ||
        (h->logs_usb = meshcore_form_button(row, _("SEND OVER USB"), false, c, tools_clicked, h)) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL ||
        (h->logs_erase = meshcore_form_button(row, _("ERASE THE SENT LOGS"), false, c, tools_clicked, h)) == NULL ||
        (h->logs_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL ||
        !report_row(h, sec) || (h->timer = lv_timer_create(tick, 1000, h)) == NULL)
        return fail(h, "Logs");
    /* 1.1.7: is the screen's LED driver following the PWM? */
    h->light_step = -1;
    char light_note[320];
    snprintf(light_note, sizeof(light_note),
             _("A light screen at full brightness, then at %u %%, with the PWM at 200 Hz, 1 kHz, 5 kHz (the usual one) and 20 "
               "kHz, 6 s each: note which one really darkens the screen. A touch stops the test."),
             1U);
    if ((sec = meshcore_form_section(h->holder, _("Backlight test"), c)) == NULL ||
        meshcore_form_text(sec, light_note, true, 0x81758E, true, c) == NULL ||
        (row = meshcore_form_row(sec, c)) == NULL ||
        (h->light_test = meshcore_form_button(row, _("TEST THE BACKLIGHT"), true, c, tools_clicked, h)) == NULL ||
        (h->light_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL)
        return fail(h, "Backlight test");
    remember_sections(h);
    refresh_tools(h);
    return h->holder;
}

void meshcore_tools_settings_bind_model(lv_obj_t *tools, meshcore_model_t *model)
{
    holder_t *h = state(tools);
    if (h != NULL && h->kind == TOOLS)
        h->model = model;
}

/* ---- Mise à jour ---------------------------------------------------------------------------- */

void meshcore_update_settings_set_transport(const meshcore_http_transport_t *t)
{
    if (updates_ready || t == NULL)
        return;
    updates_ready = meshcore_update_check_init(&updates, t, MESHCORE_CORE5_REPOSITORY, MESHCORE_CORE5_VERSION);
    if (!lang_download_ready)
        lang_download_ready = meshcore_lang_download_init(&lang_download, t, MESHCORE_CORE5_REPOSITORY);
}

void meshcore_update_settings_shutdown(void)
{
    if (updates_ready)
        meshcore_update_check_deinit(&updates);
    updates_ready = false;
    if (lang_download_ready)
        meshcore_lang_download_deinit(&lang_download);
    lang_download_ready = false;
}

/* "2026-12-11" → "11/12/2026". */
static void french_date(const char *iso, char *out, size_t size)
{
    if (strlen(iso) == 10)
        snprintf(out, size, "%.2s/%.2s/%.4s", iso + 8, iso + 5, iso);
    else
        snprintf(out, size, "%s", "?");
}

static void result_text(const meshcore_update_result_t *r, char *line, size_t size)
{
    char date[16], when[24] = "", beta[160] = "";
    french_date(r->newest.date, date, sizeof(date));
    if (r->newest.date[0])
        snprintf(when, sizeof(when), _(", on %s"), date);
    if (r->betas_hidden) {
        french_date(r->newest_beta.date, date, sizeof(date));
        snprintf(beta, sizeof(beta), _(" A newer beta exists (%s): turn on “Offer beta versions too”."),
                 r->newest_beta.tag);
    }
    switch (r->state) {
    case MESHCORE_UPDATE_NEWER:
        if (meshcore_device_can_install() && meshcore_update_image_ok(&r->newest, MESHCORE_CORE5_REPOSITORY))
            snprintf(line, size, _("New version available: %s%s%s. INSTALL downloads it over Wi-Fi.%s"), r->newest.tag,
                     r->newest.prerelease ? _(" (beta)") : "", when, beta);
        else
            snprintf(line, size, _("New version available: %s%s%s. It is installed over USB: flash package on github.com/"
                                   MESHCORE_CORE5_REPOSITORY
                                   "/releases.%s"),
                     r->newest.tag, r->newest.prerelease ? _(" (beta)") : "", when, beta);
        break;
    case MESHCORE_UPDATE_UP_TO_DATE:
        snprintf(line, size, _("CORE5 %s is up to date: it is the latest published version%s.%s"), MESHCORE_CORE5_VERSION, when,
                 beta);
        break;
    case MESHCORE_UPDATE_AHEAD:
        snprintf(line, size, _("CORE5 %s is newer than the latest published version (%s%s).%s"),
                 MESHCORE_CORE5_VERSION, r->newest.tag, when, beta);
        break;
    case MESHCORE_UPDATE_NOTHING:
        snprintf(line, size, _("No version published on GitHub ("
                               MESHCORE_CORE5_REPOSITORY
                               ") yet.%s"), beta);
        break;
    case MESHCORE_UPDATE_NOT_FOUND:
        snprintf(line, size, "%s", _("Repository "
                                     MESHCORE_CORE5_REPOSITORY
                                     " not found on GitHub: it may be private."));
        break;
    case MESHCORE_UPDATE_LIMITED:
        snprintf(line, size, "%s", _("GitHub limits checks (60 per hour): try again later."));
        break;
    default:
        snprintf(line, size, "%s", _("Check failed (network or GitHub server): try again later."));
        break;
    }
}

void meshcore_update_settings_set_notice(void (*notice)(void *context, const char *version, bool beta), void *context)
{
    auto_notice = notice;
    auto_notice_context = context;
}

void meshcore_update_settings_clear_notice(void *context)
{
    if (auto_notice_context == context) {
        auto_notice = NULL;
        auto_notice_context = NULL;
    }
}

void meshcore_update_settings_reset_install(void)
{
    holder_t *h = the_update;
    if (h == NULL)
        return;
    h->installing = h->install_done = h->offered = h->restart_pending = false;
    h->install_at = h->restart_at = 0;
    meshcore_form_set(h->install_status, "");
    refresh_install(h);
}

void meshcore_update_settings_auto_reset(void)
{
    auto_ran = false;
    auto_last_ms = 0;
    auto_told[0] = '\0';
    available_tag[0] = '\0';
    net_was = false;
    net_since = 0;
}

bool meshcore_update_settings_available(char *tag, size_t size)
{
    /* The user's choice first (0.9.29): no automatic check, no pastille; a
     * beta found earlier goes when betas are turned off. */
    const meshcore_prefs_t *p = meshcore_device_prefs();
    bool shown = available_tag[0] != '\0' && p->update_check && (!available_beta || p->update_beta);
    if (tag != NULL && size > 0)
        snprintf(tag, size, "%s", shown ? available_tag : "");
    return shown;
}

/* Automatic check: MESHCORE_UPDATE_AUTO_AFTER_NET_MS after Internet arrives,
 * then every MESHCORE_UPDATE_AUTO_EVERY_MS; when it could not answer, again
 * after MESHCORE_UPDATE_AUTO_RETRY_MS. Only with Internet and Hors ligne off. */
static void auto_update(holder_t *h)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    uint32_t now = lv_tick_get();
    bool net = meshcore_map_network() && !meshcore_map_config()->offline_only;
    if (net && !net_was)
        net_since = now;
    net_was = net;
    if (h->checking || !p->update_check || !updates_ready || !net)
        return;
    bool due = auto_ran ? lv_tick_diff(now, auto_last_ms) >= MESHCORE_UPDATE_AUTO_EVERY_MS
                        : lv_tick_diff(now, net_since) >= MESHCORE_UPDATE_AUTO_AFTER_NET_MS;
    if (!due || !meshcore_update_check_start(&updates, p->update_beta))
        return;
    auto_ran = true;
    auto_last_ms = now;
    h->checking = h->auto_run = true;
    meshcore_notice("update", "automatic check started");
}

/* "1.6 MB" with the language's decimal mark. */
static void megabytes(uint32_t bytes, char *out, size_t size)
{
    uint32_t tenths = (uint32_t)((uint64_t)bytes * 10U / (1024U * 1024U));
    snprintf(out, size, _("%u%c%u MB"), (unsigned int)(tenths / 10U), meshcore_i18n_decimal(), (unsigned int)(tenths % 10U));
}

static const char *install_reason(meshcore_install_reason_t reason)
{
    switch (reason) {
    case MESHCORE_INSTALL_SIGNATURE:
        return _("Refused: this image is not signed with the CORE5 key, or it is damaged. Nothing changed.");
    case MESHCORE_INSTALL_NOT_CORE5:
        return _("Refused: this image is not CORE5. Nothing changed.");
    case MESHCORE_INSTALL_FLASH:
        return _("Writing to the memory failed. Nothing changed: try again.");
    case MESHCORE_INSTALL_NO_SLOT:
        return _("This Tab5 cannot install by itself yet: flash version 0.9.20 or later once over USB.");
    case MESHCORE_INSTALL_STOPPED:
        return _("Stopped: the battery got too low without the cable. Nothing changed: plug the USB-C cable and "
                 "install again.");
    default:
        return _("Download failed (Wi-Fi or GitHub). Nothing changed: try again.");
    }
}

/* INSTALL and its progress (0.9.20). */
static void refresh_install(holder_t *h)
{
    if (h->install == NULL)
        return;
    char line[200];
    if (h->installing) {
        meshcore_install_progress_t p = meshcore_device_install_progress();
        if (p.state == MESHCORE_INSTALL_DOWNLOADING || p.state == MESHCORE_INSTALL_IDLE) {
            uint32_t all = p.total ? p.total : h->offer.image_size;
            int pct = all ? (int)((uint64_t)(p.done < all ? p.done : all) * 100U / all) : 0;
            /* 0.9.22: the bar moves by the percent; the long text only every
             * 5 % (each redraw of it is a wide area: fewer is smoother). */
            if (pct != h->install_pct) {
                h->install_pct = pct;
                lv_bar_set_value(h->install_bar, pct, LV_ANIM_OFF);
            }
            int text_pct = pct / 5 * 5;
            if (text_pct == h->install_text_pct)
                goto buttons;
            h->install_text_pct = text_pct;
            char done[24], total[24];
            megabytes((uint32_t)((uint64_t)all * (uint32_t)text_pct / 100U), done, sizeof(done));
            megabytes(all, total, sizeof(total));
            snprintf(line, sizeof(line), _("Downloading %s: %u %% (%s of %s). Keep the Tab5 on."), h->offer.tag,
                     (unsigned int)text_pct, done, total);
        } else if (p.state == MESHCORE_INSTALL_CHECKING) {
            if (h->install_pct != 100) {
                h->install_pct = 100;
                lv_bar_set_value(h->install_bar, 100, LV_ANIM_OFF);
            }
            snprintf(line, sizeof(line), "%s", _("Checking the signature and the image…"));
        } else if (p.state == MESHCORE_INSTALL_DONE) {
            h->installing = false;
            h->install_done = true;
            h->restart_at = lv_tick_get(); /* not "| 1": one past now reads as a whole wrap-around */
            h->restart_pending = true;
            meshcore_notice("update", "installed %s, restart in 3 s", h->offer.tag);
            snprintf(line, sizeof(line), _("%s installed. CORE5 restarts on it in 3 s."), h->offer.tag);
        } else {
            h->installing = false;
            meshcore_notice("update", "install of %s failed (reason %d)", h->offer.tag, (int)p.reason);
            snprintf(line, sizeof(line), "%s", install_reason(p.reason));
        }
        meshcore_form_set(h->install_status, line);
    }
buttons:
    show(h->install_bar, h->installing);
    if (h->restart_pending && lv_tick_elaps(h->restart_at) >= 3000U) {
        h->restart_pending = false;
        meshcore_device_restart("update installed"); /* the Tab5 keeps the history first */
    }
    bool armed = meshcore_form_armed(h->install_at, CONFIRM_MS);
    if (!armed)
        h->install_at = 0;
    bool shown = h->offered || h->installing || h->install_done;
    show(h->install, shown);
    show(h->install_status, shown && lv_label_get_text(h->install_status)[0] != '\0');
    char label[64];
    if (h->installing)
        snprintf(label, sizeof(label), "%s", _("INSTALLING…"));
    else if (armed)
        snprintf(label, sizeof(label), "%s", _("CONFIRM"));
    else
        snprintf(label, sizeof(label), _("INSTALL %s"), h->offer.tag);
    meshcore_form_set_button(h->install, label);
    /* 0.9.33: the battery. Before: INSTALL greyed with the reason; during the
     * download: stopped cleanly if the level falls without the cable. */
    char power[160];
    bool blocked = h->offered && !h->installing && !h->install_done && power_text(power, sizeof(power));
    if (blocked && strcmp(lv_label_get_text(h->install_status), power) != 0) {
        meshcore_form_set(h->install_status, power);
        show(h->install_status, true);
    } else if (!blocked && h->power_told && !h->installing && !h->install_done) {
        meshcore_form_set(h->install_status, "");
        show(h->install_status, false);
    }
    h->power_told = blocked;
    if (h->installing && !h->stop_asked) {
        bool known = false, cable = false;
        uint8_t level = 0;
        meshcore_device_power(&known, &level, &cable);
        if (meshcore_update_power_stop(known, level, cable)) {
            h->stop_asked = true;
            meshcore_notice("update", "battery at %u %% without the cable: download stopped", (unsigned int)level);
            meshcore_device_install_stop();
        }
    }
    if (!h->installing)
        h->stop_asked = false;
    lv_obj_set_state(h->install, LV_STATE_DISABLED, h->installing || h->install_done || h->checking || blocked);
    lv_obj_set_state(h->check, LV_STATE_DISABLED, h->checking || h->installing || h->install_done);
}

/* 0.9.33: why the battery does not allow INSTALL now (false: it does). */
static bool power_text(char *out, size_t size)
{
    bool known = false, cable = false;
    uint8_t level = 0;
    meshcore_device_power(&known, &level, &cable);
    meshcore_update_power_t p = meshcore_update_power(known, level, cable);
    if (p == MESHCORE_UPDATE_POWER_LOW)
        snprintf(out, size, _("Battery at %u %%: plug the USB-C cable to install (%u %% at least on battery)."),
                 (unsigned int)level, MESHCORE_UPDATE_MIN_BATTERY);
    else if (p == MESHCORE_UPDATE_POWER_UNKNOWN)
        snprintf(out, size, "%s", _("Battery level not known yet: plug the USB-C cable to install, or wait a moment."));
    return p != MESHCORE_UPDATE_POWER_OK;
}

static void install_clicked(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    if (h->installing || h->install_done || !h->offered)
        return;
    if (!meshcore_form_armed(h->install_at, CONFIRM_MS)) { /* a second touch within 4 s */
        h->install_at = meshcore_form_arm();
        meshcore_form_set(h->install_status,
                          _("The Tab5 downloads the new version, checks its signature, then restarts on it. Touch CONFIRM."));
        refresh_install(h);
        return;
    }
    h->install_at = 0;
    const char *why = NULL;
    char power[160];
    if (power_text(power, sizeof(power)))
        why = power;
    else if (meshcore_map_config()->offline_only)
        why = _("Offline mode on (Options quick settings): turn it off to install.");
    else if (!meshcore_map_network())
        why = _("No Internet access: connect the Wi-Fi to install.");
    else if (!meshcore_device_install_start(h->offer.image_url, h->offer.image_size))
        why = _("An installation is already running.");
    meshcore_notice("update", "INSTALL %s: %s (%u bytes)", h->offer.tag, why ? "refused" : "started",
                   (unsigned int)h->offer.image_size);
    if (why != NULL) {
        meshcore_form_set(h->install_status, why);
        refresh_install(h);
        return;
    }
    h->installing = true;
    h->install_pct = h->install_text_pct = -1;
    lv_bar_set_value(h->install_bar, 0, LV_ANIM_OFF);
    refresh_install(h);
}

static void refresh_update(holder_t *h)
{
    const meshcore_prefs_t *p = meshcore_device_prefs();
    lv_obj_set_state(h->auto_check, LV_STATE_CHECKED, p->update_check);
    lv_obj_set_state(h->beta, LV_STATE_CHECKED, p->update_beta);
    if (h->checking) {
        meshcore_update_result_t r = meshcore_update_check_result(&updates);
        if (r.state != MESHCORE_UPDATE_CHECKING) {
            h->checking = false;
            if (r.state == MESHCORE_UPDATE_NEWER) /* the pastille (0.9.29) */
            {
                snprintf(available_tag, sizeof(available_tag), "%s", r.newest.tag);
                available_beta = r.newest.prerelease;
            }
            else if (r.state == MESHCORE_UPDATE_UP_TO_DATE || r.state == MESHCORE_UPDATE_AHEAD ||
                     r.state == MESHCORE_UPDATE_NOTHING)
                available_tag[0] = '\0';
            if (h->auto_run) {
                h->auto_run = false;
                if (r.state == MESHCORE_UPDATE_FAILED || r.state == MESHCORE_UPDATE_LIMITED) /* again sooner */
                    auto_last_ms = lv_tick_get() - (MESHCORE_UPDATE_AUTO_EVERY_MS - MESHCORE_UPDATE_AUTO_RETRY_MS);
                else if (r.state == MESHCORE_UPDATE_NEWER && strcmp(auto_told, r.newest.tag) != 0) {
                    snprintf(auto_told, sizeof(auto_told), "%s", r.newest.tag); /* once per version */
                    if (auto_notice != NULL)
                        auto_notice(auto_notice_context, r.newest.tag, r.newest.prerelease);
                }
            }
            char line[320], clock[48] = "";
            time_t now = time(NULL);
            struct tm local;
            if (now > 1600000000 && localtime_r(&now, &local) != NULL)
            {
                char hm[12];
                meshcore_statusbar_hm_text((unsigned int)local.tm_hour, (unsigned int)local.tm_min, hm, sizeof(hm));
                snprintf(clock, sizeof(clock), _(" (checked at %s)"), hm);
            }
            h->offered = r.state == MESHCORE_UPDATE_NEWER && meshcore_device_can_install() &&
                         meshcore_update_image_ok(&r.newest, MESHCORE_CORE5_REPOSITORY);
            if (h->offered)
                h->offer = r.newest;
            result_text(&r, line, sizeof(line) - sizeof(clock));
            /* The serial log stays in English, whatever the language (0.9.12). */
            static const char *const states[] = {"not checked", "checking", "up to date", "installed is newer", "newer published",
                                                 "nothing published", "repository not found", "hourly limit", "failed"};
            unsigned int si = (unsigned int)r.state;
            meshcore_notice("update", "GitHub answer: HTTP %d, %s%s%s", r.http_status,
                            si < sizeof(states) / sizeof(states[0]) ? states[si] : "?", r.newest.tag[0] ? ", newest " : "",
                            r.newest.tag);
            strncat(line, clock, sizeof(line) - strlen(line) - 1);
            meshcore_form_set(h->update_status, line);
        }
    }
    meshcore_form_set_button(h->check, h->checking ? _("SEARCHING…") : _("SEARCH"));
    refresh_install(h); /* also enables SEARCH or not */
}

static void update_clicked(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    if (h->checking)
        return;
    /* Why not, said precisely (0.8.3: "Pas d'accès Internet" while the
     * Wi-Fi worked: Hors ligne was on, or the check had not answered yet). */
    const char *why = NULL;
    const meshcore_wifi_t *wifi = meshcore_connectivity_wifi();
    const meshcore_wifi_status_t *ws = wifi != NULL ? meshcore_wifi_status(wifi) : NULL;
    if (!updates_ready)
        why = _("No network connection on this device.");
    else if (meshcore_map_config()->offline_only)
        why = _("Offline mode on (Options quick settings): no Internet requests. Turn it off to check.");
    else if (!meshcore_map_network())
        why = ws == NULL || ws->link != MESHCORE_WIFI_LINK_CONNECTED
                  ? _("Wi-Fi not connected: cannot check for now.")
              : ws->internet == MESHCORE_INTERNET_NONE
                  ? _("Wi-Fi connected, but the Internet does not answer (last test): try again in a moment.")
                  : _("Internet access being checked: try again in a few seconds.");
    meshcore_notice("update", "SEARCH: %s (Internet %s, Offline %s, Wi-Fi %s)", why ? "refused" : "started",
                   meshcore_map_network() ? "yes" : "no", meshcore_map_config()->offline_only ? "yes" : "no",
                   ws == NULL ? "missing" : ws->link == MESHCORE_WIFI_LINK_CONNECTED ? "connected" : "not connected");
    if (why != NULL) {
        meshcore_form_set(h->update_status, why);
        return;
    }
    if (!meshcore_update_check_start(&updates, meshcore_device_prefs()->update_beta)) {
        meshcore_form_set(h->update_status, _("A check is already running, try again in a moment."));
        return;
    }
    h->checking = true;
    meshcore_form_set(h->update_status, _("Looking for a new version on GitHub…"));
    refresh_update(h);
}

static void update_switched(lv_event_t *e)
{
    holder_t *h = lv_event_get_user_data(e);
    meshcore_prefs_t p = prefs_copy();
    bool was_check = p.update_check, was_beta = p.update_beta;
    p.update_check = lv_obj_has_state(h->auto_check, LV_STATE_CHECKED);
    p.update_beta = lv_obj_has_state(h->beta, LV_STATE_CHECKED);
    meshcore_device_set_prefs(&p);
    /* 0.9.29: a choice that widens what is wanted (the automatic check on,
     * betas on) asks GitHub again in a few seconds, not tomorrow; one that
     * narrows it hides what no longer fits (meshcore_update_settings_available). */
    if ((p.update_check && !was_check) || (p.update_check && p.update_beta && !was_beta)) {
        auto_ran = false;
        net_was = false; /* counts from now, as if Internet had just come */
        auto_told[0] = '\0';
    }
    if (p.update_beta != was_beta)
        available_tag[0] = '\0'; /* the next answer says again, for the new choice */
    refresh_update(h);
}

lv_obj_t *meshcore_update_settings_create(lv_obj_t *column, bool compact)
{
    holder_t *h = new_holder(column, UPDATE, compact);
    if (h == NULL)
        return NULL;
    bool c = compact;
    char version[96];
    snprintf(version, sizeof(version), _("Installed version: CORE5 %s"), MESHCORE_CORE5_VERSION);
    /* 1.1.5 → 1.1.6 (Pierre: SEARCH and INSTALL sat one under the other,
     * just above the switches, which a finger could catch by mistake): the
     * version and its status on the left, the two buttons side by side on
     * the right, larger; the switches further down, after a divider. */
    lv_obj_t *sec = meshcore_form_section(h->holder, _("Update"), c), *row, *top = NULL, *words = NULL, *buttons = NULL,
             *divider = NULL;
    if (sec != NULL && (top = meshcore_form_row(sec, c)) != NULL && (words = lv_obj_create(top)) != NULL &&
        (buttons = lv_obj_create(top)) != NULL) {
        lv_obj_set_flex_flow(top, c ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, c ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_column(top, c ? 6 : 24, 0);
        meshcore_ui_surface(words);
        lv_obj_set_size(words, c ? lv_pct(100) : 0, LV_SIZE_CONTENT);
        if (!c)
            lv_obj_set_flex_grow(words, 1);
        lv_obj_set_flex_flow(words, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(words, c ? 2 : 6, 0);
        meshcore_ui_surface(buttons);
        lv_obj_set_size(buttons, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(buttons, c ? 8 : 20, 0);
    }
    if (buttons == NULL || meshcore_form_text(words, version, false, 0xF0E8FF, true, c) == NULL ||
        (h->update_status = meshcore_form_text(words, _("Last check: never."), true, 0xCBB8EA, true, c)) == NULL ||
        (h->check = meshcore_form_button(buttons, _("SEARCH"), true, c, update_clicked, h)) == NULL ||
        (h->install = meshcore_form_button(buttons, _("INSTALL"), true, c, install_clicked, h)) == NULL ||
        (h->install_status = meshcore_form_text(sec, "", true, 0xCBB8EA, true, c)) == NULL ||
        (h->install_bar = lv_bar_create(sec)) == NULL || (divider = lv_obj_create(sec)) == NULL ||
        (h->auto_check = meshcore_form_switch(sec, _("Check for updates automatically"), c, update_switched, h)) == NULL ||
        (h->beta = meshcore_form_switch(sec, _("Offer beta versions too"), c, update_switched, h)) == NULL ||
        meshcore_form_text(sec, _("SEARCH compares this version with the “Releases” published on GitHub ("
                                  MESHCORE_CORE5_REPOSITORY
                                  "). Automatic: one minute after startup, then once a day, a banner when a new version comes out. "
                                  "INSTALL downloads the new version over Wi-Fi and checks that it is signed with the CORE5 key; "
                                  "if it does not start, the Tab5 goes back to this version by itself."),
                           true, 0x81758E, true, c) == NULL ||
        (h->timer = lv_timer_create(tick, 150, h)) == NULL)
        return fail(h, "Update");
    (void)row;
    /* Buttons a fingertip wide and tall; a line and some air before the switches. */
    lv_obj_set_size(h->check, LV_SIZE_CONTENT, c ? 36 : 56);
    lv_obj_set_size(h->install, LV_SIZE_CONTENT, c ? 36 : 56);
    lv_obj_set_style_min_width(h->check, c ? 0 : 200, 0);
    lv_obj_set_style_min_width(h->install, c ? 0 : 200, 0);
    lv_obj_set_style_pad_hor(h->check, c ? 10 : 24, 0);
    lv_obj_set_style_pad_hor(h->install, c ? 10 : 24, 0);
    if (lv_obj_get_child(h->check, 0) != NULL)
        lv_obj_center(lv_obj_get_child(h->check, 0));
    if (lv_obj_get_child(h->install, 0) != NULL)
        lv_obj_center(lv_obj_get_child(h->install, 0));
    meshcore_ui_surface(divider);
    lv_obj_set_size(divider, lv_pct(100), 1);
    lv_obj_set_style_bg_color(divider, lv_color_hex(0x3A2C58), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, 0);
    lv_obj_set_style_margin_top(divider, c ? 10 : 28, 0);
    lv_obj_set_style_margin_bottom(divider, c ? 6 : 14, 0);
    lv_obj_set_clickable(divider, false);
    /* The two switches a little apart from each other as well. */
    lv_obj_set_style_pad_ver(lv_obj_get_parent(h->auto_check), c ? 4 : 10, 0);
    lv_obj_set_style_pad_ver(lv_obj_get_parent(h->beta), c ? 4 : 10, 0);
    /* The bar (0.9.22): thin, violet, under the progress text. */
    lv_bar_set_range(h->install_bar, 0, 100);
    lv_obj_set_size(h->install_bar, lv_pct(100), c ? 8 : 14);
    lv_obj_set_style_radius(h->install_bar, c ? 4 : 7, LV_PART_MAIN);
    lv_obj_set_style_radius(h->install_bar, c ? 4 : 7, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(h->install_bar, lv_color_hex(0x1B1230), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(h->install_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(h->install_bar, lv_color_hex(0x4A3570), LV_PART_MAIN);
    lv_obj_set_style_border_width(h->install_bar, 1, LV_PART_MAIN);
    lv_obj_set_style_bg_color(h->install_bar, lv_color_hex(0xA855F7), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(h->install_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(h->install_bar, 0, 0);
    lv_obj_move_to_index(h->install_bar, lv_obj_get_index(h->install_status) + 1);
    lv_obj_set_hidden(h->install_bar, true);
    h->install_pct = h->install_text_pct = -1;
    remember_sections(h);
    the_update = h;
    refresh_update(h);
    return h->holder;
}

/* ---- Common ------------------------------------------------------------------------------ */

/* Asked from outside (a card inserted, a test): read everything again. */
void meshcore_device_settings_update(lv_obj_t *holder)
{
    holder_t *h = state(holder);
    if (h == NULL)
        return;
    h->card_known = false;
    h->info_at = 0;
    update_holder(h);
}

static void update_holder(holder_t *h)
{
    switch (h->kind) {
    case DISPLAY:
        refresh_display(h);
        break;
    case BLUETOOTH:
        refresh_bt(h);
        break;
    case TOOLS:
        refresh_tools(h);
        break;
    case UPDATE:
        refresh_update(h);
        break;
    }
}

bool meshcore_device_settings_snapshot(lv_obj_t *holder, meshcore_device_settings_snapshot_t *out)
{
    holder_t *h = state(holder);
    if (h == NULL || out == NULL)
        return false;
    switch (h->kind) {
    case DISPLAY:
        memcpy(out->theme, h->theme, sizeof(out->theme));
        memcpy(out->palette, h->palette, sizeof(out->palette));
        out->palette_note = h->palette_note;
        out->palette_restart = h->palette_restart;
        out->sound = h->sound;
        out->volume = h->volume;
        out->touch_sound = h->touch_sound;
        out->sound_test = h->sound_test;
        memcpy(out->layout, h->layout, sizeof(out->layout));
        memcpy(out->language, h->lang_pick, sizeof(out->language));
        memcpy(out->language_get, h->lang_get, sizeof(out->language_get));
        out->language_count = h->lang_count;
        for (unsigned int i = 0; i < h->lang_count && i < 8U; ++i)
            snprintf(out->language_code[i], sizeof(out->language_code[i]), "%s", h->langs[i].code);
        out->restart = h->restart;
        out->cjk_get = h->cjk_get;
        snprintf(out->language_note, sizeof(out->language_note), "%s", h->language_note ? lv_label_get_text(h->language_note) : "");
        out->clock_24h = h->clock_24h;
        out->zone_less = h->zone_less;
        out->zone_more = h->zone_more;
        out->time_auto = h->time_auto;
        out->tz_auto = h->tz_auto;
        out->pin = h->pin;
        out->pin_change = h->pin_change;
        out->pin_pad = h->pin_pad;
        snprintf(out->pin_note, sizeof(out->pin_note), "%s", h->pin_note ? lv_label_get_text(h->pin_note) : "");
        out->wipe = h->wipe;
        memcpy(out->text_size, h->text_size, sizeof(out->text_size));
        out->text_restart = h->text_restart;
        snprintf(out->text_note, sizeof(out->text_note), "%s", h->text_note ? lv_label_get_text(h->text_note) : "");
        snprintf(out->wipe_note, sizeof(out->wipe_note), "%s", h->wipe_note ? lv_label_get_text(h->wipe_note) : "");
        out->hour_less = h->hour_less;
        out->hour_more = h->hour_more;
        out->minute_less = h->minute_less;
        out->minute_more = h->minute_more;
        out->set_time = h->set_time;
        out->backlight = h->backlight;
        out->backlight_less = h->backlight_less;
        out->backlight_more = h->backlight_more;
        out->sleep_less = h->sleep_less;
        out->sleep_more = h->sleep_more;
        out->lock_less = h->lock_less;
        out->lock_more = h->lock_more;
        out->saver = h->saver;
        memcpy(out->saver_style, h->saver_style, sizeof(out->saver_style));
        memcpy(out->night_auto, h->night_auto, sizeof(out->night_auto));
        out->night_from_more = h->night_from_more;
        out->night_to_less = h->night_to_less;
        snprintf(out->night_note, sizeof(out->night_note), "%s", lv_label_get_text(h->night_note));
        out->animations = h->animations;
        out->off_less = h->off_less;
        out->off_more = h->off_more;
        snprintf(out->off, sizeof(out->off), "%s", lv_label_get_text(h->off));
        snprintf(out->zone, sizeof(out->zone), "%s", lv_label_get_text(h->zone));
        snprintf(out->time, sizeof(out->time), "%s", lv_label_get_text(h->time));
        snprintf(out->backlight_text, sizeof(out->backlight_text), "%s", lv_label_get_text(h->backlight_text));
        snprintf(out->sleep, sizeof(out->sleep), "%s", lv_label_get_text(h->sleep));
        snprintf(out->lock, sizeof(out->lock), "%s", lv_label_get_text(h->lock));
        break;
    case BLUETOOTH:
        out->bt = h->bt;
        out->bt_scan = h->bt_scan;
        memcpy(out->bt_found, h->bt_found, sizeof(out->bt_found));
        memcpy(out->bt_pair, h->bt_pair, sizeof(out->bt_pair));
        memcpy(out->bt_paired, h->bt_paired, sizeof(out->bt_paired));
        memcpy(out->bt_forget, h->bt_forget, sizeof(out->bt_forget));
        out->bt_found_rows = h->bt_found_rows;
        out->bt_paired_rows = h->bt_paired_rows;
        snprintf(out->bt_status, sizeof(out->bt_status), "%s", lv_label_get_text(h->bt_status));
        break;
    case TOOLS:
        out->reset = h->reset;
        out->export_backup = h->export_backup;
        out->restore = h->restore;
        out->logs = h->logs;
        out->logs_usb = h->logs_usb;
        out->backup_usb = h->backup_usb;
        out->report_qr = h->report_qr;
        out->logs_erase = h->logs_erase;
        out->light_test = h->light_test;
        out->light_sheet = h->light_sheet;
        snprintf(out->light_status, sizeof(out->light_status), "%s", lv_label_get_text(h->light_status));
        snprintf(out->light_big, sizeof(out->light_big), "%s", h->light_big != NULL ? lv_label_get_text(h->light_big) : "");
        out->card_recover = h->card_recover;
        snprintf(out->card_status, sizeof(out->card_status), "%s", lv_label_get_text(h->card_status));
        snprintf(out->info, sizeof(out->info), "%s", lv_label_get_text(h->info));
        snprintf(out->backup_status, sizeof(out->backup_status), "%s", lv_label_get_text(h->backup_status));
        snprintf(out->logs_status, sizeof(out->logs_status), "%s", lv_label_get_text(h->logs_status));
        break;
    case UPDATE:
        out->check = h->check;
        out->auto_check = h->auto_check;
        out->beta = h->beta;
        snprintf(out->update_status, sizeof(out->update_status), "%s", lv_label_get_text(h->update_status));
        out->install = h->install;
        out->install_bar = h->install_bar;
        snprintf(out->install_status, sizeof(out->install_status), "%s", lv_label_get_text(h->install_status));
        break;
    }
    return true;
}
