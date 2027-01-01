#include "meshcore_scanner.h"
#include "app/meshcore_i18n.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define FRAME_MS 40U          /* scan line, while aiming */
#define SWEEP_PERIOD_MS 1800U /* one way down and up */
#define DONE_MS 1100U         /* "ajouté" shown, then closed */
#define NOTE_MISSING N_("Camera unavailable: Tab5 driver to come.")

typedef struct {
    lv_obj_t *scrim, *card, *finder, *live, *frozen, *title, *kind, *name, *detail, *status;
    lv_obj_t *confirm, *confirm_label, *cancel, *cancel_label;
    lv_timer_t *timer;
    meshcore_model_t *model; /* borrowed */
    meshcore_scanner_phase_t phase;
    meshcore_share_link_t link;
    char url[MESHCORE_SHARE_URL_SIZE];
    uint32_t done_at; /* lv_tick of the success */
    bool compact, known, failed;
} scanner_t;

static lv_obj_t *shown_scanner; /* the scanner on screen, for the camera */
static const char *source_note;
/* Camera: started while a scanner is on screen and aiming, stopped otherwise. */
static void (*camera_start)(void);
static void (*camera_stop)(void);
static bool camera_running;

static void camera_follow(void);

static scanner_t *state(lv_obj_t *scanner) { return scanner ? lv_obj_get_user_data(scanner) : NULL; }

/* ---- Drawing ----------------------------------------------------------------- */

static void line(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width, uint32_t color,
                 lv_opa_t opa)
{
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = lv_color_hex(color);
    l.opa = opa;
    l.width = width;
    l.round_start = l.round_end = 1;
    l.p1.x = x1;
    l.p1.y = y1;
    l.p2.x = x2;
    l.p2.y = y2;
    lv_draw_line(layer, &l);
}

void meshcore_scanner_draw_camera(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t scale, uint32_t color,
                                  lv_opa_t opa)
{
    if (layer == NULL || scale < 1)
        return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_TRANSP;
    d.border_color = lv_color_hex(color);
    d.border_opa = opa;
    d.border_width = scale > 1 ? 2 : 1;
    d.radius = 2 * scale;
    lv_area_t body = {cx - 8 * scale, cy - 4 * scale, cx + 8 * scale - 1, cy + 6 * scale - 1};
    lv_draw_rect(layer, &d, &body);
    /* Viewfinder bump on top, a little left of the middle. */
    lv_area_t bump = {cx - 4 * scale, cy - 6 * scale, cx + 1 * scale, cy - 4 * scale};
    d.radius = scale;
    lv_draw_rect(layer, &d, &bump);
    /* Lens, and its glint. */
    lv_draw_arc_dsc_t a;
    lv_draw_arc_dsc_init(&a);
    a.color = lv_color_hex(color);
    a.opa = opa;
    a.width = d.border_width;
    a.center.x = cx;
    a.center.y = cy + scale;
    a.radius = (uint16_t)(3 * scale + 1);
    a.start_angle = 0;
    a.end_angle = 360;
    lv_draw_arc(layer, &a);
    lv_area_t glint = {cx + 5 * scale - 1, cy - 2 * scale - 1, cx + 5 * scale, cy - 2 * scale};
    d.bg_color = lv_color_hex(color);
    d.bg_opa = opa;
    d.border_width = 0;
    d.radius = 1;
    lv_draw_rect(layer, &d, &glint);
}

