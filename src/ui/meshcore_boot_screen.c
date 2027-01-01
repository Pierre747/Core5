#include "meshcore_boot_screen.h"
#include "app/meshcore_i18n.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define BACKGROUND 0x080712
#define MARK 0xAE72FD
#define TEXT 0xEEE5FF
#define SECONDARY 0xB4A7C8
#define DETAIL 0x9A8FB0

static const uint32_t state_colour[MESHCORE_BOOT_STATE_COUNT] = {
    0x4A3F5C, /* waiting */
    0xA874FF, /* running */
    0x7CF0C0, /* done */
    0xF5B142, /* warning */
};

typedef struct {
    lv_obj_t *mark, *list, *version;
    lv_obj_t *row[MESHCORE_BOOT_MAX_STEPS], *dot[MESHCORE_BOOT_MAX_STEPS];
    lv_obj_t *name[MESHCORE_BOOT_MAX_STEPS], *detail[MESHCORE_BOOT_MAX_STEPS];
    meshcore_boot_state_t state[MESHCORE_BOOT_MAX_STEPS];
    unsigned int steps;
    bool compact;
    bool farewell; /* 0.9.42: the closing screen (ring full, no steps) */
} boot_t;

static boot_t *state(lv_obj_t *boot) { return boot != NULL ? lv_obj_get_user_data(boot) : NULL; }

static void deleted(lv_event_t *e)
{
    lv_obj_t *root = lv_event_get_current_target(e);
    boot_t *b = state(root);
    lv_obj_set_user_data(root, NULL);
    lv_free(b);
}

static void plain(lv_obj_t *o)
{
    meshcore_ui_surface(o);
    lv_obj_set_clickable(o, false); /* meshcore_ui_surface: not scrollable */
}

static lv_obj_t *text(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t colour)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, value != NULL ? value : "");
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    return l;
}

/* Small text never under 15 px on the Tab5 (294 ppi). */
static const lv_font_t *small_font(bool compact)
{
    return compact ? meshcore_typography_micro() : meshcore_typography_terminal();
}

/* 0.9.42: the share of steps finished (done or gone on without), 0..1000. */
static unsigned int progress(const boot_t *b)
{
    if (b == NULL)
        return 0;
    if (b->farewell)
        return 1000;
    if (b->steps == 0)
        return 0;
    unsigned int done = 0;
    for (unsigned int i = 0; i < b->steps; ++i)
        if (b->state[i] == MESHCORE_BOOT_DONE || b->state[i] == MESHCORE_BOOT_WARNING)
            ++done;
    return done * 1000U / b->steps;
}

/* The CORE5 diamond with its glowing centre, as in the status bar, bigger,
 * inside a ring that fills as the steps finish (0.9.42): the start runs in
 * the drawing task, so a timed effect could not run; this one moves with
 * each step, at no cost (drawn with the step's line). */
static void draw_mark(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    boot_t *b = lv_event_get_user_data(e);
    if (layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int32_t cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2, outer = lv_area_get_width(&a) / 2 - 3;
    int32_t r = outer - (b != NULL && b->compact ? 9 : 20);
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.center.x = cx;
    ring.center.y = cy;
    ring.radius = (uint16_t)outer;
    ring.width = b != NULL && b->compact ? 2 : 4;
    ring.rounded = 1;
    ring.color = lv_color_hex(0x3A2A55);
    ring.start_angle = 0;
    ring.end_angle = 360;
    lv_draw_arc(layer, &ring);
    unsigned int p = progress(b);
    if (p > 0) {
        ring.color = lv_color_hex(MARK);
        ring.start_angle = 270;
        ring.end_angle = 270 + 360 * p / 1000;
        lv_draw_arc(layer, &ring);
    }
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = lv_color_hex(MARK);
    l.width = r > 30 ? 5 : 3;
    l.round_start = 1;
    l.round_end = 1;
    const lv_point_precise_t corners[5] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}, {cx, cy - r}};
    for (int i = 0; i < 4; ++i) {
        l.p1 = corners[i];
        l.p2 = corners[i + 1];
        lv_draw_line(layer, &l);
    }
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.radius = LV_RADIUS_CIRCLE;
    dot.bg_color = lv_color_hex(0xAD79FF);
    dot.shadow_color = lv_color_hex(0x8933FF);
    dot.shadow_width = r / 2;
    dot.shadow_opa = 90;
    int32_t d = r / 5;
    lv_area_t c = {cx - d, cy - d, cx + d, cy + d};
    lv_draw_rect(layer, &dot, &c);
}

