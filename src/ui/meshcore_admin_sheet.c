#include "meshcore_admin_sheet.h"
#include "app/meshcore_attr.h" /* MESHCORE_PSRAM_BSS */
#include "app/meshcore_i18n.h"
#include "app/meshcore_keys.h" /* meshcore_keys_wipe */
#include "meshcore_field.h"
#include "meshcore_form.h"
#include "meshcore_home.h"
#include "meshcore_keyboard.h"
#include "meshcore_overlay.h"
#include "meshcore_text_prompt.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "meshcore_theme.h" /* lv_color_hex() through the palette */

#define ERROR_COLOR 0xFF8FB5
#define PROGRESS_COLOR 0xC9A8FF
#define REBOOT_WINDOW_MS 4000U
#define LINES MESHCORE_MODEL_ADMIN_LINES
#define NEIGHBOUR_AGE_MAX_S (30UL * 24UL * 3600UL) /* past this, the age shown would mislead */

enum { Q_VERSION, Q_NEIGHBOURS, Q_CLOCK, Q_CLOCK_SYNC, Q_ADVERT, Q_RENAME, Q_TX, Q_INTERVAL, Q_REBOOT, Q_LOGOUT };
enum { PROMPT_NONE, PROMPT_NAME, PROMPT_TX, PROMPT_INTERVAL };

typedef struct {
    lv_obj_t *workspace, *scrim, *panel, *title, *close;
    lv_obj_t *login, *password, *remember, *remember_label, *forget, *connect, *login_note;
    lv_obj_t *logged, *quick[MESHCORE_ADMIN_QUICK], *quick_label[MESHCORE_ADMIN_QUICK];
    lv_obj_t *log, *line_command[LINES], *line_reply[LINES], *empty;
    lv_obj_t *input, *send, *recall, *status, *keyboard;
    meshcore_model_t *model; /* borrowed */
    uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
    char typed[MESHCORE_ADMIN_PASSWORD_SIZE]; /* the password of the login running, wiped after */
    bool compact, logging_in, commanding, remember_on, from_store, failed;
    int prompt;
    unsigned int recall_at; /* 0: nothing recalled; n: the n-th command back */
    uint32_t reboot_armed;
    uint32_t drawn; /* signature of the console shown */
} sheet_t;

static meshcore_admin_file_t ram_file;
static meshcore_admin_store_t store;
static bool store_set;

void meshcore_admin_sheet_set_store(const meshcore_admin_store_t *s)
{
    store_set = s != NULL;
    if (s != NULL)
        store = *s;
}

static meshcore_admin_store_t *the_store(void)
{
    if (!store_set) {
        (void)meshcore_admin_file_open(&ram_file, NULL, NULL);
        store = meshcore_admin_file_store(&ram_file);
        store_set = true;
    }
    return &store;
}

static sheet_t *state(lv_obj_t *sheet) { return sheet ? lv_obj_get_user_data(sheet) : NULL; }

/* ---- Readable answers ----------------------------------------------------------- */

static const meshcore_node_t *node_by_hex(const meshcore_model_t *m, const char *hex, size_t len)
{
    uint8_t want[MESHCORE_MODEL_KEY_PREFIX];
    size_t bytes = len / 2U;
    if (m == NULL || bytes == 0 || bytes > sizeof(want) || len % 2U != 0)
        return NULL;
    for (size_t i = 0; i < bytes; ++i) {
        char pair[3] = {hex[2 * i], hex[2 * i + 1], '\0'};
        char *end = NULL;
        unsigned long v = strtoul(pair, &end, 16);
        if (end != pair + 2)
            return NULL;
        want[i] = (uint8_t)v;
    }
    for (size_t i = 0; i < meshcore_model_node_count(m); ++i) {
        const meshcore_node_t *n = meshcore_model_node(m, i);
        if (n != NULL && memcmp(n->key, want, bytes) == 0)
            return n;
    }
    return NULL;
}

/* "neighbors": one "prefix:seconds:snr×4" line each (MeshCore repeater),
 * "-none-" when empty. Anything else, or a line not in that form: as is. */
