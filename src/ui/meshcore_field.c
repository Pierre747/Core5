#include "meshcore_field.h"
#include "app/meshcore_attr.h"
#include "meshcore_clipboard.h"
#include "meshcore_ui_common.h"
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    lv_obj_t *ta, *eye, *paste;
    bool sensitive;
    uint32_t anchor; /* Shift selection anchor, NONE when unset */
    int32_t pad;     /* right padding of the field before the icons */
    int32_t size;    /* icon target */
} field_t;

#define NONE UINT32_MAX
#define GAP 2
#define MARGIN 4

static field_t fields[MESHCORE_FIELD_MAX] MESHCORE_PSRAM_BSS;
static bool replacing; /* our own deletions pass through the INSERT event */

/* ---- UTF-8, by character index ----------------------------------------- */

static uint32_t length_of(const char *text)
{
    uint32_t n = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p != '\0'; ++p)
        if ((*p & 0xC0) != 0x80)
            ++n;
    return n;
}

static size_t byte_of(const char *text, uint32_t index)
{
    size_t i = 0;
    uint32_t n = 0;
    for (; text[i] != '\0'; ++i)
        if (((unsigned char)text[i] & 0xC0) != 0x80 && n++ == index)
            return i;
    return i;
}

static void wipe(char *buffer, size_t size)
{
    volatile char *p = buffer;
    while (size-- > 0)
        *p++ = 0;
}

/* ---- Registry ------------------------------------------------------------ */

static field_t *find(lv_obj_t *ta)
{
    if (ta == NULL)
        return NULL;
    for (size_t i = 0; i < MESHCORE_FIELD_MAX; ++i)
        if (fields[i].ta == ta)
            return &fields[i];
    return NULL;
}

static field_t *free_slot(void)
{
    for (size_t i = 0; i < MESHCORE_FIELD_MAX; ++i)
        if (fields[i].ta == NULL)
            return &fields[i];
    return NULL;
}

static field_t *owner_of_icon(lv_obj_t *icon) { return find(icon ? lv_obj_get_parent(icon) : NULL); }

static void field_deleted(lv_event_t *e)
{
    field_t *f = find(lv_event_get_current_target(e));
    if (f != NULL)
        memset(f, 0, sizeof(*f)); /* the icons are its children, deleted with it */
}

/* ---- Selection ------------------------------------------------------------- */

bool meshcore_field_selection(lv_obj_t *ta, uint32_t *start, uint32_t *end)
{
    if (ta == NULL || !lv_obj_check_type(ta, &lv_textarea_class))
        return false;
    lv_obj_t *label = lv_textarea_get_label(ta);
    uint32_t s = lv_label_get_text_selection_start(label), t = lv_label_get_text_selection_end(label);
    if (s == LV_DRAW_LABEL_NO_TXT_SEL || t == LV_DRAW_LABEL_NO_TXT_SEL || s == t)
        return false;
    if (s > t) {
        uint32_t x = s;
        s = t;
        t = x;
    }
    uint32_t n = length_of(lv_textarea_get_text(ta));
    if (s >= n)
        return false;
    if (t > n)
        t = n;
    if (start)
        *start = s;
    if (end)
        *end = t;
    return true;
}

void meshcore_field_select(lv_obj_t *ta, uint32_t start, uint32_t end)
{
    if (ta == NULL || !lv_obj_check_type(ta, &lv_textarea_class))
        return;
    uint32_t n = length_of(lv_textarea_get_text(ta));
    if (start > n)
        start = n;
    if (end > n)
        end = n;
    if (start > end) {
        uint32_t x = start;
        start = end;
        end = x;
    }
    lv_obj_t *label = lv_textarea_get_label(ta);
    if (start == end) {
        lv_textarea_clear_selection(ta);
        return;
    }
    lv_label_set_text_selection_start(label, start);
    lv_label_set_text_selection_end(label, end);
}

/* Removes the selected characters; the cursor ends where they started. */
static bool delete_selection(lv_obj_t *ta)
{
    uint32_t start, end;
    if (!meshcore_field_selection(ta, &start, &end))
        return false;
    bool was = replacing;
    replacing = true;
    lv_textarea_clear_selection(ta);
    lv_textarea_set_cursor_pos(ta, (int32_t)end);
    for (uint32_t i = start; i < end; ++i)
        lv_textarea_delete_char(ta);
    lv_textarea_set_cursor_pos(ta, (int32_t)start);
    replacing = was;
    field_t *f = find(ta);
    if (f != NULL)
        f->anchor = NONE;
    return true;
}