/* Viewfinder: corner brackets, and while aiming a scan line with its glow. */
static void draw_finder(lv_event_t *e)
{
    scanner_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (s == NULL || layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_coords(s->finder, &a);
    int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a), arm = w / 6, inset = 10;
    bool locked = s->phase != MESHCORE_SCANNER_AIMING;
    uint32_t color = locked ? 0x7CF0C0 : 0xC99AFF;
    int32_t x1 = a.x1 + inset, y1 = a.y1 + inset, x2 = a.x2 - inset, y2 = a.y2 - inset;
    line(layer, x1, y1, x1 + arm, y1, 3, color, LV_OPA_COVER);
    line(layer, x1, y1, x1, y1 + arm, 3, color, LV_OPA_COVER);
    line(layer, x2, y1, x2 - arm, y1, 3, color, LV_OPA_COVER);
    line(layer, x2, y1, x2, y1 + arm, 3, color, LV_OPA_COVER);
    line(layer, x1, y2, x1 + arm, y2, 3, color, LV_OPA_COVER);
    line(layer, x1, y2, x1, y2 - arm, 3, color, LV_OPA_COVER);
    line(layer, x2, y2, x2 - arm, y2, 3, color, LV_OPA_COVER);
    line(layer, x2, y2, x2, y2 - arm, 3, color, LV_OPA_COVER);
    if (locked)
        return;
    /* Triangle wave over the inner height, eased by its glow. */
    uint32_t t = lv_tick_get() % SWEEP_PERIOD_MS, half = SWEEP_PERIOD_MS / 2U;
    int32_t span = h - 2 * inset - 16;
    int32_t y = y1 + 8 + (int32_t)((t < half ? t : SWEEP_PERIOD_MS - t) * (uint32_t)span / half);
    bool down = t < half;
    lv_draw_rect_dsc_t g;
    lv_draw_rect_dsc_init(&g);
    g.bg_grad.dir = LV_GRAD_DIR_VER;
    g.bg_grad.stops_count = 2;
    g.bg_grad.stops[0].color = lv_color_hex(0xA46BFF);
    g.bg_grad.stops[1].color = lv_color_hex(0xA46BFF);
    g.bg_grad.stops[0].opa = down ? LV_OPA_TRANSP : 110;
    g.bg_grad.stops[1].opa = down ? 110 : LV_OPA_TRANSP;
    g.bg_grad.stops[0].frac = 0;
    g.bg_grad.stops[1].frac = 255;
    lv_area_t trail = {x1 + 4, down ? y - 22 : y, x2 - 4, down ? y : y + 22};
    lv_draw_rect(layer, &g, &trail);
    line(layer, x1 + 4, y, x2 - 4, y, 2, 0xF0E4FF, LV_OPA_COVER);
}

static void draw_title_icon(lv_event_t *e)
{
    scanner_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_current_target(e), &a);
    meshcore_scanner_draw_camera(layer, a.x1 + 11, (a.y1 + a.y2) / 2, 1, s->phase == MESHCORE_SCANNER_AIMING ? 0xC99AFF
                                                                                                          : 0x7CF0C0,
                                 LV_OPA_COVER);
}

/* ---- State ------------------------------------------------------------------- */

static void set_status(scanner_t *s, const char *text, bool failed)
{
    s->failed = failed && text != NULL;
    lv_label_set_text(s->status, text ? text : "");
    lv_obj_set_style_text_color(s->status, lv_color_hex(failed ? 0xFF8FB5 : 0x9D96B3), 0);
    lv_obj_set_hidden(s->status, text == NULL || text[0] == '\0');
}

static void key_line(const uint8_t *k, size_t size, const char *prefix, char out[64])
{
    snprintf(out, 64, "%s%02x%02x%02x%02x…%02x%02x%02x%02x", prefix, k[0], k[1], k[2], k[3], k[size - 4],
             k[size - 3], k[size - 2], k[size - 1]);
}

static const char *type_name(meshcore_node_type_t type)
{
    switch (type) {
    case MESHCORE_NODE_REPEATER:
        return _("REPEATER");
    case MESHCORE_NODE_ROOM:
        return _("ROOM");
    case MESHCORE_NODE_SENSOR:
        return _("SENSOR");
    default:
        return _("CLIENT");
    }
}