void meshcore_admin_reply_text(const meshcore_model_t *m, const char *command, const char *reply, char *out,
                               size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (reply == NULL)
        return;
    if (command == NULL || strcmp(command, "neighbors") != 0) {
        snprintf(out, size, "%s", reply);
        return;
    }
    if (strcmp(reply, "-none-") == 0) {
        snprintf(out, size, "%s", _("No neighbour heard yet."));
        return;
    }
    size_t used = 0;
    const char *p = reply;
    while (*p != '\0' && used + 1U < size) {
        const char *end = strchr(p, '\n');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char line[96];
        snprintf(line, sizeof(line), "%.*s", (int)(len < sizeof(line) - 1U ? len : sizeof(line) - 1U), p);
        char *c1 = strchr(line, ':'), *c2 = c1 ? strchr(c1 + 1, ':') : NULL;
        char shown[160];
        if (c1 != NULL && c2 != NULL) {
            *c1 = '\0';
            *c2 = '\0';
            char *e1 = NULL, *e2 = NULL;
            unsigned long secs = strtoul(c1 + 1, &e1, 10);
            long snr = strtol(c2 + 1, &e2, 10);
            if (e1 == c1 + 1 || *e1 != '\0' || e2 == c2 + 1 || *e2 != '\0') {
                *c1 = ':', *c2 = ':';
                snprintf(shown, sizeof(shown), "%s", line);
            } else {
                const meshcore_node_t *n = node_by_hex(m, line, strlen(line));
                const char *alias = n ? meshcore_model_alias(m, n->key) : NULL;
                const char *name = alias ? alias : n && n->name[0] != '\0' ? n->name : line;
                char age[MESHCORE_HOME_TEXT_SIZE];
                /* The repeater counts from its own clock: an age past a month is
                 * nearly always a clock set after the neighbour was heard (seen
                 * on a real repeater: every neighbour "46 days", the old cap). */
                if (secs > NEIGHBOUR_AGE_MAX_S)
                    snprintf(age, sizeof(age), "%s", _("long ago (or its clock changed)"));
                else
                    meshcore_home_format_age((uint32_t)secs * 1000U, age);
                long a = (snr < 0 ? -snr : snr) * 10 / 4;
                snprintf(shown, sizeof(shown), _("%s • %s • SNR %s%ld%c%ld dB"), name, age, snr < 0 ? "−" : "", a / 10,
                         meshcore_i18n_decimal(), a % 10);
            }
        } else {
            snprintf(shown, sizeof(shown), "%s", line);
        }
        int w = snprintf(out + used, size - used, "%s%s", used > 0 ? "\n" : "", shown);
        if (w < 0 || (size_t)w >= size - used)
            break;
        used += (size_t)w;
        if (end == NULL)
            break;
        p = end + 1;
    }
}

/* ---- Helpers ---------------------------------------------------------------------- */

static lv_obj_t *text(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    if (label == NULL)
        return NULL;
    lv_label_set_text(label, value);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static lv_obj_t *box(lv_obj_t *parent, bool clickable)
{
    lv_obj_t *obj = lv_obj_create(parent);
    if (obj == NULL)
        return NULL;
    meshcore_ui_surface(obj);
    lv_obj_set_clickable(obj, clickable);
    lv_obj_set_scroll_on_focus(obj, false);
    return obj;
}

static lv_obj_t *button(sheet_t *s, lv_obj_t *parent, const char *label, bool primary, lv_obj_t **word,
                        lv_event_cb_t cb)
{
    bool c = s->compact;
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, meshcore_typography_controls(), 0xF0E8FF) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, c ? 34 : 46);
    lv_obj_set_style_pad_hor(b, c ? 8 : 18, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x6F55A0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_obj_set_style_text_letter_space(l, c ? 0 : 1, 0);
    lv_obj_center(l);
    if (word != NULL)
        *word = l;
    return b;
}

static void set_status(sheet_t *s, const char *message, bool error)
{
    s->failed = error && message != NULL && message[0] != '\0';
    lv_label_set_text(s->status, message ? message : "");
    lv_obj_set_style_text_color(s->status, lv_color_hex(error ? ERROR_COLOR : PROGRESS_COLOR), 0);
    lv_obj_set_hidden(s->status, message == NULL || message[0] == '\0');
}

static const meshcore_admin_t *admin(const sheet_t *s) { return s->model ? meshcore_model_admin(s->model) : NULL; }

static bool logged(const sheet_t *s)
{
    const meshcore_admin_t *a = admin(s);
    return a != NULL && a->logged_in && memcmp(a->key, s->key, sizeof(s->key)) == 0;
}

static bool busy(const sheet_t *s)
{
    const meshcore_admin_t *a = admin(s);
    return a != NULL && (a->state == MESHCORE_ACTION_QUEUED || a->state == MESHCORE_ACTION_RUNNING);
}

static bool linked(const sheet_t *s)
{
    return s->model != NULL && meshcore_model_link(s->model) == MESHCORE_LINK_CONNECTED;
}

static void wipe_typed(sheet_t *s) { meshcore_keys_wipe(s->typed, sizeof(s->typed)); }

/* ---- Keyboard -------------------------------------------------------------------- */

static void place_panel(sheet_t *s)
{
    lv_obj_update_layout(s->scrim);
    int32_t full = lv_obj_get_height(s->scrim);
    int32_t margin = s->compact ? 4 : 10;
    bool typing = !lv_obj_is_hidden(s->keyboard);
    int32_t room = full - 2 * margin;
    if (typing) {
        lv_area_t k, w;
        if (!meshcore_keyboard_docked(s->keyboard)) {
            lv_obj_t *body = meshcore_workspace_body(s->workspace);
            lv_area_t b;
            lv_obj_get_coords(body, &b);
            lv_obj_get_coords(s->scrim, &w);
            lv_obj_set_width(s->keyboard, lv_area_get_width(&b));
            lv_obj_set_align(s->keyboard, LV_ALIGN_TOP_LEFT);
            lv_obj_set_pos(s->keyboard, b.x1 - w.x1, b.y2 - w.y1 + 1 - lv_obj_get_height(s->keyboard));
            lv_obj_update_layout(s->keyboard);
        }
        lv_obj_get_coords(s->keyboard, &k);
        lv_obj_get_coords(s->scrim, &w);
        room = k.y1 - w.y1 - 2 * margin;
        if (room < 120)
            room = 120;
    }
    /* Logged in: the console takes what is left; before, as tall as needed. */
    if (logged(s))
        lv_obj_set_height(s->panel, room);
    else
        lv_obj_set_height(s->panel, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(s->panel, room, 0);
    lv_obj_align(s->panel, typing ? LV_ALIGN_TOP_MID : LV_ALIGN_CENTER, 0, typing ? margin : 0);
}

static void show_keyboard(sheet_t *s, lv_obj_t *field)
{
    if (field == NULL) {
        meshcore_keyboard_show(s->keyboard, false);
        lv_keyboard_set_textarea(s->keyboard, NULL);
        meshcore_keyboard_set_target(s->keyboard, NULL);
        lv_obj_remove_state(s->password, LV_STATE_FOCUSED);
        lv_obj_remove_state(s->input, LV_STATE_FOCUSED);
    } else {
        lv_obj_remove_state(field == s->password ? s->input : s->password, LV_STATE_FOCUSED);
        meshcore_keyboard_show(s->keyboard, true);
        lv_keyboard_set_textarea(s->keyboard, field);
        meshcore_keyboard_set_target(s->keyboard, field);
        meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_PLAIN);
        lv_obj_move_foreground(s->keyboard);
    }
    place_panel(s);
}