bool meshcore_field_erase_selection(lv_obj_t *ta)
{
    return ta != NULL && lv_obj_check_type(ta, &lv_textarea_class) && !lv_obj_has_state(ta, LV_STATE_DISABLED) &&
           delete_selection(ta);
}

/* Backspace or Delete with a selection: the selection goes, nothing else
 * (LVGL would do nothing at the start of the text, or erase one more). */
static void field_key(lv_event_t *e)
{
    uint32_t key = lv_event_get_key(e);
    if ((key == LV_KEY_BACKSPACE || key == LV_KEY_DEL) &&
        meshcore_field_erase_selection(lv_event_get_current_target(e)))
        lv_event_stop_processing(e);
}

/* Typing, pasting or erasing over a selection replaces it. */
static void field_insert(lv_event_t *e)
{
    if (replacing)
        return;
    lv_obj_t *ta = lv_event_get_current_target(e);
    const char *text = lv_event_get_param(e);
    if (text == NULL || text[0] == '\0' || !meshcore_field_selection(ta, NULL, NULL))
        return;
    bool erase = (text[0] == LV_KEY_DEL || text[0] == LV_KEY_BACKSPACE) && text[1] == '\0';
    delete_selection(ta);
    if (erase)
        lv_textarea_set_insert_replace(ta, ""); /* the selection was the thing to erase */
}

/* ---- Masking ---------------------------------------------------------------- */

static void set_masked(field_t *f, bool masked)
{
    lv_obj_t *ta = f->ta;
    if (lv_textarea_get_password_mode(ta) == masked)
        return;
    uint32_t cursor = lv_textarea_get_cursor_pos(ta), start = 0, end = 0;
    bool selected = meshcore_field_selection(ta, &start, &end);
    lv_textarea_set_password_mode(ta, masked);
    lv_textarea_set_cursor_pos(ta, (int32_t)cursor);
    if (selected)
        meshcore_field_select(ta, start, end);
    if (f->eye != NULL)
        lv_obj_invalidate(f->eye);
}

void meshcore_field_set_revealed(lv_obj_t *ta, bool revealed)
{
    field_t *f = find(ta);
    if (f != NULL && f->sensitive)
        set_masked(f, !revealed);
}

bool meshcore_field_revealed(lv_obj_t *ta)
{
    field_t *f = find(ta);
    return f != NULL && f->sensitive && !lv_textarea_get_password_mode(ta);
}

void meshcore_field_mask(lv_obj_t *ta)
{
    field_t *f = find(ta);
    if (f == NULL)
        return;
    if (f->sensitive)
        set_masked(f, true);
    lv_textarea_clear_selection(ta);
    f->anchor = NONE;
}

bool meshcore_field_is_sensitive(lv_obj_t *ta)
{
    field_t *f = find(ta);
    return f != NULL && f->sensitive;
}

/* ---- Icons ---------------------------------------------------------------- */

static uint32_t icon_color(lv_obj_t *icon)
{
    return lv_obj_has_state(icon, LV_STATE_PRESSED) ? 0xF0E8FF : 0xC4A1FF;
}

static void stroke_arc(lv_layer_t *layer, int32_t x, int32_t y, int32_t r, int32_t from, int32_t to, uint32_t color,
                       int32_t width)
{
    lv_draw_arc_dsc_t a;
    lv_draw_arc_dsc_init(&a);
    a.center.x = x;
    a.center.y = y;
    a.radius = (uint16_t)r;
    a.start_angle = from;
    a.end_angle = to;
    a.width = width;
    a.rounded = 1;
    a.color = lv_color_hex(color);
    lv_draw_arc(layer, &a);
}

static void stroke_line(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t width)
{
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.p1.x = x1;
    l.p1.y = y1;
    l.p2.x = x2;
    l.p2.y = y2;
    l.width = width;
    l.round_start = l.round_end = 1;
    l.color = lv_color_hex(color);
    lv_draw_line(layer, &l);
}