lv_obj_t *meshcore_boot_screen_create(lv_obj_t *parent, bool compact, const char *version)
{
    if (parent == NULL)
        return NULL;
    boot_t *b = lv_zalloc(sizeof(*b));
    if (b == NULL)
        return NULL;
    b->compact = compact;
    lv_obj_t *root = lv_obj_create(parent);
    if (root == NULL || lv_obj_add_event_cb(root, deleted, LV_EVENT_DELETE, b) == NULL) {
        if (root != NULL)
            lv_obj_delete(root);
        lv_free(b);
        return NULL;
    }
    lv_obj_set_user_data(root, b);
    meshcore_ui_surface(root);
    lv_obj_set_clickable(root, true); /* the screens below wait for it to go */
    lv_obj_set_size(root, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(root, lv_color_hex(BACKGROUND), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    /* Landscape: the mark on the left half, the steps on the right.
     * Compact (320 x 480): one column, the mark above the steps. */
    lv_obj_set_flex_flow(root, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(root, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(root, compact ? 14 : 90, 0);
    lv_obj_set_style_pad_all(root, compact ? 12 : 40, 0);

    lv_obj_t *brand = lv_obj_create(root), *word = NULL, *sub = NULL;
    bool ok = brand != NULL;
    if (ok) {
        plain(brand);
        lv_obj_set_size(brand, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(brand, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(brand, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(brand, compact ? 6 : 14, 0);
    }
    ok = ok && (b->mark = lv_obj_create(brand)) != NULL;
    if (ok) {
        plain(b->mark);
        lv_obj_set_size(b->mark, compact ? 76 : 176, compact ? 76 : 176);
        lv_obj_add_event_cb(b->mark, draw_mark, LV_EVENT_DRAW_MAIN, b);
    }
    ok = ok && (word = text(brand, "CORE5", meshcore_typography_hero(compact), TEXT)) != NULL;
    if (ok)
        lv_obj_set_style_text_letter_space(word, compact ? 4 : 10, 0);
    ok = ok && (sub = text(brand, "MESHCORE • TAB5", small_font(compact), SECONDARY)) != NULL;
    if (ok)
        lv_obj_set_style_text_letter_space(sub, 2, 0);
    char line[MESHCORE_BOOT_TEXT_SIZE];
    snprintf(line, sizeof(line), _("version %s"), version != NULL ? version : "");
    ok = ok && (b->version = text(brand, line, small_font(compact), DETAIL)) != NULL;

    ok = ok && (b->list = lv_obj_create(root)) != NULL;
    if (ok) {
        plain(b->list);
        lv_obj_set_size(b->list, compact ? lv_pct(100) : 640, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(b->list, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(b->list, compact ? 3 : 10, 0);
    }
    if (!ok) {
        lv_obj_delete(root); /* frees b */
        return NULL;
    }
    return root;
}

static void paint(boot_t *b, unsigned int i)
{
    meshcore_boot_state_t s = b->state[i];
    lv_obj_set_style_bg_color(b->dot[i], lv_color_hex(state_colour[s]), 0);
    lv_obj_set_style_text_color(b->name[i], lv_color_hex(s == MESHCORE_BOOT_WAITING ? DETAIL : TEXT), 0);
}

int meshcore_boot_screen_add(lv_obj_t *boot, const char *name)
{
    boot_t *b = state(boot);
    if (b == NULL || name == NULL || b->steps >= MESHCORE_BOOT_MAX_STEPS)
        return -1;
    unsigned int i = b->steps;
    bool c = b->compact;
    lv_obj_t *row = lv_obj_create(b->list);
    if (row == NULL)
        return -1;
    plain(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, c ? 8 : 16, 0);
    lv_obj_t *dot = lv_obj_create(row);
    lv_obj_t *label = dot != NULL ? text(row, name, c ? meshcore_typography_controls() : meshcore_typography_body(),
                                         DETAIL)
                                  : NULL;
    lv_obj_t *detail = label != NULL ? text(row, "", small_font(c), DETAIL)
                                     : NULL;
    if (detail == NULL) {
        lv_obj_delete(row);
        return -1;
    }
    plain(dot);
    lv_obj_set_size(dot, c ? 10 : 16, c ? 10 : 16);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    /* The detail takes what is left of the line, cut with "…" when too long. */
    lv_obj_set_flex_grow(detail, 1);
    lv_label_set_long_mode(detail, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(detail, lv_font_get_line_height(small_font(c))); /* one line: rows stay even */
    lv_obj_set_style_text_align(detail, LV_TEXT_ALIGN_RIGHT, 0);
    b->row[i] = row;
    b->dot[i] = dot;
    b->name[i] = label;
    b->detail[i] = detail;
    b->state[i] = MESHCORE_BOOT_WAITING;
    b->steps = i + 1U;
    paint(b, i);
    return (int)i;
}

bool meshcore_boot_screen_set(lv_obj_t *boot, int step, meshcore_boot_state_t s, const char *detail)
{
    boot_t *b = state(boot);
    if (b == NULL || step < 0 || (unsigned int)step >= b->steps || (unsigned int)s >= MESHCORE_BOOT_STATE_COUNT)
        return false;
    unsigned int i = (unsigned int)step;
    const char *value = detail != NULL ? detail : "";
    if (strcmp(lv_label_get_text(b->detail[i]), value) != 0)
        lv_label_set_text(b->detail[i], value);
    if (b->state[i] != s) {
        b->state[i] = s;
        paint(b, i);
        lv_obj_invalidate(b->mark); /* 0.9.42: its ring follows the steps */
    }
    return true;
}

bool meshcore_boot_screen_snapshot(lv_obj_t *boot, meshcore_boot_screen_snapshot_t *out)
{
    boot_t *b = state(boot);
    if (b == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->steps = b->steps;
    out->mark = b->mark;
    out->list = b->list;
    snprintf(out->version, sizeof(out->version), "%s", lv_label_get_text(b->version));
    for (unsigned int i = 0; i < b->steps; ++i) {
        out->state[i] = b->state[i];
        out->row[i] = b->row[i];
        snprintf(out->name[i], sizeof(out->name[i]), "%s", lv_label_get_text(b->name[i]));
        snprintf(out->detail[i], sizeof(out->detail[i]), "%s", lv_label_get_text(b->detail[i]));
    }
    return true;
}

/* 0.9.42: the closing screen: the mark, its ring full, and a line. */
lv_obj_t *meshcore_boot_screen_farewell(lv_obj_t *parent, bool compact, const char *line)
{
    lv_obj_t *root = meshcore_boot_screen_create(parent, compact, "");
    boot_t *b = state(root);
    if (b == NULL)
        return root;
    b->farewell = true;
    lv_obj_set_hidden(b->list, true);
    lv_label_set_text(b->version, line != NULL ? line : "");
    lv_obj_set_style_text_color(b->version, lv_color_hex(SECONDARY), 0);
    return root;
}

unsigned int meshcore_boot_screen_progress(lv_obj_t *boot) { return progress(state(boot)); }