/* ---- Console ---------------------------------------------------------------------- */

static uint32_t signature(const meshcore_admin_t *a)
{
    uint32_t h = 2166136261U;
    const uint8_t *p = (const uint8_t *)a->lines;
    size_t n = (size_t)a->line_count * sizeof(a->lines[0]);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 16777619U;
    return h ^ a->line_count ^ (uint32_t)a->state << 24;
}

static void draw_console(sheet_t *s, bool force)
{
    const meshcore_admin_t *a = admin(s);
    if (a == NULL)
        return;
    bool mine = memcmp(a->key, s->key, sizeof(s->key)) == 0;
    unsigned int count = mine ? a->line_count : 0U;
    uint32_t sig = mine ? signature(a) : 0U;
    if (!force && sig == s->drawn)
        return;
    s->drawn = sig;
    static char reply[MESHCORE_MODEL_ADMIN_REPLY_SIZE * 3] MESHCORE_PSRAM_BSS;
    for (unsigned int i = 0; i < LINES; ++i) {
        bool shown = i < count;
        lv_obj_set_hidden(s->line_command[i], !shown);
        lv_obj_set_hidden(s->line_reply[i], !shown);
        if (!shown)
            continue;
        const meshcore_admin_line_t *l = &a->lines[i];
        char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE + 8];
        snprintf(command, sizeof(command), "$ %s", l->command[0] != '\0' ? l->command : "…");
        meshcore_form_set(s->line_command[i], command);
        uint32_t color = 0x7CF0C0;
        if (l->answered && l->reply[0] == '\0' && strcmp(l->command, "reboot") == 0) {
            snprintf(reply, sizeof(reply), "%s", _("Restarting: no answer expected."));
            color = 0xC9A8FF;
        } else if (l->answered) {
            meshcore_admin_reply_text(s->model, l->command, l->reply, reply, sizeof(reply));
        } else if (l->failed) {
            snprintf(reply, sizeof(reply), "%s", _("No answer."));
            color = ERROR_COLOR;
        } else {
            snprintf(reply, sizeof(reply), "%s", _("waiting for the answer…"));
            color = 0x9D96B3;
        }
        meshcore_form_set(s->line_reply[i], reply);
        lv_obj_set_style_text_color(s->line_reply[i], lv_color_hex(color), 0);
    }
    lv_obj_set_hidden(s->empty, count > 0);
    lv_obj_update_layout(s->log);
    lv_obj_scroll_to_y(s->log, lv_obj_get_scroll_y(s->log) + lv_obj_get_scroll_bottom(s->log), LV_ANIM_OFF);
}

/* ---- State shown ------------------------------------------------------------------ */

static void fill(sheet_t *s)
{
    const meshcore_node_t *n = s->model ? meshcore_model_find_node(s->model, s->key) : NULL;
    if (n == NULL) {
        meshcore_admin_sheet_close(s->scrim);
        return;
    }
    const char *alias = meshcore_model_alias(s->model, n->key);
    char title[96];
    snprintf(title, sizeof(title), "%s · %s", _("ADMINISTRATION"),
             alias ? alias : n->name[0] != '\0' ? n->name : "?");
    meshcore_form_set(s->title, title);
    bool in = logged(s), running = busy(s), radio = linked(s);
    lv_obj_set_hidden(s->login, in);
    lv_obj_set_hidden(s->logged, !in);
    lv_obj_set_state(s->connect, LV_STATE_DISABLED, running || !radio);
    lv_obj_set_state(s->password, LV_STATE_DISABLED, running);
    lv_obj_set_state(s->remember, LV_STATE_CHECKED, s->remember_on);
    meshcore_form_set(s->remember_label,
                      s->remember_on ? _(LV_SYMBOL_OK "  REMEMBER") : _("REMEMBER"));
    char kept[MESHCORE_ADMIN_PASSWORD_SIZE];
    bool remembered = the_store()->load(the_store()->context, s->key, kept);
    meshcore_keys_wipe(kept, sizeof(kept));
    lv_obj_set_hidden(s->forget, !remembered);
    meshcore_form_set(s->login_note,
                      !the_store()->persistent ? _("Remembered until the next restart only: no storage for it.")
                      : remembered ? _("A password is remembered for this repeater, encrypted for this Tab5.")
                                   : _("Remembered for this repeater only, encrypted for this Tab5."));
    for (int i = 0; i < MESHCORE_ADMIN_QUICK; ++i)
        lv_obj_set_state(s->quick[i], LV_STATE_DISABLED, i != Q_LOGOUT && (running || !radio));
    bool armed = meshcore_form_armed(s->reboot_armed, REBOOT_WINDOW_MS);
    if (!armed)
        s->reboot_armed = 0;
    meshcore_form_set(s->quick_label[Q_REBOOT], armed ? _("CONFIRM REBOOT") : _("REBOOT"));
    lv_obj_set_state(s->quick[Q_REBOOT], LV_STATE_CHECKED, armed);
    lv_obj_set_state(s->send, LV_STATE_DISABLED, running || !radio);
    lv_obj_set_state(s->recall, LV_STATE_DISABLED, admin(s) == NULL || admin(s)->line_count == 0);
    draw_console(s, false);
    place_panel(s);
}