static void draw_eye(lv_event_t *e)
{
    lv_obj_t *icon = lv_event_get_current_target(e);
    field_t *f = owner_of_icon(icon);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (f == NULL || layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_coords(icon, &a);
    int32_t cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2;
    bool big = lv_area_get_width(&a) >= 32; /* 36 px target, 26 px compact */
    uint32_t c = icon_color(icon);
    /* Almond (two arcs meeting 11 or 7 px each side of the centre), pupil,
     * and a slash while masked. */
    int32_t r = big ? 13 : 8, d = big ? 7 : 4, from = big ? 212 : 210;
    stroke_arc(layer, cx, cy + d, r, from, 540 - from, c, 2);
    stroke_arc(layer, cx, cy - d, r, from - 180, 360 - from, c, 2);
    stroke_arc(layer, cx, cy, big ? 3 : 2, 0, 360, c, big ? 3 : 2);
    if (lv_textarea_get_password_mode(f->ta))
        stroke_line(layer, cx - (big ? 10 : 7), cy + (big ? 8 : 6), cx + (big ? 10 : 7), cy - (big ? 8 : 6), c, 2);
}

static void draw_paste(lv_event_t *e)
{
    lv_obj_t *icon = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_coords(icon, &a);
    int32_t cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2;
    bool big = lv_area_get_width(&a) >= 32;
    uint32_t c = icon_color(icon);
    int32_t w = big ? 7 : 5, top = big ? 8 : 6, bottom = big ? 10 : 7;
    /* Clipboard: outlined board, clip on top, two lines of text. */
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_opa = LV_OPA_TRANSP;
    r.border_width = 2;
    r.border_color = lv_color_hex(c);
    r.radius = 2;
    lv_area_t board = {cx - w, cy - top, cx + w, cy + bottom};
    lv_draw_rect(layer, &r, &board);
    /* The clip: an outlined tab across the top edge, cutting it. */
    lv_draw_rect_dsc_t clip;
    lv_draw_rect_dsc_init(&clip);
    clip.bg_color = lv_color_hex(0x0E0A18);
    clip.bg_opa = LV_OPA_COVER;
    clip.border_width = 2;
    clip.border_color = lv_color_hex(c);
    clip.radius = 2;
    lv_area_t peg = {cx - w + 3, cy - top - 3, cx + w - 3, cy - top + 2};
    lv_draw_rect(layer, &clip, &peg);
    /* Lines of text, the last one shorter. */
    int32_t line = big ? 2 : 1, step = big ? 4 : 3, x1 = cx - w + 3, x2 = cx + w - 3;
    stroke_line(layer, x1, cy, x2, cy, c, line);
    stroke_line(layer, x1, cy + step, x2, cy + step, c, line);
    if (big)
        stroke_line(layer, x1, cy + 2 * step, cx, cy + 2 * step, c, line);
}

static void place_icons(field_t *f)
{
    int32_t count = (f->eye != NULL) + (f->paste != NULL && !lv_obj_is_hidden(f->paste));
    int32_t pad = f->pad + (count > 0 ? count * (f->size + GAP) + MARGIN : 0);
    lv_obj_set_style_pad_right(f->ta, pad, 0);
    int32_t border = lv_obj_get_style_border_width(f->ta, 0);
    int32_t x = pad - border - MARGIN;
    if (f->eye != NULL) {
        lv_obj_align(f->eye, LV_ALIGN_RIGHT_MID, x, 0);
        x -= f->size + GAP;
    }
    if (f->paste != NULL)
        lv_obj_align(f->paste, LV_ALIGN_RIGHT_MID, x, 0);
}

static void refresh_paste(field_t *f)
{
    if (f->paste == NULL)
        return;
    bool shown = !lv_obj_has_state(f->ta, LV_STATE_DISABLED) && meshcore_clipboard_has_text();
    if (lv_obj_is_hidden(f->paste) == !shown)
        return;
    lv_obj_set_hidden(f->paste, !shown);
    place_icons(f);
}

static void icon_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    /* The field must not take the press: no cursor jump, no selection drag. */
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING || code == LV_EVENT_RELEASED ||
        code == LV_EVENT_CLICKED || code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED ||
        code == LV_EVENT_LONG_PRESSED_REPEAT || code == LV_EVENT_PRESS_LOST || code == LV_EVENT_SINGLE_CLICKED)
        lv_event_stop_bubbling(e);
    if (code != LV_EVENT_CLICKED)
        return;
    lv_obj_t *icon = lv_event_get_current_target(e);
    field_t *f = owner_of_icon(icon);
    if (f == NULL)
        return;
    if (icon == f->eye)
        set_masked(f, !lv_textarea_get_password_mode(f->ta));
    else if (icon == f->paste)
        meshcore_field_command(f->ta, MESHCORE_FIELD_PASTE, false);
}