/* Lays the card out for the current phase. */
static void refresh(scanner_t *s)
{
    bool aiming = s->phase == MESHCORE_SCANNER_AIMING, found = !aiming;
    lv_obj_set_hidden(s->frozen, aiming);
    if (!aiming)
        lv_obj_set_hidden(s->live, true); /* the code read replaces the picture */
    lv_obj_set_hidden(s->kind, aiming);
    lv_obj_set_hidden(s->name, aiming);
    lv_obj_set_hidden(s->detail, false);
    lv_obj_set_hidden(s->confirm, aiming || s->phase == MESHCORE_SCANNER_DONE);
    lv_label_set_text(s->cancel_label, s->phase == MESHCORE_SCANNER_DONE ? _("CLOSE") : found ? _("CANCEL") : _("CLOSE"));
    lv_obj_set_state(s->confirm, LV_STATE_DISABLED, s->phase == MESHCORE_SCANNER_SENDING);
    if (aiming) {
        lv_label_set_text(s->title, _("SCAN A QR CODE"));
        lv_label_set_text(s->detail, _("Aim at the QR code of a MeshCore contact or channel (MeshCore app or another CORE5)."));
        if (!s->failed)
            set_status(s, source_note ? source_note : _(NOTE_MISSING), false);
    } else {
        char line1[64];
        lv_label_set_text(s->title, s->phase == MESHCORE_SCANNER_DONE ? _("ADDED") : _("QR CODE READ"));
        lv_label_set_text(s->name, s->link.name);
        if (s->link.kind == MESHCORE_SHARE_CONTACT) {
            char kind[48];
            snprintf(kind, sizeof(kind), _("CONTACT • %s"), type_name(s->link.type));
            lv_label_set_text(s->kind, kind);
            key_line(s->link.key, sizeof(s->link.key), _("Key "), line1);
            lv_label_set_text(s->confirm_label, s->known ? _("UPDATE") : _("ADD"));
        } else {
            meshcore_channel_kind_t ck = meshcore_channel_kind(s->link.name, s->link.secret);
            lv_label_set_text(s->kind, ck == MESHCORE_CHANNEL_PUBLIC    ? _("CHANNEL • PUBLIC")
                                       : ck == MESHCORE_CHANNEL_HASHTAG ? _("CHANNEL • #HASHTAG")
                                                                        : _("CHANNEL • PRIVATE"));
            key_line(s->link.secret, sizeof(s->link.secret), _("Secret "), line1);
            lv_label_set_text(s->confirm_label, _("JOIN"));
        }
        lv_label_set_text(s->detail, line1);
    }
    lv_obj_invalidate(s->finder);
    if (aiming && !lv_obj_is_hidden(s->scrim)) {
        lv_timer_resume(s->timer);
        lv_timer_reset(s->timer);
    }
    camera_follow();
}

static void aim(scanner_t *s)
{
    s->phase = MESHCORE_SCANNER_AIMING;
    memset(&s->link, 0, sizeof(s->link));
    s->url[0] = '\0';
    s->known = false;
    set_status(s, NULL, false);
    refresh(s);
}

static void tick(lv_timer_t *t)
{
    scanner_t *s = lv_timer_get_user_data(t);
    if (lv_obj_is_hidden(s->scrim)) {
        lv_timer_pause(t);
        return;
    }
    if (s->phase == MESHCORE_SCANNER_DONE) {
        if (lv_tick_elaps(s->done_at) >= DONE_MS)
            meshcore_scanner_close(s->scrim);
        return;
    }
    if (s->phase == MESHCORE_SCANNER_AIMING)
        lv_obj_invalidate(s->finder);
    else
        lv_timer_pause(t);
}