static const char *login_failure(meshcore_admin_failure_t f, bool from_store)
{
    switch (f) {
    case MESHCORE_ADMIN_FAIL_REFUSED:
        return from_store ? _("Password refused by the repeater: the remembered one is forgotten.")
                          : _("Password refused by the repeater.");
    case MESHCORE_ADMIN_FAIL_NOT_ADMIN:
        return _("Guest rights only with this password: administration needs the admin password.");
    case MESHCORE_ADMIN_FAIL_NOT_CONTACT: return _("This repeater is not in the radio contacts: add it first.");
    case MESHCORE_ADMIN_FAIL_NO_RADIO: return _("No radio module.");
    default: return _("No answer from the repeater in time: out of range, or message lost. Try again.");
    }
}

/* ---- Actions ------------------------------------------------------------------------ */

static void connect(sheet_t *s)
{
    if (s->model == NULL || busy(s))
        return;
    const char *pw = lv_textarea_get_text(s->password);
    if (pw[0] == '\0') {
        set_status(s, _("Type the admin password."), true);
        show_keyboard(s, s->password);
        return;
    }
    char kept[MESHCORE_ADMIN_PASSWORD_SIZE];
    s->from_store = the_store()->load(the_store()->context, s->key, kept) && strcmp(kept, pw) == 0;
    meshcore_keys_wipe(kept, sizeof(kept));
    wipe_typed(s);
    snprintf(s->typed, sizeof(s->typed), "%s", pw);
    if (!meshcore_model_admin_login(s->model, s->key, s->typed)) {
        wipe_typed(s);
        set_status(s, _("Not sent: the password has 1 to 15 characters."), true);
        return;
    }
    s->logging_in = true;
    show_keyboard(s, NULL);
    set_status(s, _("Logging in as admin…"), false);
    fill(s);
}

static void send_command(sheet_t *s, const char *command)
{
    if (s->model == NULL)
        return;
    if (busy(s)) {
        set_status(s, _("A command is running: wait for its answer."), true);
        return;
    }
    if (!meshcore_model_admin_command(s->model, command)) {
        set_status(s, logged(s) ? _("Not sent: one line of 1 to 127 characters.") : _("Log in first."), true);
        return;
    }
    s->commanding = true;
    s->recall_at = 0;
    set_status(s, _("Command sent, waiting for the answer…"), false);
    draw_console(s, true);
    fill(s);
}

static void connect_clicked(lv_event_t *e) { connect(lv_event_get_user_data(e)); }

static void remember_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    s->remember_on = !s->remember_on;
    fill(s);
}

static void forget_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (the_store()->forget(the_store()->context, s->key)) {
        lv_textarea_set_text(s->password, "");
        set_status(s, _("Password forgotten for this repeater."), false);
    } else {
        set_status(s, _("Not forgotten: the storage could not be written."), true);
    }
    fill(s);
}

static void send_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
    snprintf(command, sizeof(command), "%s", lv_textarea_get_text(s->input));
    if (command[0] == '\0') {
        show_keyboard(s, s->input);
        return;
    }
    send_command(s, command);
    if (s->commanding)
        lv_textarea_set_text(s->input, "");
}

/* Earlier commands, the latest first, each once. */
static void recall_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    const meshcore_admin_t *a = admin(s);
    if (a == NULL || a->line_count == 0)
        return;
    const char *seen[LINES];
    unsigned int distinct = 0;
    for (unsigned int i = a->line_count; i-- > 0;) {
        bool again = false;
        for (unsigned int k = 0; k < distinct && !again; ++k)
            again = strcmp(seen[k], a->lines[i].command) == 0;
        if (!again && a->lines[i].command[0] != '\0')
            seen[distinct++] = a->lines[i].command;
    }
    if (distinct == 0)
        return;
    s->recall_at = s->recall_at % distinct + 1U;
    lv_textarea_set_text(s->input, seen[s->recall_at - 1U]);
    show_keyboard(s, s->input);
}

static void prompt_done(meshcore_text_prompt_answer_t answer, const char *value, void *user_data)
{
    sheet_t *s = user_data;
    int which = s->prompt;
    s->prompt = PROMPT_NONE;
    if (answer != MESHCORE_TEXT_PROMPT_SAVED || value == NULL || value[0] == '\0' || which == PROMPT_NONE)
        return;
    char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
    if (which == PROMPT_NAME) {
        snprintf(command, sizeof(command), "set name %s", value);
    } else {
        char *end = NULL;
        long v = strtol(value, &end, 10);
        long lo = which == PROMPT_TX ? -9 : 3, hi = which == PROMPT_TX ? 30 : 48;
        if (end == value || *end != '\0' || v < lo || v > hi) {
            set_status(s, which == PROMPT_TX ? _("Not sent: a power from −9 to 30 dBm is expected.")
                                             : _("Not sent: 3 to 48 hours are expected."),
                       true);
            return;
        }
        snprintf(command, sizeof(command), which == PROMPT_TX ? "set tx %ld" : "set flood.advert.interval %ld", v);
    }
    send_command(s, command);
}

