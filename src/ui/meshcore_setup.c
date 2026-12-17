#include "meshcore_setup.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_lang.h"
#include "app/meshcore_radio_link.h"
#include "app/meshcore_radio_presets.h"
#include "app/meshcore_trace.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_ble_panel.h"
#include "meshcore_keyboard.h"
#include "meshcore_mesh_settings.h"
#include "meshcore_pinpad.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>

#define TICK_MS 300U
#define RESTART_AFTER_MS 1500U
#define LANGS (MESHCORE_LANG_MAX + 1U) /* English, then the packs */
#define PRESETS 40U

enum { PIN_OFF, PIN_NEW, PIN_CONFIRM, PIN_SAVED };

typedef struct {
    lv_obj_t *sheet, *title, *counter, *note, *body, *pages[MESHCORE_SETUP_STEPS], *back, *skip, *next;
    lv_timer_t *timer;
    meshcore_model_t *model;
    bool compact;
    meshcore_setup_step_t step;
    /* language */
    lv_obj_t *lang_pick[LANGS];
    char lang_code[LANGS][MESHCORE_I18N_CODE_SIZE], lang_name[LANGS][MESHCORE_I18N_NAME_SIZE];
    unsigned int lang_count, lang_chosen;
    /* radio link (0.9.35) */
    lv_obj_t *link[MESHCORE_RADIO_LINK_MODES], *ble;
    char link_text[400];
    /* name */
    lv_obj_t *field, *keyboard;
    bool name_filled;
    /* radio */
    lv_obj_t *list, *preset[PRESETS];
    size_t preset_count;
    int preset_chosen; /* -1 none */
    bool preset_read;
    /* PIN */
    lv_obj_t *pin_set, *pad;
    int pin_step;
    char pin_first[MESHCORE_PIN_MAX + 1];
    /* end */
    bool restarting;
    uint32_t finish_at;
    char note_text[400]; /* 0.9.35: the radio line is longer */
} setup_t;

static setup_t *current;

bool meshcore_setup_needed(void) { return !meshcore_device_prefs()->setup_done; }

lv_obj_t *meshcore_setup_current(void) { return current != NULL ? current->sheet : NULL; }

static bool radio_ready(const setup_t *s)
{
    return s->model != NULL && meshcore_model_radio(s->model) != NULL && meshcore_model_self_name(s->model)[0] != '\0';
}

static void set_note(setup_t *s, const char *text)
{
    snprintf(s->note_text, sizeof(s->note_text), "%s", text);
    meshcore_form_set(s->note, s->note_text);
}

static void show_keyboard(setup_t *s, bool shown)
{
    if (s->keyboard == NULL)
        return;
    meshcore_keyboard_show(s->keyboard, shown);
    lv_keyboard_set_textarea(s->keyboard, shown ? s->field : NULL);
    meshcore_keyboard_set_target(s->keyboard, shown ? s->field : NULL);
    if (shown) {
        meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_TEXT);
        lv_obj_move_foreground(s->keyboard);
    }
}