static void confirm(scanner_t *s)
{
    if (s->phase != MESHCORE_SCANNER_FOUND)
        return;
    const char *error = NULL;
    if (s->model == NULL)
        error = _("No radio module: cannot add.");
    else if (s->link.kind == MESHCORE_SHARE_CHANNEL) {
        if (meshcore_model_find_channel(s->model, s->link.secret, NULL))
            error = _("This channel is already in your list.");
        else if (meshcore_model_conversation_count(s->model) >= MESHCORE_MODEL_MAX_CONVERSATIONS)
            error = _("List full: 10 conversations at most.");
        else if (!meshcore_model_request_channel(s->model, s->link.name, s->link.secret))
            error = _("A channel addition is already running, try again in a moment.");
    } else if (!meshcore_model_request_contact(s->model, s->link.name, s->link.key, s->link.type))
        error = _("A contact addition is already running, try again in a moment.");
    if (error != NULL) {
        set_status(s, error, true);
        return;
    }
    s->phase = MESHCORE_SCANNER_SENDING;
    set_status(s, _("Sending to the radio module…"), false);
    refresh(s);
}

static void confirm_clicked(lv_event_t *e) { confirm(lv_event_get_user_data(e)); }

static void cancel_clicked(lv_event_t *e)
{
    scanner_t *s = lv_event_get_user_data(e);
    /* ANNULER drops the code and aims again; FERMER closes. */
    if (s->phase == MESHCORE_SCANNER_FOUND)
        aim(s);
    else
        meshcore_scanner_close(s->scrim);
}

/* A touch beside the card closes nothing: the front camera sits right
 * above the screen, and a finger near it touches the screen's top edge
 * (0.6.4: the scanner closed each time Pierre aimed). FERMER or Escape
 * close it. The scrim still keeps the touches off the page below. */
static void scrim_clicked(lv_event_t *e) { (void)e; }

static void scanner_deleted(lv_event_t *e)
{
    lv_obj_t *scrim = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != scrim)
        return;
    scanner_t *s = lv_obj_get_user_data(scrim);
    if (shown_scanner == scrim) {
        shown_scanner = NULL;
        camera_follow();
    }
    if (s != NULL)
        lv_timer_delete(s->timer);
    lv_free(s);
    lv_obj_set_user_data(scrim, NULL);
}

/* ---- Construction ------------------------------------------------------------ */

static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    if (label == NULL)
        return NULL;
    lv_label_set_text(label, "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, lv_pct(100));
    return label;
}