static void open_prompt(sheet_t *s, int which)
{
    const meshcore_node_t *n = s->model ? meshcore_model_find_node(s->model, s->key) : NULL;
    meshcore_text_prompt_t p = {.max_bytes = which == PROMPT_NAME ? MESHCORE_MODEL_NAME_SIZE - 1U : 3U};
    if (which == PROMPT_NAME) {
        p.title = _("RENAME THE REPEATER");
        p.note = _("Sent to the repeater (set name): it advertises this name from then on, to everyone.");
        p.text = n != NULL ? n->name : NULL;
    } else if (which == PROMPT_TX) {
        p.title = _("TX POWER");
        p.note = _("In dBm (set tx), within what the repeater’s radio allows. Too much power does not go further "
                   "in a crowded mesh.");
        p.placeholder = "22";
    } else {
        p.title = _("ADVERT INTERVAL");
        p.note = _("Hours between two flood adverts of the repeater, 3 to 48 (set flood.advert.interval).");
        p.placeholder = "12";
    }
    p.save = _("SEND");
    s->prompt = which;
    if (meshcore_text_prompt_open(s->workspace, s->compact, &p, prompt_done, s) == NULL) {
        s->prompt = PROMPT_NONE;
        set_status(s, _("Not enough memory to open the keyboard."), true);
    }
}

static void quick_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_obj_t *b = lv_event_get_current_target(e);
    static const char *const commands[] = {"ver", "neighbors", "clock", "clock sync", "advert"};
    int i = 0;
    while (i < MESHCORE_ADMIN_QUICK && s->quick[i] != b)
        ++i;
    if (i < Q_RENAME) {
        send_command(s, commands[i]);
    } else if (i == Q_RENAME) {
        open_prompt(s, PROMPT_NAME);
    } else if (i == Q_TX) {
        open_prompt(s, PROMPT_TX);
    } else if (i == Q_INTERVAL) {
        open_prompt(s, PROMPT_INTERVAL);
    } else if (i == Q_REBOOT) {
        if (!meshcore_form_armed(s->reboot_armed, REBOOT_WINDOW_MS)) {
            s->reboot_armed = meshcore_form_arm();
            set_status(s, _("Touch again to restart the repeater."), false);
            fill(s);
            return;
        }
        s->reboot_armed = 0;
        send_command(s, "reboot");
    } else if (i == Q_LOGOUT) {
        if (s->model != NULL && !busy(s))
            meshcore_model_admin_logout(s->model);
        s->commanding = s->logging_in = false;
        set_status(s, _("Logged out on this Tab5."), false);
        draw_console(s, true);
        fill(s);
    }
}

static void field_event(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    lv_obj_t *field = lv_event_get_current_target(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) { /* not on FOCUSED: a group focus would open it on a hidden sheet */
        if (!lv_obj_has_state(field, LV_STATE_DISABLED))
            show_keyboard(s, field);
    } else if (code == LV_EVENT_VALUE_CHANGED && s->failed) {
        set_status(s, NULL, false);
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    sheet_t *s = user_data;
    lv_obj_t *field = meshcore_keyboard_target(keyboard);
    if (action == MESHCORE_KEYBOARD_HIDE)
        show_keyboard(s, NULL);
    else if (field == s->password)
        connect(s);
    else if (field == s->input) {
        char command[MESHCORE_MODEL_ADMIN_COMMAND_SIZE];
        snprintf(command, sizeof(command), "%s", lv_textarea_get_text(s->input));
        if (command[0] != '\0') {
            send_command(s, command);
            if (s->commanding)
                lv_textarea_set_text(s->input, "");
        }
    }
}

static void close_clicked(lv_event_t *e) { meshcore_admin_sheet_close(((sheet_t *)lv_event_get_user_data(e))->scrim); }

static void scrim_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        meshcore_overlay_request_close(lv_event_get_current_target(e));
}

static void sheet_deleted(lv_event_t *e)
{
    lv_obj_t *scrim = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != scrim)
        return;
    sheet_t *s = lv_obj_get_user_data(scrim);
    lv_obj_set_user_data(scrim, NULL);
    if (s != NULL) {
        if (s->prompt != PROMPT_NONE)
            meshcore_text_prompt_cancel(); /* its answer would come to a freed sheet */
        wipe_typed(s);
        lv_free(s);
    }
}

/* ---- Construction ---------------------------------------------------------------- */