/* What a step shows, with the radio or without. */
static void refresh(setup_t *s)
{
    char counter[48];
    snprintf(counter, sizeof(counter), _("Step %u of %u"), (unsigned)s->step + 1U, (unsigned)MESHCORE_SETUP_STEPS);
    meshcore_form_set(s->counter, counter);
    for (unsigned int i = 0; i < MESHCORE_SETUP_STEPS; ++i)
        lv_obj_set_hidden(s->pages[i], i != (unsigned int)s->step);
    lv_obj_set_hidden(s->back, s->step == MESHCORE_SETUP_LANGUAGE);
    meshcore_form_set_button(s->next, s->step == MESHCORE_SETUP_PIN ? _("FINISH") : _("NEXT"));
    bool ready = radio_ready(s);
    switch (s->step) {
    case MESHCORE_SETUP_LANGUAGE:
        meshcore_form_set(s->title, _("Language"));
        meshcore_form_choose(s->lang_pick, s->lang_count, s->lang_chosen);
        set_note(s, s->lang_count > 1 ? _("The language applies when CORE5 restarts, at the end.")
                                       : _("Other languages: Options > Keyboard and language, once on Wi-Fi."));
        break;
    case MESHCORE_SETUP_LINK: {
        meshcore_form_set(s->title, _("Your MeshCore radio"));
        unsigned int mode = meshcore_device_prefs()->radio_link;
        for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
            lv_obj_set_state(s->link[i], LV_STATE_CHECKED, i == mode);
        lv_obj_set_hidden(s->ble, mode != MESHCORE_RADIO_LINK_BLUETOOTH);
        char text[400];
        meshcore_mesh_settings_link_text(text, sizeof(text));
        snprintf(s->link_text, sizeof(s->link_text), "%s", text);
        set_note(s, text);
        break;
    }
    case MESHCORE_SETUP_NAME:
        meshcore_form_set(s->title, _("Name of your node"));
        if (ready && !s->name_filled) {
            lv_textarea_set_text(s->field, meshcore_model_self_name(s->model));
            s->name_filled = true;
        }
        lv_obj_set_state(s->field, LV_STATE_DISABLED, !ready);
        set_note(s, ready ? _("Seen by the other nodes in your adverts. 31 bytes at most.")
                          : _("Waiting for the radio module… You can also name the node later in Options > Profile and adverts."));
        break;
    case MESHCORE_SETUP_RADIO: {
        meshcore_form_set(s->title, _("Radio settings for your region"));
        if (ready && !s->preset_read) {
            s->preset_chosen = meshcore_radio_preset_find(meshcore_model_radio(s->model));
            s->preset_read = true;
        }
        for (size_t i = 0; i < s->preset_count; ++i) {
            lv_obj_set_state(s->preset[i], LV_STATE_CHECKED, (int)i == s->preset_chosen);
            lv_obj_set_state(s->preset[i], LV_STATE_DISABLED, !ready);
        }
        set_note(s, ready ? _("Every node of your mesh must use the same settings. In France: EU/UK (Narrow).")
                          : _("Waiting for the radio module… You can also choose later in Options > LoRa radio."));
        break;
    }
    case MESHCORE_SETUP_PIN:
        meshcore_form_set(s->title, _("PIN code (optional)"));
        lv_obj_set_hidden(s->pad, s->pin_step != PIN_NEW && s->pin_step != PIN_CONFIRM);
        lv_obj_set_hidden(s->pin_set, s->pin_step != PIN_OFF);
        if (s->pin_step == PIN_SAVED)
            set_note(s, _("Code saved: asked at startup and to unlock."));
        else if (s->pin_step == PIN_OFF)
            set_note(s, _("4 to 6 digits, asked at startup and to unlock. You can also set it later in Options > Screen and lock."));
        break;
    default:
        break;
    }
}

static void sheet_deleted(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    if (s->timer != NULL)
        lv_timer_delete(s->timer);
    memset(s->pin_first, 0, sizeof(s->pin_first));
    if (current == s)
        current = NULL;
    lv_free(s);
}

static void finish(setup_t *s)
{
    meshcore_prefs_t p = *meshcore_device_prefs();
    const char *code = s->lang_code[s->lang_chosen];
    bool other = strcmp(code, meshcore_i18n_code()) != 0;
    snprintf(p.language, sizeof(p.language), "%s", code);
    p.setup_done = true;
    meshcore_device_set_prefs(&p);
    meshcore_notice("ui", "set-up assistant done (language %s)", code);
    show_keyboard(s, false);
    if (other && meshcore_device_can_restart()) {
        s->restarting = true;
        s->finish_at = lv_tick_get();
        lv_obj_set_hidden(s->back, true);
        lv_obj_set_hidden(s->skip, true);
        lv_obj_set_hidden(s->next, true);
        char text[96];
        snprintf(text, sizeof(text), _("CORE5 restarts in %s…"), s->lang_name[s->lang_chosen]);
        set_note(s, text);
        return;
    }
    lv_obj_delete_async(s->sheet); /* called from one of its buttons */
}

