#include "meshcore_memory_view.h"
#include "app/meshcore_i18n.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

#define TICK_MS 500U      /* looks for the view shown, a card pulled out or put back */
#define REFRESH_MS 10000U /* reads the memories again */
#define TRACK_COLOUR 0x251D33
#define RAM_COLOUR 0xC99AFF
#define PSRAM_COLOUR 0x7B4FD0
#define PSRAM_TEXT 0xA982F5 /* the ring colour, lighter for small text */
#define FLASH_COLOUR 0x7CF0C0
#define CARD_COLOUR 0xC99AFF
#define LOW_COLOUR 0xFF8FB5 /* less than LOW_PCT free */
#define LOW_PCT 15U
#define MAX_RINGS 3

typedef struct {
    lv_obj_t *section, *device, *card, *device_mid, *card_mid;
    lv_obj_t *ram, *psram, *flash, *card_line;
    lv_timer_t *timer;
    uint32_t read_at; /* lv_tick of the last reading */
    unsigned int generation; /* of the card, at the last reading */
    bool shown;              /* at the last tick: read again when it comes into view */
    meshcore_device_memory_t mem;
    uint32_t drawn; /* what the rings show (shares, colours): redrawn only when it changes (0.9.16) */
    bool compact;
} view_t;

static view_t *state(lv_obj_t *view) { return view != NULL ? lv_obj_get_user_data(view) : NULL; }

static unsigned int free_pct(const meshcore_space_t *s)
{
    if (s->total == 0)
        return 0;
    uint64_t f = s->free > s->total ? s->total : s->free;
    return (unsigned int)(f * 100U / s->total);
}

void meshcore_memory_view_size(uint64_t bytes, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    const uint64_t mib = 1024U * 1024U, gib = mib * 1024U;
    if (bytes < mib) {
        snprintf(out, size, _("%u KB"), (unsigned int)(bytes / 1024U));
    } else if (bytes < gib) {
        uint64_t tenths = bytes * 10U / mib;
        snprintf(out, size, _("%u%c%u MB"), (unsigned int)(tenths / 10U), meshcore_i18n_decimal(),
                 (unsigned int)(tenths % 10U));
    } else {
        uint64_t tenths = bytes * 10U / gib;
        snprintf(out, size, _("%u%c%u GB"), (unsigned int)(tenths / 10U), meshcore_i18n_decimal(),
                 (unsigned int)(tenths % 10U));
    }
}

static uint32_t ring_colour(const meshcore_space_t *s, uint32_t colour)
{
    return free_pct(s) < LOW_PCT ? LOW_COLOUR : colour;
}

/* One ring: the track all round, the free share in colour from the top,
 * clockwise. */
static void ring(lv_layer_t *layer, lv_point_t centre, int32_t radius, int32_t width, const meshcore_space_t *s,
                 uint32_t colour)
{
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center = centre;
    d.radius = (uint16_t)radius;
    d.width = width;
    d.start_angle = 0;
    d.end_angle = 360;
    d.color = lv_color_hex(TRACK_COLOUR);
    lv_draw_arc(layer, &d);
    unsigned int pct = free_pct(s);
    if (pct == 0)
        return;
    d.start_angle = 270;
    d.end_angle = 270 + (pct >= 100U ? 359 : pct * 360U / 100U);
    d.color = lv_color_hex(ring_colour(s, colour));
    d.rounded = 1;
    lv_draw_arc(layer, &d);
}

static void rings_of(const view_t *v, bool device, const meshcore_space_t *spaces[MAX_RINGS],
                     uint32_t colours[MAX_RINGS], unsigned int *count)
{
    *count = 0;
    if (!device) {
        spaces[0] = &v->mem.card;
        colours[0] = CARD_COLOUR;
        *count = 1;
        return;
    }
    spaces[0] = &v->mem.ram;
    colours[0] = RAM_COLOUR;
    spaces[1] = &v->mem.psram;
    colours[1] = PSRAM_COLOUR;
    *count = 2;
    if (v->mem.flash.total != 0) {
        spaces[2] = &v->mem.flash;
        colours[2] = FLASH_COLOUR;
        *count = 3;
    }
}