static lv_obj_t *button(scanner_t *s, lv_obj_t *parent, lv_obj_t **label, bool primary, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_obj_create(parent);
    *label = b ? lv_label_create(b) : NULL;
    if (*label == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_clickable(b, true);
    lv_obj_set_height(b, s->compact ? 38 : 46);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x6F55A0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_obj_set_style_text_font(*label, meshcore_typography_controls(), 0);
    lv_obj_set_style_text_color(*label, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_letter_space(*label, s->compact ? 1 : 2, 0);
    lv_obj_center(*label);
    return b;
}

lv_obj_t *meshcore_scanner_create(lv_obj_t *workspace, bool compact)
{
    scanner_t *s = lv_zalloc(sizeof(*s));
    lv_obj_t *scrim = s ? lv_obj_create(workspace) : NULL;
    if (scrim == NULL) {
        lv_free(s);
        return NULL;
    }
    s->timer = lv_timer_create(tick, FRAME_MS, s);
    if (s->timer == NULL || lv_obj_add_event_cb(scrim, scanner_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        if (s->timer != NULL)
            lv_timer_delete(s->timer);
        lv_free(s);
        lv_obj_delete(scrim);
        return NULL;
    }
    lv_timer_pause(s->timer);
    lv_obj_set_user_data(scrim, s);
    s->scrim = scrim;
    s->compact = compact;
    meshcore_ui_surface(scrim);
    lv_obj_set_floating(scrim, true);
    lv_obj_set_scroll_on_focus(scrim, false);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 190, 0);

    s->card = lv_obj_create(scrim);
    if (s->card == NULL || lv_obj_add_event_cb(scrim, scrim_clicked, LV_EVENT_CLICKED, NULL) == NULL)
        goto fail;
    meshcore_ui_surface(s->card);
    lv_obj_set_size(s->card, compact ? lv_pct(94) : 660, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(s->card, compact ? 290 : lv_pct(96), 0);
    lv_obj_center(s->card);
    lv_obj_set_flex_flow(s->card, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s->card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(s->card, compact ? 14 : 24, 0);
    lv_obj_set_style_pad_gap(s->card, compact ? 10 : 24, 0);
    lv_obj_set_style_radius(s->card, 16, 0);
    lv_obj_set_style_border_width(s->card, 1, 0);
    lv_obj_set_style_border_color(s->card, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->card, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->card, LV_OPA_COVER, 0);
    meshcore_ui_shadow(s->card, 40, 0);
    lv_obj_set_style_shadow_color(s->card, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->card, 70, 0);

    /* Viewfinder, where the camera picture will go; the code read is shown
     * frozen in it. */
    int32_t side = compact ? 168 : 232;
    s->finder = lv_obj_create(s->card);
    s->live = s->finder ? lv_image_create(s->finder) : NULL; /* the camera's picture */
    s->frozen = s->live ? lv_qrcode_create(s->finder) : NULL;
    /* Brackets and scan line over the picture: drawn after the children. */
    if (s->frozen == NULL || lv_obj_add_event_cb(s->finder, draw_finder, LV_EVENT_DRAW_POST_END, s) == NULL)
        goto fail;
    lv_obj_set_hidden(s->live, true);
    lv_obj_center(s->live);
    lv_obj_set_clickable(s->live, false);
    meshcore_ui_surface(s->finder);
    lv_obj_set_size(s->finder, side, side);
    lv_obj_set_style_radius(s->finder, 12, 0);
    lv_obj_set_style_clip_corner(s->finder, true, 0);
    lv_obj_set_style_bg_color(s->finder, lv_color_hex(0x07060C), 0);
    lv_obj_set_style_bg_opa(s->finder, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s->finder, 1, 0);
    lv_obj_set_style_border_color(s->finder, lv_color_hex(0x2F2540), 0);
    lv_qrcode_set_size(s->frozen, side - 56);
    lv_qrcode_set_dark_color(s->frozen, lv_color_hex(0x120C1E));
    lv_qrcode_set_light_color(s->frozen, lv_color_hex(0xDCD3F0));
    lv_qrcode_set_quiet_zone(s->frozen, true);
    lv_obj_set_style_opa(s->frozen, 200, 0);
    lv_obj_center(s->frozen);

    lv_obj_t *info = lv_obj_create(s->card);
    if (info == NULL)
        goto fail;
    meshcore_ui_surface(info);
    lv_obj_set_size(info, compact ? lv_pct(100) : 330, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(info, compact ? 5 : 10, 0);
    s->title = text(info, meshcore_typography_controls(), 0xE2CCFF);
    s->kind = text(info, meshcore_typography_mono(), 0x7CF0C0);
    s->name = text(info, meshcore_typography_controls(), 0xF4EEFF);
    s->detail = text(info, meshcore_typography_mono(), 0xB9B0CF);
    s->status = text(info, meshcore_typography_mono(), 0x9D96B3);
    lv_obj_t *row = lv_obj_create(info);
    if (s->title == NULL || s->kind == NULL || s->name == NULL || s->detail == NULL || s->status == NULL ||
        row == NULL || lv_obj_add_event_cb(s->title, draw_title_icon, LV_EVENT_DRAW_MAIN_END, s) == NULL)
        goto fail;
    lv_obj_set_style_pad_left(s->title, 28, 0); /* room for the camera */
    lv_obj_set_style_text_letter_space(s->title, 2, 0);
    lv_obj_set_style_text_letter_space(s->kind, 2, 0);
    meshcore_ui_surface(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_style_margin_top(row, compact ? 2 : 6, 0);
    s->cancel = button(s, row, &s->cancel_label, false, cancel_clicked);
    s->confirm = s->cancel ? button(s, row, &s->confirm_label, true, confirm_clicked) : NULL;
    if (s->confirm == NULL)
        goto fail;
    lv_obj_set_hidden(scrim, true);
    aim(s);
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the QR scanner");
    lv_obj_delete(scrim); /* frees s and its timer */
    return NULL;
}

/* ---- Public API ---------------------------------------------------------------- */

void meshcore_scanner_bind_model(lv_obj_t *scanner, meshcore_model_t *model)
{
    scanner_t *s = state(scanner);
    if (s == NULL)
        return;
    s->model = model;
    if (s->phase != MESHCORE_SCANNER_AIMING)
        aim(s);
}

static void close_overlay(void *user) { meshcore_scanner_close(user); }
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, NULL};

void meshcore_scanner_open(lv_obj_t *scanner)
{
    scanner_t *s = state(scanner);
    if (s == NULL)
        return;
    lv_obj_set_hidden(scanner, false);
    lv_obj_move_foreground(scanner);
    meshcore_overlay_shown(scanner, &overlay_ops, scanner);
    shown_scanner = scanner;
    lv_obj_set_hidden(s->live, true); /* until the first picture */
    aim(s);
}

void meshcore_scanner_close(lv_obj_t *scanner)
{
    scanner_t *s = state(scanner);
    if (s == NULL)
        return;
    lv_obj_set_hidden(scanner, true);
    meshcore_overlay_hidden(scanner);
    lv_timer_pause(s->timer);
    if (shown_scanner == scanner)
        shown_scanner = NULL;
    /* A request already sent goes on in the radio; the list will show it. */
    aim(s);
    lv_timer_pause(s->timer);
    camera_follow();
}

bool meshcore_scanner_feed(lv_obj_t *scanner, const char *text)
{
    scanner_t *s = state(scanner);
    if (s == NULL || lv_obj_is_hidden(scanner) || s->phase != MESHCORE_SCANNER_AIMING || text == NULL)
        return false;
    meshcore_share_link_t link;
    if (!meshcore_share_parse(text, &link)) {
        /* 1.0.5: anything but a contact or channel link is said invalid,
         * and the scanner keeps aiming; an empty text is a code read whole
         * but refused by the reader (binary, control characters, too long). */
        set_status(s, strncmp(text, "meshcore://", 11) == 0
                          ? _("Invalid QR code: MeshCore link unreadable or incomplete.")
                          : _("Invalid QR code: not a MeshCore contact or channel."),
                   true);
        return false;
    }
    const uint8_t *own = s->model ? meshcore_model_self_key(s->model) : NULL;
    if (link.kind == MESHCORE_SHARE_CONTACT && own != NULL && memcmp(own, link.key, sizeof(link.key)) == 0) {
        set_status(s, _("This is your own QR code."), true);
        return false;
    }
    const meshcore_node_t *node = link.kind == MESHCORE_SHARE_CONTACT && s->model
                                      ? meshcore_model_find_node(s->model, link.key)
                                      : NULL;
    s->link = link;
    s->known = node != NULL && !node->pending;
    snprintf(s->url, sizeof(s->url), "%s", text);
    if (lv_qrcode_update(s->frozen, s->url, (uint32_t)strlen(s->url)) != LV_RESULT_OK)
        lv_obj_set_style_opa(s->frozen, LV_OPA_TRANSP, 0);
    else
        lv_obj_set_style_opa(s->frozen, 200, 0);
    s->phase = MESHCORE_SCANNER_FOUND;
    bool joined = link.kind == MESHCORE_SHARE_CHANNEL && s->model && meshcore_model_find_channel(s->model, link.secret, NULL);
    set_status(s, joined ? _("This channel is already in your list.") : s->known ? _("Already in your contacts: name and type will be updated.") : NULL,
               joined);
    refresh(s);
    return true;
}

void meshcore_scanner_update(lv_obj_t *scanner)
{
    scanner_t *s = state(scanner);
    if (s == NULL || s->phase != MESHCORE_SCANNER_SENDING)
        return;
    bool done = false, failed = false;
    if (s->model == NULL)
        failed = true;
    else if (s->link.kind == MESHCORE_SHARE_CHANNEL) {
        meshcore_action_state_t st = meshcore_model_channel_state(s->model);
        done = st == MESHCORE_ACTION_IDLE && meshcore_model_find_channel(s->model, s->link.secret, NULL);
        failed = !done && (st == MESHCORE_ACTION_FAILED || st == MESHCORE_ACTION_IDLE);
    } else {
        meshcore_action_state_t st = meshcore_model_contact_state(s->model);
        const meshcore_node_t *n = meshcore_model_find_node(s->model, s->link.key);
        done = st == MESHCORE_ACTION_IDLE && n != NULL && !n->pending;
        failed = !done && (st == MESHCORE_ACTION_FAILED || st == MESHCORE_ACTION_IDLE);
    }
    if (done) {
        s->phase = MESHCORE_SCANNER_DONE;
        s->done_at = lv_tick_get();
        set_status(s, s->link.kind == MESHCORE_SHARE_CHANNEL ? _("Channel joined: it is in Messages.")
                                                             : _("Contact saved in the radio module."),
                   false);
        refresh(s);
        /* Closed by the timer: we may be inside a model listener here. */
        lv_timer_resume(s->timer);
    } else if (failed) {
        s->phase = MESHCORE_SCANNER_FOUND;
        set_status(s, _("Failed: the radio module did not answer. Check the connection, then try again."), true);
        refresh(s);
    }
}

lv_obj_t *meshcore_scanner_active(void) { return shown_scanner; }

static void camera_follow(void)
{
    scanner_t *s = state(shown_scanner);
    bool want = s != NULL && !lv_obj_is_hidden(shown_scanner) && s->phase == MESHCORE_SCANNER_AIMING;
    if (want == camera_running)
        return;
    camera_running = want;
    if (want && camera_start != NULL)
        camera_start();
    else if (!want && camera_stop != NULL)
        camera_stop();
}

void meshcore_scanner_set_camera(void (*start)(void), void (*stop)(void))
{
    if (camera_running && camera_stop != NULL)
        camera_stop();
    camera_running = false;
    camera_start = start;
    camera_stop = stop;
    camera_follow();
}

bool meshcore_scanner_show_frame(const lv_image_dsc_t *frame)
{
    scanner_t *s = state(shown_scanner);
    if (s == NULL || s->phase != MESHCORE_SCANNER_AIMING)
        return false;
    if (frame == NULL) {
        lv_obj_set_hidden(s->live, true);
        return true;
    }
    /* Same buffer, new pixels: an RGB565 picture whose rows are packed and
     * whose data meets LV_DRAW_BUF_ALIGN is drawn from the buffer itself,
     * never copied into a cache, so invalidating is enough. */
    if (lv_image_get_src(s->live) != frame)
        lv_image_set_src(s->live, frame);
    lv_obj_set_hidden(s->live, false);
    lv_obj_invalidate(s->live);
    return true;
}

void meshcore_scanner_set_source_note(const char *note)
{
    source_note = note;
    scanner_t *s = state(shown_scanner); /* the one on screen says it now */
    if (s != NULL && s->phase == MESHCORE_SCANNER_AIMING && !s->failed)
        set_status(s, note ? note : _(NOTE_MISSING), false);
}

bool meshcore_scanner_snapshot(lv_obj_t *scanner, meshcore_scanner_snapshot_t *out)
{
    scanner_t *s = state(scanner);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->phase = lv_obj_is_hidden(scanner) ? MESHCORE_SCANNER_HIDDEN : s->phase;
    out->link = s->link;
    out->known = s->known;
    if (s->failed)
        snprintf(out->error, sizeof(out->error), "%s", lv_label_get_text(s->status));
    out->confirm = s->confirm;
    out->cancel = s->cancel;
    return true;
}