/* The step's choice, sent when leaving it; false: stay (a bad name). */
static bool leave(setup_t *s)
{
    if (!radio_ready(s))
        return true;
    if (s->step == MESHCORE_SETUP_NAME) {
        const char *typed = lv_textarea_get_text(s->field);
        char name[MESHCORE_MODEL_NAME_SIZE];
        while (*typed == ' ')
            ++typed;
        size_t n = strlen(typed);
        while (n > 0 && typed[n - 1] == ' ')
            --n;
        if (n == 0 || n >= sizeof(name)) {
            set_note(s, _("Give the node a name (31 bytes at most)."));
            return false;
        }
        memcpy(name, typed, n);
        name[n] = '\0';
        if (strcmp(name, meshcore_model_self_name(s->model)) == 0)
            return true;
        if (!meshcore_model_name_valid(name)) {
            set_note(s, _("Invalid name: characters not supported."));
            return false;
        }
        if (!meshcore_model_request_name(s->model, name))
            meshcore_notice("ui", "set-up: name not sent (a change already runs)");
    } else if (s->step == MESHCORE_SETUP_RADIO && s->preset_chosen >= 0) {
        const meshcore_radio_config_t *now = meshcore_model_radio(s->model);
        if (meshcore_radio_preset_find(now) != s->preset_chosen) {
            meshcore_radio_config_t want = *now;
            meshcore_radio_preset_apply(meshcore_radio_preset((size_t)s->preset_chosen), &want);
            if (!meshcore_model_request_radio(s->model, &want))
                meshcore_notice("ui", "set-up: radio settings not sent");
        }
    }
    return true;
}

static void go(setup_t *s, int dir)
{
    show_keyboard(s, false);
    if (dir > 0) {
        if (s->step == MESHCORE_SETUP_PIN) {
            finish(s);
            return;
        }
        s->step = (meshcore_setup_step_t)(s->step + 1);
    } else if (s->step > MESHCORE_SETUP_LANGUAGE) {
        s->step = (meshcore_setup_step_t)(s->step - 1);
    }
    refresh(s);
}

static void nav_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    if (s->restarting)
        return;
    if (t == s->back) {
        go(s, -1);
    } else if (t == s->skip) { /* the whole assistant, nothing more sent */
        s->step = MESHCORE_SETUP_PIN;
        s->pin_step = s->pin_step == PIN_SAVED ? PIN_SAVED : PIN_OFF;
        finish(s);
    } else if (leave(s)) {
        go(s, 1);
    }
}

static void lang_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < s->lang_count; ++i)
        if (t == s->lang_pick[i])
            s->lang_chosen = i;
    refresh(s);
}

/* 0.9.35: the port of the radio, kept in prefs.txt at once (the firmware
 * follows it), as in Options > LoRa radio. */
static void link_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i) {
        if (t != s->link[i])
            continue;
        meshcore_prefs_t p = *meshcore_device_prefs();
        if (p.radio_link != i) {
            p.radio_link = i;
            meshcore_device_set_prefs(&p);
            meshcore_notice("ui", "set-up: radio link %s", meshcore_radio_link_mode_name((meshcore_radio_link_mode_t)i));
            if (i == MESHCORE_RADIO_LINK_BLUETOOTH)
                meshcore_ble_panel_activate(s->ble); /* 0.9.37: the search starts with the mode */
        }
    }
    refresh(s);
}

static void preset_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    for (size_t i = 0; i < s->preset_count; ++i)
        if (t == s->preset[i])
            s->preset_chosen = (int)i;
    refresh(s);
}

static void field_event(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && !lv_obj_has_state(s->field, LV_STATE_DISABLED)) {
        show_keyboard(s, true);
    } else if (code == LV_EVENT_INSERT) { /* the radio keeps 31 bytes of name */
        const char *added = lv_event_get_param(e);
        if (added != NULL && strlen(lv_textarea_get_text(s->field)) + strlen(added) > MESHCORE_MODEL_NAME_SIZE - 1U)
            lv_textarea_set_insert_replace(s->field, "");
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    (void)keyboard;
    setup_t *s = user_data;
    show_keyboard(s, false);
    if (action == MESHCORE_KEYBOARD_ENTER && leave(s))
        go(s, 1);
}

static void pin_set_clicked(lv_event_t *e)
{
    setup_t *s = lv_event_get_user_data(e);
    s->pin_step = PIN_NEW;
    meshcore_pinpad_set_title(s->pad, _("NEW CODE"));
    meshcore_pinpad_set_message(s->pad, "", false);
    meshcore_pinpad_clear(s->pad);
    set_note(s, "");
    refresh(s);
}