static lv_obj_t *icon(field_t *f, lv_event_cb_t draw)
{
    lv_obj_t *b = lv_obj_create(f->ta);
    if (b == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_floating(b, true);
    lv_obj_set_clickable(b, true);
    lv_obj_set_size(b, f->size, f->size);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2A1C44), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_ext_click_area(b, 4);
    if (lv_obj_add_event_cb(b, draw, LV_EVENT_DRAW_MAIN_END, NULL) == NULL ||
        lv_obj_add_event_cb(b, icon_event, LV_EVENT_ALL, NULL) == NULL) {
        lv_obj_delete(b);
        return NULL;
    }
    return b;
}

static void field_event(lv_event_t *e)
{
    field_t *f = find(lv_event_get_current_target(e));
    if (f == NULL)
        return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_FOCUSED || code == LV_EVENT_PRESSED || code == LV_EVENT_STATE_CHANGED)
        refresh_paste(f);
}

bool meshcore_field_setup(lv_obj_t *ta, bool sensitive)
{
    if (ta == NULL || !lv_obj_check_type(ta, &lv_textarea_class))
        return false;
    field_t *f = find(ta);
    if (f == NULL) {
        f = free_slot();
        if (f == NULL) {
            LV_LOG_WARN("Too many fields: no icons");
        } else {
            memset(f, 0, sizeof(*f));
            f->ta = ta;
            f->anchor = NONE;
            f->size = meshcore_ui_compact(ta) ? 26 : 36;
            f->pad = lv_obj_get_style_pad_right(ta, 0);
            if (lv_obj_add_event_cb(ta, field_deleted, LV_EVENT_DELETE, NULL) == NULL ||
                lv_obj_add_event_cb(ta, field_event, LV_EVENT_ALL, NULL) == NULL) {
                memset(f, 0, sizeof(*f));
                return false;
            }
            f->paste = icon(f, draw_paste);
            if (f->paste != NULL)
                lv_obj_set_hidden(f->paste, true);
        }
    }
    if (lv_obj_add_event_cb(ta, field_insert, LV_EVENT_INSERT, NULL) == NULL ||
        lv_obj_add_event_cb(ta, field_key, (lv_event_code_t)(LV_EVENT_KEY | LV_EVENT_PREPROCESS), NULL) == NULL)
        return false;
    lv_textarea_set_text_selection(ta, true);
    /* The selection is drawn by the field's label: CORE5 violet. */
    lv_obj_t *label = lv_textarea_get_label(ta);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x5B31A8), LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(label, LV_OPA_COVER, LV_PART_SELECTED);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_SELECTED);
    meshcore_field_set_sensitive(ta, sensitive);
    if (f != NULL)
        refresh_paste(f);
    return true;
}

void meshcore_field_set_sensitive(lv_obj_t *ta, bool sensitive)
{
    field_t *f = find(ta);
    if (f == NULL) {
        if (ta != NULL)
            lv_textarea_set_password_mode(ta, sensitive);
        return;
    }
    if (f->sensitive == sensitive && (f->eye != NULL) == sensitive) {
        if (sensitive)
            set_masked(f, true);
        return;
    }
    f->sensitive = sensitive;
    if (sensitive && f->eye == NULL)
        f->eye = icon(f, draw_eye);
    else if (!sensitive && f->eye != NULL) {
        lv_obj_delete(f->eye);
        f->eye = NULL;
    }
    set_masked(f, sensitive);
    place_icons(f);
}

lv_obj_t *meshcore_field_focused(void)
{
    lv_group_t *g = lv_group_get_default();
    lv_obj_t *obj = g ? lv_group_get_focused(g) : NULL;
    return obj != NULL && lv_obj_check_type(obj, &lv_textarea_class) && !lv_obj_has_state(obj, LV_STATE_DISABLED) &&
                   lv_obj_is_visible(obj)
               ? obj
               : NULL;
}

void meshcore_field_clipboard_changed(void)
{
    for (size_t i = 0; i < MESHCORE_FIELD_MAX; ++i)
        if (fields[i].ta != NULL)
            refresh_paste(&fields[i]);
}

lv_obj_t *meshcore_field_eye(lv_obj_t *ta)
{
    field_t *f = find(ta);
    return f ? f->eye : NULL;
}

lv_obj_t *meshcore_field_paste_button(lv_obj_t *ta)
{
    field_t *f = find(ta);
    return f ? f->paste : NULL;
}

/* ---- Commands -------------------------------------------------------------- */

/* Clipboard text made fit for a one-line field: line breaks and tabs out
 * (a space between words of an ordinary field), outer spaces trimmed. */
