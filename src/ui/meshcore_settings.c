#include "meshcore_settings.h"
#include "meshcore_options_icons.h"
#include "app/meshcore_version.h"
#include "meshcore_device.h"
#include "meshcore_device_settings.h"
#include "meshcore_field.h"
#include "meshcore_map.h"
#include "meshcore_mesh_settings.h"
#include "meshcore_keyboard.h"
#include "meshcore_map_settings.h"
#include "meshcore_wifi_settings.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdio.h>
#include <string.h>

#define FAMILIES 3

typedef struct {
    lv_obj_t *workspace, *frame, *name, *edit, *advertise, *note, *key, *map, *wifi;
    lv_obj_t *family[FAMILIES]; /* Affichage et verrouillage, Système, Mise à jour */
    lv_obj_t *family_head[FAMILIES]; /* title strip at the top of each */
    lv_obj_t *display, *mesh, *bluetooth, *gps, *tools, *update;
    lv_obj_t *band, *band_title, *band_summary; /* fixed over the list */
    unsigned int shown;
    lv_obj_t *scrim, *panel, *field, *status, *save, *cancel, *keyboard;
    meshcore_model_t *model; /* borrowed */
    bool compact, waiting, failed, renamed;
} settings_t;

static settings_t *state(lv_obj_t *settings) { return settings ? lv_obj_get_user_data(settings) : NULL; }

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
    lv_obj_t *b = lv_obj_create(parent);
    if (b == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_clickable(b, clickable);
    return b;
}

static lv_obj_t *button(settings_t *s, lv_obj_t *parent, const char *label, bool primary, lv_event_cb_t cb)
{
    bool c = s->compact;
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, meshcore_typography_controls(), 0xF0E8FF) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, c ? 34 : 44);
    lv_obj_set_style_pad_hor(b, c ? 10 : 22, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x7B5BB0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_obj_set_style_text_letter_space(l, c ? 1 : 2, 0);
    lv_obj_center(l);
    return b;
}

/* ---- Name sheet ------------------------------------------------------------------- */

static void set_status(settings_t *s, const char *value, bool failed)
{
    s->failed = failed && value != NULL;
    lv_label_set_text(s->status, value ? value
                                       : "Visible par les autres nœuds dans tes annonces. 31 octets au plus "
                                         "(un accent en compte deux).");
    lv_obj_set_style_text_color(s->status, lv_color_hex(s->failed ? 0xFF8FB5 : 0x8A82A0), 0);
}

static void place(settings_t *s)
{
    bool typing = !lv_obj_is_hidden(s->keyboard);
    if (typing) {
        /* Over the body, clear of the navigation's bottom line. */
        lv_obj_t *body = meshcore_workspace_body(s->workspace);
        lv_obj_update_layout(s->scrim);
        lv_area_t b, w;
        lv_obj_get_coords(body, &b);
        lv_obj_get_coords(s->scrim, &w);
        if (!meshcore_keyboard_docked(s->keyboard)) { /* docked: across the screen's bottom already */
            lv_obj_set_width(s->keyboard, lv_area_get_width(&b));
            lv_obj_set_align(s->keyboard, LV_ALIGN_TOP_LEFT); /* lv_keyboard starts bottom-aligned */
            lv_obj_set_pos(s->keyboard, b.x1 - w.x1, b.y2 - w.y1 + 1 - lv_obj_get_height(s->keyboard));
        }
    }
    lv_obj_align(s->panel, typing ? LV_ALIGN_TOP_MID : LV_ALIGN_CENTER, 0, typing ? (s->compact ? 4 : 10) : 0);
}