static void pin_entered(lv_obj_t *pad, const char *pin, void *user_data)
{
    setup_t *s = user_data;
    if (s->pin_step == PIN_NEW) {
        snprintf(s->pin_first, sizeof(s->pin_first), "%s", pin);
        s->pin_step = PIN_CONFIRM;
        meshcore_pinpad_set_title(pad, _("CONFIRM THE CODE"));
        meshcore_pinpad_set_message(pad, "", false);
        return;
    }
    if (s->pin_step != PIN_CONFIRM)
        return;
    bool same = strcmp(pin, s->pin_first) == 0;
    memset(s->pin_first, 0, sizeof(s->pin_first));
    if (!same) {
        s->pin_step = PIN_NEW;
        meshcore_pinpad_set_title(pad, _("NEW CODE"));
        meshcore_pinpad_set_message(pad, _("The two codes differ: try again"), true);
        return;
    }
    if (meshcore_device_pin_change(pin)) {
        s->pin_step = PIN_SAVED;
    } else {
        s->pin_step = PIN_OFF;
        set_note(s, _("The code could not be saved to the microSD."));
    }
    refresh(s);
}

static void tick(lv_timer_t *timer)
{
    setup_t *s = lv_timer_get_user_data(timer);
    if (s->restarting) {
        if (lv_tick_elaps(s->finish_at) >= RESTART_AFTER_MS) {
            s->restarting = false; /* once */
            meshcore_device_restart("set-up assistant, new language");
        }
        return;
    }
    if (s->step == MESHCORE_SETUP_NAME || s->step == MESHCORE_SETUP_RADIO) {
        bool was = lv_obj_has_state(s->step == MESHCORE_SETUP_NAME ? s->field : s->preset[0], LV_STATE_DISABLED);
        if (was == radio_ready(s)) /* the radio came (or went) meanwhile */
            refresh(s);
    } else if (s->step == MESHCORE_SETUP_LINK) { /* what answers, live */
        char text[400];
        meshcore_mesh_settings_link_text(text, sizeof(text));
        if (strcmp(text, s->link_text) != 0)
            refresh(s);
    }
}

static lv_obj_t *page(setup_t *s)
{
    lv_obj_t *p = lv_obj_create(s->body);
    if (p == NULL)
        return NULL;
    meshcore_ui_surface(p);
    lv_obj_set_size(p, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(p, s->compact ? 6 : 12, 0);
    lv_obj_set_clickable(p, false);
    return p;
}

static bool build_language(setup_t *s)
{
    lv_obj_t *p = s->pages[MESHCORE_SETUP_LANGUAGE] = page(s);
    lv_obj_t *row = p != NULL ? meshcore_form_row(p, s->compact) : NULL;
    if (row == NULL)
        return false;
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    snprintf(s->lang_code[0], sizeof(s->lang_code[0]), "en");
    snprintf(s->lang_name[0], sizeof(s->lang_name[0]), "English");
    s->lang_count = 1;
    meshcore_lang_entry_t found[MESHCORE_LANG_MAX];
    size_t n = meshcore_lang_list(meshcore_device_storage(), found, MESHCORE_LANG_MAX);
    for (size_t i = 0; i < n && s->lang_count < LANGS; ++i) {
        /* 0.9.26: the built-in packs too, from the very first start. */
        if (!(found[i].on_card || found[i].built_in) || strcmp(found[i].code, "en") == 0)
            continue;
        snprintf(s->lang_code[s->lang_count], sizeof(s->lang_code[0]), "%.8s", found[i].code);
        snprintf(s->lang_name[s->lang_count], sizeof(s->lang_name[0]), "%.31s", found[i].name);
        ++s->lang_count;
    }
    for (unsigned int i = 0; i < s->lang_count; ++i) {
        if ((s->lang_pick[i] = meshcore_form_button(row, s->lang_name[i], false, s->compact, lang_clicked, s)) == NULL)
            return false;
        if (strcmp(s->lang_code[i], meshcore_device_prefs()->language) == 0)
            s->lang_chosen = i;
    }
    return true;
}

static bool build_link(setup_t *s)
{
    lv_obj_t *p = s->pages[MESHCORE_SETUP_LINK] = page(s);
    lv_obj_t *what = p != NULL ? meshcore_form_text(p, _("CORE5 talks to a MeshCore radio: a companion (RAK, Heltec, "
                                                         "LilyGO, Seeed…) on the USB-A port or over Bluetooth, or a "
                                                         "Unit C6L on the Grove port. AUTOMATIC finds it by USB or "
                                                         "Grove; Bluetooth is paired here."),
                                                    false, 0xCBB8EA, true, s->compact)
                               : NULL;
    lv_obj_t *row = what != NULL ? meshcore_form_row(p, s->compact) : NULL;
    if (row == NULL)
        return false;
    lv_obj_set_width(what, lv_pct(100));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    /* Shown in the order most users need them. */
    static const struct {
        meshcore_radio_link_mode_t mode;
        const char *label;
    } order[MESHCORE_RADIO_LINK_MODES] = {{MESHCORE_RADIO_LINK_AUTO, N_("AUTOMATIC")},
                                          {MESHCORE_RADIO_LINK_USB, N_("USB COMPANION")},
                                          {MESHCORE_RADIO_LINK_BLUETOOTH, N_("BLUETOOTH COMPANION")},
                                          {MESHCORE_RADIO_LINK_GROVE, N_("UNIT C6L (GROVE)")}};
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES; ++i)
        if ((s->link[order[i].mode] = meshcore_form_button(row, _(order[i].label), false, s->compact, link_clicked, s)) ==
            NULL)
            return false;
    return (s->ble = meshcore_ble_panel_create(p, s->compact)) != NULL;
}