static lv_obj_t *field(sheet_t *s, lv_obj_t *parent, bool sensitive, uint32_t max)
{
    bool c = s->compact;
    lv_obj_t *t = lv_textarea_create(parent);
    if (t == NULL)
        return NULL;
    lv_textarea_set_one_line(t, true);
    lv_textarea_set_max_length(t, max);
    lv_obj_set_height(t, c ? 34 : 46);
    lv_obj_set_scroll_on_focus(t, false);
    lv_obj_set_style_text_font(t, sensitive ? meshcore_typography_navigation(c ? 320 : 1280)
                                            : meshcore_typography_terminal(),
                               0);
    lv_obj_set_style_text_color(t, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0x7F7598), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(t, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(t, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(t, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(t, 1, 0);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_pad_hor(t, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(t, c ? 5 : 10, 0);
    meshcore_ui_text_cursor(t);
    if (sensitive)
        lv_textarea_set_password_show_time(t, 0);
    if (!meshcore_field_setup(t, sensitive) || lv_obj_add_event_cb(t, field_event, LV_EVENT_ALL, s) == NULL)
        return NULL;
    return t;
}

static lv_obj_t *row(lv_obj_t *parent, bool wrap, int32_t gap)
{
    lv_obj_t *r = box(parent, false);
    if (r == NULL)
        return NULL;
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, wrap ? LV_FLEX_FLOW_ROW_WRAP : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, gap, 0);
    lv_obj_set_style_pad_row(r, gap, 0);
    return r;
}

static bool build_login(sheet_t *s)
{
    bool c = s->compact;
    const lv_font_t *small = c ? meshcore_typography_micro() : meshcore_typography_mono();
    s->login = box(s->panel, false);
    if (s->login == NULL)
        return false;
    lv_obj_set_size(s->login, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->login, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->login, c ? 4 : 8, 0);
    lv_obj_t *caption = text(s->login, _("ADMIN PASSWORD"), small, 0x9D8CBD);
    s->password = caption ? field(s, s->login, true, MESHCORE_ADMIN_PASSWORD_SIZE - 1U) : NULL;
    s->login_note = s->password ? text(s->login, "", small, 0x9D96B3) : NULL;
    lv_obj_t *buttons = s->login_note ? row(s->login, true, c ? 6 : 10) : NULL;
    s->remember = buttons ? button(s, buttons, _("REMEMBER"), false, &s->remember_label, remember_clicked) : NULL;
    s->forget = s->remember ? button(s, buttons, _("FORGET"), false, NULL, forget_clicked) : NULL;
    s->connect = s->forget ? button(s, buttons, _("CONNECT"), true, NULL, connect_clicked) : NULL;
    if (s->connect == NULL)
        return false;
    lv_obj_set_style_text_letter_space(caption, 2, 0);
    lv_obj_set_width(s->password, lv_pct(100));
    lv_textarea_set_placeholder_text(s->password, _("the repeater’s admin password"));
    lv_label_set_long_mode(s->login_note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->login_note, lv_pct(100));
    if (c)
        lv_obj_set_width(s->connect, lv_pct(100)); /* narrow: on its own line, under the others */
    else
        lv_obj_set_flex_grow(s->connect, 1);
    lv_obj_set_style_border_color(s->remember, lv_color_hex(0xC99AFF), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(s->remember, lv_color_hex(0x2A1C44), LV_STATE_CHECKED);
    return true;
}

static bool build_logged(sheet_t *s)
{
    static const char *const labels[MESHCORE_ADMIN_QUICK] = {
        N_("VERSION"), N_("NEIGHBOURS"), N_("CLOCK"), N_("SET CLOCK"), N_("ADVERT"),
        N_("RENAME"),  N_("TX POWER"),   N_("ADVERT INTERVAL"), N_("REBOOT"), N_("LOG OUT")};
    bool c = s->compact;
    const lv_font_t *small = c ? meshcore_typography_micro() : meshcore_typography_mono();
    s->logged = box(s->panel, false);
    if (s->logged == NULL)
        return false;
    /* Wide: the console takes the height left. Narrow: too little of it
     * under ten buttons; the whole panel scrolls, the console at a fixed
     * height. */
    lv_obj_set_width(s->logged, lv_pct(100));
    if (c)
        lv_obj_set_height(s->logged, LV_SIZE_CONTENT);
    else
        lv_obj_set_flex_grow(s->logged, 1);
    lv_obj_set_flex_flow(s->logged, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->logged, c ? 4 : 8, 0);
    lv_obj_t *quick = row(s->logged, true, c ? 4 : 8);
    if (quick == NULL)
        return false;
    for (int i = 0; i < MESHCORE_ADMIN_QUICK; ++i) {
        s->quick[i] = button(s, quick, _(labels[i]), false, &s->quick_label[i], quick_clicked);
        if (s->quick[i] == NULL)
            return false;
    }
    lv_obj_set_style_border_color(s->quick[Q_REBOOT], lv_color_hex(0xFF8FB5), 0);
    lv_obj_set_style_bg_color(s->quick[Q_REBOOT], lv_color_hex(0x5A1A36), LV_STATE_CHECKED);
    lv_obj_t *caption = text(s->logged, _("CONSOLE"), small, 0x9D8CBD);
    s->log = caption ? box(s->logged, false) : NULL;
    if (s->log == NULL)
        return false;
    lv_obj_set_style_text_letter_space(caption, 2, 0);
    lv_obj_set_width(s->log, lv_pct(100));
    if (c)
        lv_obj_set_height(s->log, 170);
    else
        lv_obj_set_flex_grow(s->log, 1);
    lv_obj_set_style_min_height(s->log, c ? 80 : 120, 0);
    lv_obj_set_flex_flow(s->log, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->log, c ? 6 : 10, 0);
    lv_obj_set_style_pad_row(s->log, c ? 2 : 4, 0);
    lv_obj_set_style_radius(s->log, 8, 0);
    lv_obj_set_style_border_width(s->log, 1, 0);
    lv_obj_set_style_border_color(s->log, lv_color_hex(0x3A2E55), 0);
    lv_obj_set_style_bg_color(s->log, lv_color_hex(0x07050D), 0);
    lv_obj_set_style_bg_opa(s->log, LV_OPA_COVER, 0);
    lv_obj_set_scroll_dir(s->log, LV_DIR_VER);
    meshcore_ui_scroller(s->log);
    const lv_font_t *mono = c ? meshcore_typography_micro() : meshcore_typography_terminal();
    s->empty = text(s->log, _("Commands and answers appear here. Try ver, get radio, neighbors or help."), mono,
                    0x6F6785);
    if (s->empty == NULL)
        return false;
    lv_label_set_long_mode(s->empty, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->empty, lv_pct(100));
    for (unsigned int i = 0; i < LINES; ++i) {
        s->line_command[i] = text(s->log, "", mono, 0xC99AFF);
        s->line_reply[i] = s->line_command[i] ? text(s->log, "", mono, 0x7CF0C0) : NULL;
        if (s->line_reply[i] == NULL)
            return false;
        lv_label_set_long_mode(s->line_command[i], LV_LABEL_LONG_MODE_WRAP);
        lv_label_set_long_mode(s->line_reply[i], LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(s->line_command[i], lv_pct(100));
        lv_obj_set_width(s->line_reply[i], lv_pct(100));
        lv_obj_set_style_pad_left(s->line_reply[i], c ? 8 : 16, 0);
        lv_obj_set_style_margin_top(s->line_command[i], i > 0 ? (c ? 2 : 6) : 0, 0);
        lv_obj_set_hidden(s->line_command[i], true);
        lv_obj_set_hidden(s->line_reply[i], true);
    }
    lv_obj_t *entry = row(s->logged, false, c ? 4 : 8);
    s->input = entry ? field(s, entry, false, MESHCORE_MODEL_ADMIN_COMMAND_SIZE - 1U) : NULL;
    s->recall = s->input ? button(s, entry, LV_SYMBOL_UP, false, NULL, recall_clicked) : NULL;
    s->send = s->recall ? button(s, entry, c ? LV_SYMBOL_RIGHT : _("SEND"), true, NULL, send_clicked) : NULL;
    if (s->send == NULL)
        return false;
    lv_obj_set_flex_grow(s->input, 1);
    lv_textarea_set_placeholder_text(s->input, _("command, e.g. get radio"));
    return true;
}

lv_obj_t *meshcore_admin_sheet_create(lv_obj_t *workspace, bool compact)
{
    if (workspace == NULL)
        return NULL;
    sheet_t *s = lv_zalloc(sizeof(*s));
    lv_obj_t *scrim = s ? box(workspace, true) : NULL;
    if (scrim == NULL) {
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(scrim, s);
    if (lv_obj_add_event_cb(scrim, sheet_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(scrim, NULL);
        lv_free(s);
        lv_obj_delete(scrim);
        return NULL;
    }
    s->workspace = workspace;
    s->scrim = scrim;
    s->compact = compact;
    s->remember_on = true;
    bool c = compact;
    lv_obj_set_floating(scrim, true);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 190, 0);
    s->panel = box(scrim, true);
    if (s->panel == NULL || lv_obj_add_event_cb(scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        goto fail;
    lv_obj_set_width(s->panel, c ? lv_pct(96) : meshcore_typography_large() ? 900 : 780);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 10 : 20, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 6 : 10, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    meshcore_ui_shadow(s->panel, 40, 0);
    lv_obj_set_style_shadow_color(s->panel, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->panel, 70, 0);
    meshcore_ui_scroller(s->panel);

    lv_obj_t *head = box(s->panel, false);
    s->title = head ? text(head, "", meshcore_typography_controls(), 0xE2CCFF) : NULL;
    s->close = s->title ? button(s, head, LV_SYMBOL_CLOSE, false, NULL, close_clicked) : NULL;
    if (s->close == NULL)
        goto fail;
    lv_obj_set_size(head, lv_pct(100), LV_SIZE_CONTENT);
    lv_label_set_long_mode(s->title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(s->title, lv_pct(85));
    lv_obj_set_style_text_letter_space(s->title, c ? 0 : 2, 0);
    lv_obj_align(s->title, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_align(s->close, LV_ALIGN_RIGHT_MID, 0, 0);
    if (!build_login(s) || !build_logged(s))
        goto fail;
    s->status = text(s->panel, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), PROGRESS_COLOR);
    s->keyboard = s->status ? meshcore_keyboard_create(scrim, c, keyboard_action, s) : NULL;
    if (s->keyboard == NULL)
        goto fail;
    lv_label_set_long_mode(s->status, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->status, lv_pct(100));
    lv_obj_set_floating(s->keyboard, true);
    set_status(s, NULL, false);
    lv_obj_set_hidden(scrim, true);
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the administration sheet");
    lv_obj_delete(scrim); /* frees s */
    return NULL;
}

void meshcore_admin_sheet_bind_model(lv_obj_t *sheet, meshcore_model_t *model)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    meshcore_admin_sheet_close(sheet);
    s->model = model;
    s->logging_in = s->commanding = false;
    s->drawn = 0;
}

static void close_overlay(void *user) { meshcore_admin_sheet_close(user); }
/* A command typed and not sent, or a password being typed. */
static bool unsaved(void *user)
{
    sheet_t *s = state(user);
    return s != NULL && (lv_textarea_get_text(s->input)[0] != '\0' ||
                         (!logged(s) && !s->from_store && lv_textarea_get_text(s->password)[0] != '\0' &&
                          !lv_obj_is_hidden(s->keyboard)));
}
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, unsaved};

bool meshcore_admin_sheet_open(lv_obj_t *sheet, const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    sheet_t *s = state(sheet);
    const meshcore_node_t *n = s && key && s->model ? meshcore_model_find_node(s->model, key) : NULL;
    if (n == NULL || (n->type != MESHCORE_NODE_REPEATER && n->type != MESHCORE_NODE_ROOM))
        return false;
    if (memcmp(s->key, key, sizeof(s->key)) != 0) {
        s->logging_in = s->commanding = false; /* a request for another node goes on unseen */
        lv_textarea_set_text(s->input, "");
    }
    memcpy(s->key, key, sizeof(s->key));
    s->recall_at = 0;
    s->reboot_armed = 0;
    s->drawn = 0;
    /* A remembered password is filled in, masked. */
    char kept[MESHCORE_ADMIN_PASSWORD_SIZE];
    s->from_store = the_store()->load(the_store()->context, s->key, kept);
    lv_textarea_set_text(s->password, s->from_store ? kept : "");
    meshcore_keys_wipe(kept, sizeof(kept));
    meshcore_field_mask(s->password);
    set_status(s, NULL, false);
    lv_obj_set_hidden(sheet, false);
    lv_obj_move_foreground(sheet);
    meshcore_overlay_shown(sheet, &overlay_ops, sheet);
    fill(s);
    draw_console(s, true);
    return true;
}

void meshcore_admin_sheet_close(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL)
        return;
    show_keyboard(s, NULL);
    meshcore_field_mask(s->password);
    lv_textarea_set_text(s->password, ""); /* no password left in a hidden field */
    lv_obj_set_hidden(sheet, true);
    meshcore_overlay_hidden(sheet);
}

void meshcore_admin_sheet_update(lv_obj_t *sheet)
{
    sheet_t *s = state(sheet);
    if (s == NULL || lv_obj_is_hidden(sheet))
        return;
    const meshcore_admin_t *a = admin(s);
    if (a != NULL && s->logging_in && (a->state == MESHCORE_ACTION_IDLE || a->state == MESHCORE_ACTION_FAILED)) {
        s->logging_in = false;
        if (a->logged_in) {
            bool kept_ok = true;
            if (s->remember_on)
                kept_ok = the_store()->save(the_store()->context, s->key, s->typed);
            s->from_store = s->remember_on && kept_ok;
            set_status(s, kept_ok ? _("Logged in as admin.")
                                  : _("Logged in as admin. Password not remembered: the storage could not be written."),
                       !kept_ok);
            lv_textarea_set_text(s->password, "");
        } else {
            if (a->failure == MESHCORE_ADMIN_FAIL_REFUSED && s->from_store) {
                (void)the_store()->forget(the_store()->context, s->key);
                lv_textarea_set_text(s->password, "");
            }
            set_status(s, login_failure(a->failure, s->from_store), true);
            if (a->failure == MESHCORE_ADMIN_FAIL_REFUSED)
                s->from_store = false;
        }
        wipe_typed(s);
    }
    if (a != NULL && s->commanding && (a->state == MESHCORE_ACTION_IDLE || a->state == MESHCORE_ACTION_FAILED)) {
        s->commanding = false;
        const meshcore_admin_line_t *l = a->line_count ? &a->lines[a->line_count - 1U] : NULL;
        if (a->state == MESHCORE_ACTION_IDLE && l != NULL && strcmp(l->command, "reboot") == 0)
            set_status(s, _("The repeater restarts: log in again in a moment."), false);
        else if (a->state == MESHCORE_ACTION_IDLE)
            set_status(s, NULL, false);
        else if (a->failure == MESHCORE_ADMIN_FAIL_NO_RADIO)
            set_status(s, _("Radio module lost: log in again once it is back."), true);
        else
            set_status(s, _("No answer from the repeater in time: out of range, or message lost. Try again."), true);
    }
    fill(s);
}

bool meshcore_admin_sheet_snapshot(lv_obj_t *sheet, meshcore_admin_sheet_snapshot_t *out)
{
    sheet_t *s = state(sheet);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->shown = !lv_obj_is_hidden(sheet);
    out->logged_in = logged(s);
    out->waiting = s->logging_in || s->commanding;
    out->keyboard = !lv_obj_is_hidden(s->keyboard);
    out->remember = s->remember_on;
    out->remembered = !lv_obj_is_hidden(s->forget);
    snprintf(out->title, sizeof(out->title), "%s", lv_label_get_text(s->title));
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(s->status));
    if (s->failed)
        snprintf(out->error, sizeof(out->error), "%s", lv_label_get_text(s->status));
    size_t used = 0;
    for (unsigned int i = 0; i < LINES && used < sizeof(out->console); ++i) {
        if (lv_obj_is_hidden(s->line_command[i]))
            continue;
        int w = snprintf(out->console + used, sizeof(out->console) - used, "%s\n%s\n",
                         lv_label_get_text(s->line_command[i]), lv_label_get_text(s->line_reply[i]));
        if (w < 0)
            break;
        used += (size_t)w;
    }
    out->password = s->password;
    out->remember_button = s->remember;
    out->forget = s->forget;
    out->connect = s->connect;
    out->close = s->close;
    out->input = s->input;
    out->send = s->send;
    out->recall = s->recall;
    memcpy(out->quick, s->quick, sizeof(out->quick));
    return true;
}