static void show_keyboard(settings_t *s, bool shown)
{
    meshcore_keyboard_show(s->keyboard, shown);
    lv_keyboard_set_textarea(s->keyboard, shown ? s->field : NULL);
    meshcore_keyboard_set_target(s->keyboard, shown ? s->field : NULL);
    if (shown) {
        meshcore_keyboard_set_layout(s->keyboard, MESHCORE_KEYBOARD_TEXT);
        lv_obj_move_foreground(s->keyboard);
    } else {
        lv_obj_remove_state(s->field, LV_STATE_FOCUSED);
    }
    place(s);
}

static void close_sheet(settings_t *s)
{
    show_keyboard(s, false);
    lv_obj_set_hidden(s->scrim, true);
    meshcore_overlay_hidden(s->scrim);
}

static void close_overlay(void *user) { close_sheet(user); }

/* A name typed but not sent yet. */
static bool name_unsaved(void *user)
{
    settings_t *s = user;
    return !s->waiting && s->model != NULL && strcmp(lv_textarea_get_text(s->field), meshcore_model_self_name(s->model)) != 0;
}

static const meshcore_overlay_ops_t sheet_ops = {close_overlay, name_unsaved};

static void refresh_sheet(settings_t *s)
{
    lv_obj_set_state(s->save, LV_STATE_DISABLED, s->waiting || s->model == NULL);
    lv_obj_set_state(s->field, LV_STATE_DISABLED, s->waiting);
}

/* Name without its outer spaces, into out; false if empty. */
static bool trimmed(const char *in, char out[MESHCORE_MODEL_NAME_SIZE])
{
    while (*in == ' ')
        ++in;
    size_t n = strlen(in);
    while (n > 0 && in[n - 1] == ' ')
        --n;
    if (n == 0 || n >= MESHCORE_MODEL_NAME_SIZE)
        return false;
    memcpy(out, in, n);
    out[n] = '\0';
    return true;
}

static void save(settings_t *s)
{
    if (s->waiting)
        return;
    char name[MESHCORE_MODEL_NAME_SIZE];
    const char *error = NULL;
    if (s->model == NULL)
        error = "Aucun module radio : impossible de renommer.";
    else if (!trimmed(lv_textarea_get_text(s->field), name))
        error = "Donne un nom au nœud (31 octets au plus).";
    else if (strcmp(name, meshcore_model_self_name(s->model)) == 0)
        error = "C’est déjà le nom de ce nœud.";
    else if (!meshcore_model_name_valid(name))
        error = "Nom invalide : caractères non pris en charge.";
    else if (!meshcore_model_request_name(s->model, name))
        error = "Un changement de nom est déjà en cours, réessaie dans un instant.";
    if (error != NULL) {
        set_status(s, error, true);
        return;
    }
    s->waiting = true;
    show_keyboard(s, false);
    set_status(s, "Envoi au module radio…", false);
    refresh_sheet(s);
}

static void edit_clicked(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    if (s->model == NULL)
        return;
    if (!s->waiting) {
        lv_textarea_set_text(s->field, meshcore_model_self_name(s->model));
        set_status(s, NULL, false);
    }
    refresh_sheet(s);
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_move_foreground(s->scrim);
    meshcore_overlay_shown(s->scrim, &sheet_ops, s);
    if (!s->waiting)
        show_keyboard(s, true);
    else
        place(s);
}

static void save_clicked(lv_event_t *e) { save(lv_event_get_user_data(e)); }
static void cancel_clicked(lv_event_t *e) { close_sheet(lv_event_get_user_data(e)); }

static void scrim_clicked(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    if (lv_event_get_target(e) == s->scrim)
        meshcore_overlay_request_close(s->scrim);
}

static void advertise_clicked(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    if (s->model != NULL && meshcore_model_request_advert(s->model, MESHCORE_ADVERT_ZERO_HOP)) {
        s->renamed = false;
        meshcore_settings_update(s->frame);
    }
}