static void clean(char *text, bool sensitive)
{
    size_t w = 0;
    for (size_t r = 0; text[r] != '\0'; ++r) {
        char c = text[r];
        if (c == '\r' || c == '\n' || c == '\t' || (unsigned char)c < 0x20)
            c = sensitive ? '\0' : ' ';
        if (c != '\0')
            text[w++] = c;
    }
    text[w] = '\0';
    size_t start = 0;
    while (text[start] == ' ')
        ++start;
    while (w > start && text[w - 1] == ' ')
        --w;
    memmove(text, text + start, w - start);
    wipe(text + (w - start), (size_t)(w + 1 - (w - start)));
}

static bool copy_selection(lv_obj_t *ta, bool cut)
{
    field_t *f = find(ta);
    /* A key or a password never goes to the clipboard. */
    if ((f != NULL && f->sensitive) || lv_textarea_get_password_mode(ta))
        return false;
    uint32_t start, end;
    if (!meshcore_field_selection(ta, &start, &end))
        return false;
    const char *text = lv_textarea_get_text(ta);
    size_t from = byte_of(text, start), to = byte_of(text, end);
    char piece[MESHCORE_CLIPBOARD_MAX];
    if (to <= from || to - from >= sizeof(piece))
        return false;
    memcpy(piece, text + from, to - from);
    piece[to - from] = '\0';
    bool done = meshcore_clipboard_set(piece);
    wipe(piece, sizeof(piece));
    if (done && cut)
        delete_selection(ta);
    meshcore_field_clipboard_changed();
    return done;
}

static bool paste(lv_obj_t *ta)
{
    if (lv_obj_has_state(ta, LV_STATE_DISABLED))
        return false;
    field_t *f = find(ta);
    char text[MESHCORE_CLIPBOARD_MAX];
    if (meshcore_clipboard_get(text, sizeof(text)) == 0) {
        wipe(text, sizeof(text));
        return false;
    }
    clean(text, (f != NULL && f->sensitive) || lv_textarea_get_password_mode(ta));
    bool done = text[0] != '\0';
    if (done) {
        delete_selection(ta);
        lv_textarea_add_text(ta, text); /* through the field's own filters */
    }
    wipe(text, sizeof(text));
    if (f != NULL)
        f->anchor = NONE;
    return done;
}

static bool move(lv_obj_t *ta, meshcore_field_command_t command, bool extend)
{
    field_t *f = find(ta);
    uint32_t n = length_of(lv_textarea_get_text(ta)), cursor = lv_textarea_get_cursor_pos(ta);
    uint32_t start = 0, end = 0;
    bool selected = meshcore_field_selection(ta, &start, &end);
    uint32_t to = command == MESHCORE_FIELD_LEFT    ? (cursor > 0 ? cursor - 1 : 0)
                  : command == MESHCORE_FIELD_RIGHT ? (cursor < n ? cursor + 1 : n)
                  : command == MESHCORE_FIELD_HOME  ? 0
                                                    : n;
    if (extend) {
        uint32_t anchor = f != NULL && f->anchor != NONE && selected ? f->anchor : cursor;
        if (f != NULL)
            f->anchor = anchor;
        lv_textarea_set_cursor_pos(ta, (int32_t)to);
        meshcore_field_select(ta, anchor, to);
        return true;
    }
    if (selected && (command == MESHCORE_FIELD_LEFT || command == MESHCORE_FIELD_RIGHT))
        to = command == MESHCORE_FIELD_LEFT ? start : end; /* the selection collapses */
    lv_textarea_clear_selection(ta);
    lv_textarea_set_cursor_pos(ta, (int32_t)to);
    if (f != NULL)
        f->anchor = NONE;
    return true;
}

bool meshcore_field_command(lv_obj_t *ta, meshcore_field_command_t command, bool extend)
{
    if (ta == NULL || !lv_obj_check_type(ta, &lv_textarea_class))
        return false;
    switch (command) {
    case MESHCORE_FIELD_COPY:
        return copy_selection(ta, false);
    case MESHCORE_FIELD_CUT:
        return !lv_obj_has_state(ta, LV_STATE_DISABLED) && copy_selection(ta, true);
    case MESHCORE_FIELD_PASTE:
        return paste(ta);
    case MESHCORE_FIELD_SELECT_ALL: {
        uint32_t n = length_of(lv_textarea_get_text(ta));
        if (n == 0)
            return false;
        lv_textarea_set_cursor_pos(ta, (int32_t)n);
        meshcore_field_select(ta, 0, n);
        field_t *f = find(ta);
        if (f != NULL)
            f->anchor = 0;
        return true;
    }
    default:
        return move(ta, command, extend);
    }
}