static bool build_name(setup_t *s)
{
    lv_obj_t *p = s->pages[MESHCORE_SETUP_NAME] = page(s);
    if (p == NULL || (s->field = lv_textarea_create(p)) == NULL ||
        lv_obj_add_event_cb(s->field, field_event, LV_EVENT_ALL, s) == NULL)
        return false;
    bool c = s->compact;
    lv_textarea_set_one_line(s->field, true);
    lv_textarea_set_placeholder_text(s->field, "T5 Marmande");
    lv_obj_set_size(s->field, lv_pct(100), c ? 34 : 46);
    lv_obj_set_style_text_font(s->field, meshcore_typography_navigation(c ? 320 : 1280), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_bg_color(s->field, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(s->field, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(s->field, 1, 0);
    lv_obj_set_style_radius(s->field, 10, 0);
    lv_obj_set_style_pad_hor(s->field, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(s->field, c ? 5 : 10, 0);
    meshcore_ui_text_cursor(s->field);
    return true;
}

static bool build_radio(setup_t *s)
{
    lv_obj_t *p = s->pages[MESHCORE_SETUP_RADIO] = page(s);
    if (p == NULL || (s->list = lv_obj_create(p)) == NULL)
        return false;
    meshcore_ui_surface(s->list);
    lv_obj_set_size(s->list, lv_pct(100), s->compact ? 190 : 300);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(s->list, s->compact ? 4 : 8, 0);
    lv_obj_set_style_pad_column(s->list, s->compact ? 4 : 8, 0);
    lv_obj_set_scrollable(s->list, true);
    if (!meshcore_ui_scroller(s->list))
        return false;
    s->preset_chosen = -1;
    s->preset_count = meshcore_radio_preset_count();
    if (s->preset_count > PRESETS)
        s->preset_count = PRESETS;
    for (size_t i = 0; i < s->preset_count; ++i)
        if ((s->preset[i] = meshcore_form_button(s->list, meshcore_radio_preset(i)->name, false, s->compact, preset_clicked, s)) == NULL)
            return false;
    return true;
}

static bool build_pin(setup_t *s)
{
    lv_obj_t *p = s->pages[MESHCORE_SETUP_PIN] = page(s);
    return p != NULL && (s->pin_set = meshcore_form_button(p, _("SET A PIN CODE"), false, s->compact, pin_set_clicked, s)) != NULL &&
           (s->pad = meshcore_pinpad_create(p, s->compact, pin_entered, s)) != NULL;
}

lv_obj_t *meshcore_setup_open(meshcore_model_t *model, bool compact)
{
    lv_obj_t *top = lv_layer_top();
    if (current != NULL || top == NULL)
        return NULL;
    setup_t *s = lv_zalloc(sizeof(*s));
    if (s == NULL)
        return NULL;
    s->sheet = lv_obj_create(top);
    if (s->sheet == NULL || lv_obj_add_event_cb(s->sheet, sheet_deleted, LV_EVENT_DELETE, s) == NULL) {
        if (s->sheet != NULL)
            lv_obj_delete(s->sheet);
        lv_free(s);
        return NULL;
    }
    current = s;
    s->model = model;
    s->compact = compact;
    bool c = compact;
    lv_obj_t *sheet = s->sheet;
    meshcore_ui_surface(sheet);
    lv_obj_set_size(sheet, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(sheet, lv_color_hex(0x07040D), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_clickable(sheet, true);
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(sheet, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(sheet, c ? 10 : 120, 0);
    lv_obj_set_style_pad_ver(sheet, c ? 10 : 28, 0);
    lv_obj_set_style_pad_row(sheet, c ? 6 : 12, 0);
    lv_obj_t *welcome = meshcore_form_text(sheet, _("WELCOME TO CORE5"), false, 0xC99AFF, false, c);
    s->counter = meshcore_form_text(sheet, "", false, 0x81758E, false, c);
    s->title = meshcore_form_text(sheet, "", false, 0xF0E8FF, true, c);
    s->body = lv_obj_create(sheet);
    if (welcome == NULL || s->counter == NULL || s->title == NULL || s->body == NULL) {
        lv_obj_delete(sheet);
        return NULL;
    }
    lv_obj_set_style_text_font(welcome, meshcore_typography_section(), 0);
    lv_obj_set_style_text_letter_space(welcome, 2, 0);
    meshcore_ui_surface(s->body);
    lv_obj_set_width(s->body, lv_pct(100));
    lv_obj_set_flex_grow(s->body, 1);
    lv_obj_set_flex_flow(s->body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_clickable(s->body, false);
    /* 0.9.36: a step taller than the screen (the Bluetooth PIN keypad at
     * 320 x 480) scrolls, with the CORE5 rail. */
    lv_obj_set_scrollable(s->body, true);
    if (!meshcore_ui_scroller(s->body)) {
        lv_obj_delete(sheet);
        return NULL;
    }
    lv_obj_t *nav = NULL;
    if (!build_language(s) || !build_link(s) || !build_name(s) || !build_radio(s) || !build_pin(s) ||
        (s->note = meshcore_form_text(sheet, "", false, 0x9C90B4, true, c)) == NULL || (nav = meshcore_form_row(sheet, c)) == NULL ||
        (s->skip = meshcore_form_button(nav, _("SKIP"), false, c, nav_clicked, s)) == NULL ||
        (s->back = meshcore_form_button(nav, _("BACK"), false, c, nav_clicked, s)) == NULL ||
        (s->next = meshcore_form_button(nav, _("NEXT"), true, c, nav_clicked, s)) == NULL ||
        (s->keyboard = meshcore_keyboard_create(sheet, c, keyboard_action, s)) == NULL ||
        (s->timer = lv_timer_create(tick, TICK_MS, s)) == NULL) {
        lv_obj_delete(sheet); /* frees s */
        return NULL;
    }
    lv_obj_set_width(s->note, lv_pct(100));
    lv_obj_set_width(nav, lv_pct(100));
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    meshcore_keyboard_show(s->keyboard, false);
    s->step = MESHCORE_SETUP_LANGUAGE;
    refresh(s);
    meshcore_notice("ui", "set-up assistant shown");
    return sheet;
}

bool meshcore_setup_snapshot(meshcore_setup_snapshot_t *out)
{
    if (out == NULL || current == NULL)
        return false;
    setup_t *s = current;
    memset(out, 0, sizeof(*out));
    out->step = s->step;
    out->back = s->back;
    out->next = s->next;
    out->skip = s->skip;
    for (unsigned int i = 0; i < s->lang_count && i < sizeof(out->languages) / sizeof(out->languages[0]); ++i)
        out->languages[i] = s->lang_pick[i];
    for (unsigned int i = 0; i < MESHCORE_RADIO_LINK_MODES && i < 4; ++i)
        out->links[i] = s->link[i];
    out->ble = s->ble;
    out->name_field = s->field;
    out->keyboard = s->keyboard;
    out->presets = s->list;
    out->pin_set = s->pin_set;
    out->pin_pad = s->pad;
    out->radio_ready = radio_ready(s);
    out->restarting = s->restarting;
    snprintf(out->note, sizeof(out->note), "%s", s->note_text);
    return true;
}

lv_obj_t *meshcore_setup_preset(size_t index)
{
    return current != NULL && index < current->preset_count ? current->preset[index] : NULL;
}