static void field_event(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (!s->waiting)
            show_keyboard(s, true);
    } else if (code == LV_EVENT_INSERT) {
        /* The radio keeps 31 bytes of name: refuse anything longer. */
        const char *added = lv_event_get_param(e);
        if (added != NULL && strlen(lv_textarea_get_text(s->field)) + strlen(added) > MESHCORE_MODEL_NAME_SIZE - 1U)
            lv_textarea_set_insert_replace(s->field, "");
    } else if (code == LV_EVENT_VALUE_CHANGED && s->failed) {
        set_status(s, NULL, false); /* the user is fixing it */
    }
}

static void keyboard_action(lv_obj_t *keyboard, meshcore_keyboard_action_t action, void *user_data)
{
    (void)keyboard;
    settings_t *s = user_data;
    if (action == MESHCORE_KEYBOARD_HIDE)
        show_keyboard(s, false);
    else
        save(s);
}

static bool build_sheet(settings_t *s)
{
    bool c = s->compact;
    s->scrim = box(s->workspace, true);
    s->panel = s->scrim ? box(s->scrim, false) : NULL;
    if (s->panel == NULL || lv_obj_add_event_cb(s->scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_floating(s->scrim, true);
    lv_obj_set_scroll_on_focus(s->scrim, false);
    lv_obj_set_size(s->scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s->scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->scrim, 190, 0);
    lv_obj_set_size(s->panel, c ? lv_pct(94) : 620, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 12 : 22, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 6 : 10, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    meshcore_ui_shadow(s->panel, 40, 0);
    lv_obj_set_style_shadow_color(s->panel, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->panel, 70, 0);
    lv_obj_t *title = text(s->panel, "NOM DU NŒUD", meshcore_typography_controls(), 0xE2CCFF);
    s->field = lv_textarea_create(s->panel);
    s->status = text(s->panel, "", c ? meshcore_typography_micro() : meshcore_typography_mono(), 0x8A82A0);
    lv_obj_t *row = box(s->panel, false);
    if (title == NULL || s->field == NULL || s->status == NULL || row == NULL ||
        lv_obj_add_event_cb(s->field, field_event, LV_EVENT_ALL, s) == NULL)
        return false;
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_textarea_set_one_line(s->field, true);
    lv_textarea_set_placeholder_text(s->field, "T5 Marmande");
    lv_obj_set_size(s->field, lv_pct(100), c ? 34 : 46);
    lv_obj_set_scroll_on_focus(s->field, false);
    lv_obj_set_style_text_font(s->field, meshcore_typography_navigation(c ? 320 : 1280), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_color(s->field, lv_color_hex(0x7F7598), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(s->field, lv_color_hex(0x0E0A18), 0);
    lv_obj_set_style_bg_opa(s->field, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0x514269), 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0xB58CF0), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(s->field, 1, 0);
    lv_obj_set_style_radius(s->field, 10, 0);
    lv_obj_set_style_pad_hor(s->field, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(s->field, c ? 5 : 10, 0);
    lv_obj_set_style_border_color(s->field, lv_color_hex(0xC59BFF), LV_PART_CURSOR);
    if (!meshcore_field_setup(s->field, false)) /* selection, copy and paste */
        return false;
    lv_label_set_long_mode(s->status, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->status, lv_pct(100));
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    s->cancel = button(s, row, "FERMER", false, cancel_clicked);
    s->save = s->cancel ? button(s, row, "ENREGISTRER", true, save_clicked) : NULL;
    s->keyboard = s->save ? meshcore_keyboard_create(s->scrim, c, keyboard_action, s) : NULL;
    if (s->keyboard == NULL)
        return false;
    set_status(s, NULL, false);
    meshcore_keyboard_show(s->keyboard, false);
    lv_obj_set_hidden(s->scrim, true);
    return true;
}

/* ---- Page ----------------------------------------------------------------------------- */

static lv_obj_t *section(lv_obj_t *parent, bool compact)
{
    lv_obj_t *p = meshcore_ui_panel(parent);
    if (p == NULL)
        return NULL;
    lv_obj_set_size(p, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(p, compact ? 4 : 10, 0);
    lv_obj_set_style_pad_row(p, compact ? 1 : 4, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(0x352344), 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    return p;
}

static bool build_identity(settings_t *s, lv_obj_t *column, const lv_font_t *small)
{
    bool c = s->compact;
    lv_obj_t *identity = section(column, c);
    lv_obj_t *head = identity ? meshcore_ui_label(identity, "Profil Mesh", meshcore_typography_brand(), 0xC4A1FF)
                              : NULL;
    lv_obj_t *row = head ? box(identity, false) : NULL;
    lv_obj_t *caption = row ? meshcore_ui_label(row, "NOM", small, 0x9D8CBD) : NULL;
    s->name = caption ? text(row, "", meshcore_typography_navigation(c ? 320 : 1280), 0xF0E8FF) : NULL;
    /* Compact: the pictograms alone (antenna: advertise; pencil: edit). */
    s->advertise = s->name ? button(s, row, c ? LV_SYMBOL_WIFI : LV_SYMBOL_WIFI " ANNONCER", false, advertise_clicked)
                           : NULL;
    s->edit = s->advertise ? button(s, row, c ? LV_SYMBOL_EDIT : "MODIFIER", true, edit_clicked) : NULL;
    s->note = s->edit ? meshcore_ui_label(identity, "", small, 0x81758E) : NULL;
    s->key = s->note ? meshcore_ui_label(identity, "", small, 0xCBB8EA) : NULL;
    if (s->key == NULL)
        return false;
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, c ? 6 : 14, 0);
    lv_obj_set_style_pad_ver(row, c ? 2 : 4, 0);
    lv_obj_set_style_text_letter_space(caption, 2, 0);
    lv_obj_set_width(caption, LV_SIZE_CONTENT);
    lv_obj_set_hidden(caption, c);
    lv_obj_set_width(s->name, 0);
    lv_obj_set_flex_grow(s->name, 1);
    lv_label_set_long_mode(s->name, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->note, lv_pct(100));
    lv_label_set_long_mode(s->key, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->key, lv_pct(100));
    return true;
}

/* ---- Families ------------------------------------------------------------------------- */

static const char *const family_titles[FAMILIES] = {"AFFICHAGE ET VERROUILLAGE", "SYSTÈME", "MISE À JOUR"};
static const char *const family_summaries[FAMILIES] = {
    "thème, son, clavier, langue, heure, rétroéclairage, veille",
    "profil Mesh, radio, contacts, Wi-Fi, Bluetooth, GPS, carte, outils",
    "version installée, nouvelles versions"};

/* The band's top line and the icon of the family under it. */
static void draw_band(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_coords(s->band, &a);
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = lv_color_hex(0xC99AFF);
    d.width = 1;
    d.p1.x = a.x1;
    d.p1.y = a.y2;
    d.p2.x = a.x2;
    d.p2.y = a.y2;
    lv_draw_line(layer, &d);
    int32_t size = s->compact ? 14 : 20;
    meshcore_options_icon_draw(layer, (meshcore_options_icon_t)s->shown, a.x1 + (s->compact ? 9 : 14),
                               (a.y1 + a.y2) / 2, size, 2, 0xD9C4FF);
}

static bool build_band(settings_t *s, lv_obj_t *body)
{
    bool c = s->compact;
    s->band = meshcore_ui_panel(body);
    s->band_title = s->band ? text(s->band, family_titles[0], c ? meshcore_typography_micro() : meshcore_typography_mono(),
                                   0xD9C4FF)
                            : NULL;
    s->band_summary = s->band_title ? text(s->band, family_summaries[0], meshcore_typography_micro(), 0x81758E) : NULL;
    if (s->band_summary == NULL || lv_obj_add_event_cb(s->band, draw_band, LV_EVENT_DRAW_POST, s) == NULL)
        return false;
    lv_obj_set_size(s->band, lv_pct(100), c ? 28 : 40);
    lv_obj_set_flex_flow(s->band, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s->band, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_left(s->band, c ? 20 : 32, 0);
    lv_obj_set_style_pad_column(s->band, c ? 6 : 14, 0);
    lv_obj_set_style_text_letter_space(s->band_title, c ? 1 : 3, 0);
    lv_label_set_long_mode(s->band_summary, LV_LABEL_LONG_MODE_DOTS); /* one line, "…" when narrow */
    lv_obj_set_size(s->band_summary, 1, lv_font_get_line_height(meshcore_typography_micro()));
    lv_obj_set_flex_grow(s->band_summary, 1);
    return true;
}

/* The icon of a family, left of its title. */
static void draw_family_head(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_obj_t *head = lv_event_get_current_target(e);
    if (layer == NULL)
        return;
    for (unsigned int i = 0; i < FAMILIES; ++i)
        if (s->family_head[i] == head) {
            lv_area_t a;
            lv_obj_get_coords(head, &a);
            meshcore_options_icon_draw(layer, (meshcore_options_icon_t)i, a.x1 + (s->compact ? 8 : 12),
                                       (a.y1 + a.y2) / 2, s->compact ? 14 : 20, 2, 0xC99AFF);
        }
}

/* One family: a distinct frame in the list, its title strip on top. The
 * families follow one another; the band over the list names the one being
 * read (0.6.3: one scrolling page instead of three tiles to choose from). */
static lv_obj_t *family(settings_t *s, unsigned int index)
{
    bool c = s->compact;
    lv_obj_t *f = lv_obj_create(s->frame);
    if (f == NULL)
        return NULL;
    meshcore_ui_surface(f);
    lv_obj_set_size(f, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(f, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(f, c ? 3 : 10, 0);
    lv_obj_set_style_pad_all(f, c ? 4 : 10, 0);
    lv_obj_set_style_pad_bottom(f, c ? 6 : 14, 0);
    lv_obj_set_style_border_width(f, 1, 0);
    lv_obj_set_style_border_color(f, lv_color_hex(0x4A3466), 0);
    lv_obj_set_style_bg_color(f, lv_color_hex(0x0E0A16), 0);
    lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
    lv_obj_t *head = meshcore_ui_panel(f);
    lv_obj_t *title = head ? text(head, family_titles[index], c ? meshcore_typography_micro() : meshcore_typography_mono(),
                                  0xE6D6FF)
                           : NULL;
    lv_obj_t *summary = title ? text(head, family_summaries[index], meshcore_typography_micro(), 0x81758E) : NULL;
    if (summary == NULL || lv_obj_add_event_cb(head, draw_family_head, LV_EVENT_DRAW_POST, s) == NULL)
        return NULL;
    s->family_head[index] = head;
    lv_obj_set_size(head, lv_pct(100), c ? 24 : 36);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_left(head, c ? 20 : 32, 0);
    lv_obj_set_style_pad_column(head, c ? 6 : 14, 0);
    lv_obj_set_style_border_side(head, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(head, 1, 0);
    lv_obj_set_style_border_color(head, lv_color_hex(0x352344), 0);
    lv_obj_set_style_text_letter_space(title, c ? 1 : 3, 0);
    lv_label_set_long_mode(summary, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(summary, 1, lv_font_get_line_height(meshcore_typography_micro()));
    lv_obj_set_flex_grow(summary, 1);
    return f;
}

/* The band names a family (no scrolling). */
static void band_follow(settings_t *s, unsigned int index)
{
    if (index >= FAMILIES || (index == s->shown && s->band_title != NULL &&
                              strcmp(lv_label_get_text(s->band_title), family_titles[index]) == 0))
        return;
    s->shown = index;
    lv_label_set_text_static(s->band_title, family_titles[index]);
    lv_label_set_text(s->band_summary, family_summaries[index]); /* a copy: "…" needs one */
    lv_obj_invalidate(s->band); /* the icon */
}

/* The family being read: the last one whose title strip has reached the top
 * of the list; at the very end of the list, the last family (it may be too
 * short to reach the top). */
static unsigned int family_at_top(const settings_t *s)
{
    if (lv_obj_get_scroll_bottom(s->frame) <= 0 && lv_obj_get_scroll_y(s->frame) > 0)
        return FAMILIES - 1;
    int32_t top = lv_obj_get_scroll_y(s->frame) + (s->compact ? 12 : 24);
    unsigned int at = 0;
    for (unsigned int i = 0; i < FAMILIES; ++i)
        if (lv_obj_get_y(s->family[i]) <= top)
            at = i;
    return at;
}

static void frame_scrolled(lv_event_t *e)
{
    settings_t *s = lv_event_get_user_data(e);
    if (s->frame != NULL && lv_event_get_target(e) == s->frame)
        band_follow(s, family_at_top(s));
}

/* Brings a family's title strip to the top of the list (or as far as the
 * list goes). */
static void show_family(settings_t *s, unsigned int index)
{
    if (index >= FAMILIES)
        return;
    meshcore_settings_dismiss(s->frame); /* no sheet stays open over another family */
    lv_obj_update_layout(s->frame);
    /* Its frame flush with the top edge of the list (the list's padding
     * scrolled away too, so nothing of the family before shows); the first
     * family: the top of the list. */
    int32_t y = index == 0 ? 0 : lv_obj_get_y(s->family[index]) + lv_obj_get_style_pad_top(s->frame, LV_PART_MAIN);
    int32_t most = lv_obj_get_scroll_y(s->frame) + lv_obj_get_scroll_bottom(s->frame);
    lv_obj_scroll_to_y(s->frame, LV_CLAMP(0, y, LV_MAX(0, most)), LV_ANIM_OFF);
    band_follow(s, index);
    meshcore_settings_update(s->frame);
}

static void workspace_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    settings_t *s = lv_event_get_user_data(e);
    if (s->frame != NULL)
        lv_obj_set_user_data(s->frame, NULL);
    lv_free(s);
}

lv_obj_t *meshcore_settings_create(lv_obj_t *workspace)
{
    lv_obj_t *body = meshcore_workspace_body(workspace);
    settings_t *s = body ? lv_zalloc(sizeof(*s)) : NULL;
    if (s == NULL)
        return NULL;
    if (lv_obj_add_event_cb(workspace, workspace_deleted, LV_EVENT_DELETE, s) == NULL) {
        lv_free(s);
        return NULL;
    }
    s->workspace = workspace;
    s->compact = meshcore_ui_compact(workspace);
    const lv_font_t *small = s->compact ? meshcore_typography_micro() : meshcore_typography_mono();
    /* The band stays put over the list, which scrolls under it, and names
     * the family being read. */
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, s->compact ? 2 : 6, 0);
    if (!build_band(s, body))
        goto fail;
    s->frame = meshcore_ui_panel(body);
    if (s->frame == NULL)
        goto fail;
    lv_obj_set_user_data(s->frame, s);
    lv_obj_set_width(s->frame, lv_pct(100));
    lv_obj_set_flex_grow(s->frame, 1);
    lv_obj_set_style_pad_all(s->frame, s->compact ? 4 : 12, 0);
    lv_obj_set_style_pad_row(s->frame, s->compact ? 3 : 10, 0);
    lv_obj_set_flex_flow(s->frame, LV_FLEX_FLOW_COLUMN);
    bool c = s->compact;
    for (unsigned int i = 0; i < FAMILIES; ++i)
        if ((s->family[i] = family(s, i)) == NULL)
            goto fail;
    if (!meshcore_ui_scroller(s->frame) ||
        /* Affichage et verrouillage */
        (s->display = meshcore_display_settings_create(s->family[0], c)) == NULL ||
        /* Système */
        !build_identity(s, s->family[1], small) ||
        (s->mesh = meshcore_mesh_settings_create(s->family[1], workspace, c)) == NULL ||
        (s->wifi = meshcore_wifi_settings_create(s->family[1], workspace)) == NULL ||
        (s->bluetooth = meshcore_bluetooth_settings_create(s->family[1], c)) == NULL ||
        (s->map = meshcore_map_settings_create(s->family[1], workspace)) == NULL ||
        (s->gps = meshcore_map_settings_gps(s->map, s->family[1])) == NULL ||
        (s->tools = meshcore_tools_settings_create(s->family[1], c)) == NULL ||
        /* Mise à jour */
        (s->update = meshcore_update_settings_create(s->family[2], c)) == NULL || !build_sheet(s))
        goto fail;
    /* GPS right after Bluetooth, the map section after it. */
    lv_obj_move_to_index(s->gps, lv_obj_get_index(s->bluetooth) + 1);
    if (lv_obj_add_event_cb(s->frame, frame_scrolled, LV_EVENT_SCROLL, s) == NULL)
        goto fail;
    /* No family tiles: the room goes to the list. */
    meshcore_workspace_set_cardless(workspace, true);
    s->shown = FAMILIES; /* none yet: band_follow() writes the first */
    band_follow(s, 0);
    meshcore_settings_update(s->frame);
    return s->frame;
fail:
    LV_LOG_ERROR("Cannot assemble the Options screen");
    if (s->scrim != NULL)
        lv_obj_delete(s->scrim);
    s->scrim = NULL;
    if (s->frame != NULL) {
        lv_obj_set_user_data(s->frame, NULL);
        lv_obj_delete(s->frame);
        s->frame = NULL;
    }
    return NULL; /* s is freed with the workspace */
}

void meshcore_settings_bind_model(lv_obj_t *settings, meshcore_model_t *model)
{
    settings_t *s = state(settings);
    if (s == NULL)
        return;
    close_sheet(s);
    s->model = model;
    s->waiting = s->renamed = false;
    meshcore_mesh_settings_bind_model(s->mesh, model);
    meshcore_tools_settings_bind_model(s->tools, model);
    meshcore_settings_update(settings);
}

void meshcore_settings_update(lv_obj_t *settings)
{
    settings_t *s = state(settings);
    if (s == NULL)
        return;
    const char *name = s->model ? meshcore_model_self_name(s->model) : "";
    if (strcmp(lv_label_get_text(s->name), name[0] ? name : "—") != 0)
        lv_label_set_text(s->name, name[0] ? name : "—");
    if (s->waiting && s->model != NULL) {
        meshcore_action_state_t st = meshcore_model_name_state(s->model);
        if (st == MESHCORE_ACTION_IDLE) {
            s->waiting = false;
            s->renamed = true;
            close_sheet(s);
        } else if (st == MESHCORE_ACTION_FAILED) {
            s->waiting = false;
            set_status(s, "Échec : le module radio n’a pas enregistré le nom. Vérifie la connexion.", true);
        }
    }
    bool advert_busy = s->model != NULL && (meshcore_model_advert_state(s->model) == MESHCORE_ACTION_QUEUED ||
                                            meshcore_model_advert_state(s->model) == MESHCORE_ACTION_RUNNING);
    lv_obj_set_hidden(s->advertise, !s->renamed);
    lv_obj_set_state(s->advertise, LV_STATE_DISABLED, advert_busy);
    lv_obj_set_state(s->edit, LV_STATE_DISABLED, s->model == NULL);
    const char *note = s->model == NULL ? "Aucun module radio : nom indisponible."
                       : s->renamed     ? "Nom enregistré : les autres le verront à ta prochaine annonce."
                       : advert_busy    ? "Annonce en cours…"
                                        : "Le nom que les autres nœuds voient dans tes annonces (CMD_SET_ADVERT_NAME).";
    if (strcmp(lv_label_get_text(s->note), note) != 0)
        lv_label_set_text(s->note, note);
    const uint8_t *key = s->model ? meshcore_model_self_key(s->model) : NULL;
    char text[96] = "Clé publique : inconnue (aucun module radio).";
    if (key != NULL)
        snprintf(text, sizeof(text), "Clé publique : %02X%02X%02X%02X%02X%02X%02X%02X… (partagée par le QR de Contacts)",
                 key[0], key[1], key[2], key[3], key[4], key[5], key[6], key[7]);
    if (strcmp(lv_label_get_text(s->key), text) != 0)
        lv_label_set_text(s->key, text);
    refresh_sheet(s);
    meshcore_map_settings_update(s->map);
    meshcore_wifi_settings_update(s->wifi);
    meshcore_mesh_settings_update(s->mesh);
    meshcore_device_settings_update(s->display);
    meshcore_device_settings_update(s->bluetooth);
    meshcore_device_settings_update(s->tools);
    meshcore_device_settings_update(s->update);
}

void meshcore_settings_dismiss(lv_obj_t *settings)
{
    settings_t *s = state(settings);
    if (s != NULL) {
        close_sheet(s);
        meshcore_map_settings_dismiss(s->map);
        meshcore_wifi_settings_dismiss(s->wifi);
        meshcore_mesh_settings_dismiss(s->mesh);
    }
}

lv_obj_t *meshcore_settings_wifi(lv_obj_t *settings)
{
    settings_t *s = state(settings);
    return s ? s->wifi : NULL;
}

bool meshcore_settings_show_family(lv_obj_t *settings, unsigned int index)
{
    settings_t *s = state(settings);
    if (s == NULL || index >= FAMILIES)
        return false;
    show_family(s, index);
    return true;
}

lv_obj_t *meshcore_settings_part(lv_obj_t *settings, meshcore_settings_part_t part)
{
    settings_t *s = state(settings);
    if (s == NULL)
        return NULL;
    switch (part) {
    case MESHCORE_SETTINGS_DISPLAY:
        return s->display;
    case MESHCORE_SETTINGS_MESH:
        return s->mesh;
    case MESHCORE_SETTINGS_BLUETOOTH:
        return s->bluetooth;
    case MESHCORE_SETTINGS_GPS:
        return s->gps;
    case MESHCORE_SETTINGS_TOOLS:
        return s->tools;
    case MESHCORE_SETTINGS_UPDATE:
        return s->update;
    }
    return NULL;
}

lv_obj_t *meshcore_settings_map(lv_obj_t *settings)
{
    settings_t *s = state(settings);
    return s ? s->map : NULL;
}

bool meshcore_settings_snapshot(lv_obj_t *settings, meshcore_settings_snapshot_t *out)
{
    settings_t *s = state(settings);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    snprintf(out->name, sizeof(out->name), "%s", s->model ? meshcore_model_self_name(s->model) : "");
    out->editing = !lv_obj_is_hidden(s->scrim);
    out->keyboard = !lv_obj_is_hidden(s->keyboard);
    out->waiting = s->waiting;
    out->renamed = s->renamed;
    if (s->failed)
        snprintf(out->error, sizeof(out->error), "%s", lv_label_get_text(s->status));
    out->edit = s->edit;
    out->field = s->field;
    out->save = s->save;
    out->cancel = s->cancel;
    out->advertise = s->advertise;
    out->family = s->shown;
    out->band = s->band;
    snprintf(out->band_title, sizeof(out->band_title), "%s", lv_label_get_text(s->band_title));
    snprintf(out->band_summary, sizeof(out->band_summary), "%s", lv_label_get_text(s->band_summary));
    for (unsigned int i = 0; i < FAMILIES; ++i)
        out->families[i] = s->family[i];
    return true;
}