static void draw_rings(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    view_t *v = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (v == NULL || layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_content_coords(obj, &a);
    int32_t side = LV_MIN(lv_area_get_width(&a), lv_area_get_height(&a));
    int32_t width = v->compact ? 6 : 10, gap = v->compact ? 3 : 4;
    if (side < 4 * width)
        return;
    lv_point_t centre = {a.x1 + lv_area_get_width(&a) / 2, a.y1 + lv_area_get_height(&a) / 2};
    const meshcore_space_t *spaces[MAX_RINGS];
    uint32_t colours[MAX_RINGS];
    unsigned int count = 0;
    rings_of(v, obj == v->device, spaces, colours, &count);
    for (unsigned int i = 0; i < count; ++i) {
        int32_t radius = side / 2 - (int32_t)i * (width + gap);
        if (radius <= width)
            break;
        ring(layer, centre, radius, width, spaces[i], colours[i]);
    }
}

static void middle(lv_obj_t *label, const meshcore_space_t *s)
{
    char text[32];
    if (s->total == 0)
        snprintf(text, sizeof(text), "—");
    else
        snprintf(text, sizeof(text), _("%u %%\nfree"), free_pct(s));
    meshcore_form_set(label, text);
}

static void space_line(lv_obj_t *label, const char *format, const meshcore_space_t *s, const char *none)
{
    char line[MESHCORE_MEMORY_VIEW_LINE], f[24], t[24];
    if (s->total == 0) {
        meshcore_form_set(label, none);
        return;
    }
    meshcore_memory_view_size(s->free, f, sizeof(f));
    meshcore_memory_view_size(s->total, t, sizeof(t));
    snprintf(line, sizeof(line), format, f, t);
    meshcore_form_set(label, line);
}

void meshcore_memory_view_refresh(lv_obj_t *view)
{
    view_t *v = state(view);
    if (v == NULL)
        return;
    meshcore_device_memory(&v->mem);
    v->read_at = lv_tick_get();
    v->generation = meshcore_device_card_generation();
    char line[MESHCORE_MEMORY_VIEW_LINE], f[24], t[24], low[24];
    if (v->mem.ram.total == 0) {
        meshcore_form_set(v->ram, _("Internal RAM: not measured"));
    } else {
        meshcore_memory_view_size(v->mem.ram.free, f, sizeof(f));
        meshcore_memory_view_size(v->mem.ram.total, t, sizeof(t));
        if (v->mem.ram_lowest != 0) {
            meshcore_memory_view_size(v->mem.ram_lowest, low, sizeof(low));
            snprintf(line, sizeof(line), _("Internal RAM: %s free of %s (least %s)"), f, t, low);
        } else {
            snprintf(line, sizeof(line), _("Internal RAM: %s free of %s"), f, t);
        }
        meshcore_form_set(v->ram, line);
    }
    space_line(v->psram, _("PSRAM: %s free of %s"), &v->mem.psram, _("PSRAM: not measured here"));
    space_line(v->flash, _("Internal storage: %s free of %s"), &v->mem.flash,
               _("Internal storage: unused (it serves when the Tab5 starts without a microSD)"));
    space_line(v->card_line, _("%s free of %s"), &v->mem.card, _("No microSD"));
    lv_obj_set_style_text_color(v->ram, lv_color_hex(ring_colour(&v->mem.ram, RAM_COLOUR)), 0);
    lv_obj_set_style_text_color(v->psram,
                                lv_color_hex(v->mem.psram.total ? ring_colour(&v->mem.psram, PSRAM_TEXT) : 0x81758E), 0);
    lv_obj_set_style_text_color(v->flash, lv_color_hex(v->mem.flash.total ? ring_colour(&v->mem.flash, FLASH_COLOUR) : 0x81758E), 0);
    lv_obj_set_style_text_color(v->card_line,
                                lv_color_hex(v->mem.card.total ? ring_colour(&v->mem.card, CARD_COLOUR) : 0x81758E), 0);
    middle(v->device_mid, &v->mem.ram);
    middle(v->card_mid, &v->mem.card);
    /* Fewer redraws: the free share moves by a few bytes all the time, the
     * rings only when a percentage does (each redraw is a transfer to the
     * screen, 0.9.15 log). */
    const meshcore_space_t *spaces[4] = {&v->mem.ram, &v->mem.psram, &v->mem.flash, &v->mem.card};
    uint32_t drawn = 2166136261U;
    for (unsigned int i = 0; i < 4; ++i) {
        uint32_t key = free_pct(spaces[i]) | (spaces[i]->total != 0 ? 0x100U : 0U);
        drawn = (drawn ^ key) * 16777619U;
    }
    if (drawn != v->drawn) {
        v->drawn = drawn;
        lv_obj_invalidate(v->device);
        lv_obj_invalidate(v->card);
    }
}

static void tick(lv_timer_t *timer)
{
    lv_obj_t *view = lv_timer_get_user_data(timer);
    view_t *v = state(view);
    if (v == NULL)
        return;
    bool was_shown = v->shown;
    v->shown = lv_obj_is_visible(view);
    if (v->shown && (!was_shown || lv_tick_elaps(v->read_at) >= REFRESH_MS ||
                     v->generation != meshcore_device_card_generation()))
        meshcore_memory_view_refresh(view);
}

static void view_deleted(lv_event_t *e)
{
    lv_obj_t *view = lv_event_get_current_target(e);
    view_t *v = state(view);
    if (v == NULL)
        return;
    if (v->timer != NULL)
        lv_timer_delete(v->timer);
    lv_obj_set_user_data(view, NULL);
    lv_free(v);
}

/* A gauge: the drawing (its middle text inside), the title and lines beside
 * it (under it when compact). */
static lv_obj_t *gauge(view_t *v, lv_obj_t *parent, const char *title, lv_obj_t **drawing, lv_obj_t **mid)
{
    bool c = v->compact;
    lv_obj_t *box = lv_obj_create(parent);
    if (box == NULL)
        return NULL;
    meshcore_ui_surface(box);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(box, c ? 6 : 12, 0);
    lv_obj_set_style_pad_column(box, c ? 8 : 16, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x0C0816), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_size(box, c ? lv_pct(100) : LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    if (!c)
        lv_obj_set_flex_grow(box, 1);
    *drawing = lv_obj_create(box);
    *mid = *drawing ? meshcore_form_text(*drawing, "", true, 0xF0E8FF, false, c) : NULL;
    lv_obj_t *col = *mid ? lv_obj_create(box) : NULL;
    lv_obj_t *head = col ? meshcore_form_text(col, title, false, 0xF4EEFF, false, c) : NULL;
    if (head == NULL || lv_obj_add_event_cb(*drawing, draw_rings, LV_EVENT_DRAW_MAIN_END, v) == NULL)
        return NULL;
    meshcore_ui_surface(*drawing);
    lv_obj_set_clickable(*drawing, false);
    lv_obj_set_size(*drawing, c ? 84 : 132, c ? 84 : 132);
    lv_obj_set_style_text_align(*mid, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(*mid);
    meshcore_ui_surface(col);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, c ? 2 : 6, 0);
    lv_obj_set_height(col, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_style_text_letter_space(head, 2, 0);
    return col;
}

lv_obj_t *meshcore_memory_view_create(lv_obj_t *column, bool compact)
{
    lv_obj_t *sec = meshcore_form_section(column, _("Memory"), compact);
    view_t *v = sec != NULL ? lv_zalloc(sizeof(*v)) : NULL;
    if (v == NULL) {
        if (sec != NULL)
            lv_obj_delete(sec);
        return NULL;
    }
    lv_obj_set_user_data(sec, v);
    if (lv_obj_add_event_cb(sec, view_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(sec, NULL);
        lv_free(v);
        lv_obj_delete(sec);
        return NULL;
    }
    v->section = sec;
    v->compact = compact;
    lv_obj_t *row = lv_obj_create(sec);
    lv_obj_t *dev = row ? gauge(v, row, "TAB5", &v->device, &v->device_mid) : NULL;
    lv_obj_t *card = dev ? gauge(v, row, "MICROSD", &v->card, &v->card_mid) : NULL;
    v->ram = card ? meshcore_form_text(dev, "", true, RAM_COLOUR, true, compact) : NULL;
    v->psram = v->ram ? meshcore_form_text(dev, "", true, PSRAM_TEXT, true, compact) : NULL;
    v->flash = v->psram ? meshcore_form_text(dev, "", true, FLASH_COLOUR, true, compact) : NULL;
    v->card_line = v->flash ? meshcore_form_text(card, "", true, CARD_COLOUR, true, compact) : NULL;
    v->timer = v->card_line ? lv_timer_create(tick, TICK_MS, sec) : NULL;
    if (v->timer == NULL) {
        lv_obj_delete(sec); /* view_deleted frees the state */
        return NULL;
    }
    meshcore_ui_surface(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 12, 0);
    lv_obj_set_style_pad_row(row, 6, 0);
    meshcore_memory_view_refresh(sec);
    return sec;
}

bool meshcore_memory_view_snapshot(lv_obj_t *view, meshcore_memory_view_snapshot_t *out)
{
    view_t *v = state(view);
    if (v == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->device = v->device;
    out->card = v->card;
    out->device_rings = v->mem.flash.total != 0 ? 3U : 2U;
    out->ram_free_pct = free_pct(&v->mem.ram);
    out->card_free_pct = free_pct(&v->mem.card);
    out->card_present = v->mem.card.total != 0;
    snprintf(out->ram, sizeof(out->ram), "%s", lv_label_get_text(v->ram));
    snprintf(out->psram, sizeof(out->psram), "%s", lv_label_get_text(v->psram));
    snprintf(out->flash, sizeof(out->flash), "%s", lv_label_get_text(v->flash));
    snprintf(out->card_line, sizeof(out->card_line), "%s", lv_label_get_text(v->card_line));
    return true;
}
