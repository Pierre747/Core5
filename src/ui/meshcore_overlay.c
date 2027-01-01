#include "meshcore_overlay.h"
#include "app/meshcore_i18n.h"
#include "meshcore_keyboard.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    lv_obj_t *root, *opener;
    const meshcore_overlay_ops_t *ops;
    void *user;
} entry_t;

static entry_t entries[MESHCORE_OVERLAY_MAX];
static size_t count;

/* One confirmation at a time, a child of the overlay it protects. */
static struct {
    lv_obj_t *card, *owner, *keep, *discard;
    /* A docked keyboard (child of the screen) would cover the card, which
     * lies inside the overlay: hidden while it asks, back if kept. */
    lv_obj_t *keyboard;
    void (*on_discard)(void *user);
    void *user;
} ask;

/* Where the keyboard focus waits when the opener cannot take it: an
 * invisible member of the default group, so keys never reach a hidden field. */
static lv_obj_t *park;

static bool inside(lv_obj_t *obj, lv_obj_t *ancestor)
{
    for (; obj != NULL; obj = lv_obj_get_parent(obj))
        if (obj == ancestor)
            return true;
    return false;
}

static size_t find(lv_obj_t *root)
{
    for (size_t i = 0; i < count; ++i)
        if (entries[i].root == root)
            return i;
    return SIZE_MAX;
}

static void forget(size_t i)
{
    for (; i + 1 < count; ++i)
        entries[i] = entries[i + 1];
    if (count > 0)
        entries[--count] = (entry_t){0};
}

static void clear_ask(void) { memset(&ask, 0, sizeof(ask)); }

/* A dropped card is hidden at once and deleted on the next timer pass:
 * the drop may run inside a click on one of its buttons. If its overlay is
 * deleted first, the card goes with it and the pending deletion is void. */
static lv_obj_t *zombie;

static void zombie_deleted(lv_event_t *e)
{
    if (lv_event_get_current_target(e) == zombie)
        zombie = NULL;
}

static void bury(void *unused)
{
    (void)unused;
    if (zombie != NULL)
        lv_obj_delete(zombie); /* zombie_deleted clears it */
}

static void drop_ask(void)
{
    lv_obj_t *card = ask.card;
    clear_ask();
    if (card == NULL)
        return;
    lv_obj_set_hidden(card, true);
    if (zombie != NULL)
        lv_obj_delete(zombie); /* an older one, its click long over */
    if (lv_obj_add_event_cb(card, zombie_deleted, LV_EVENT_DELETE, NULL) != NULL &&
        lv_async_call(bury, NULL) == LV_RESULT_OK)
        zombie = card;
    else
        lv_obj_remove_event_cb_with_user_data(card, zombie_deleted, NULL); /* stays hidden, freed with its parent */
}

static void root_deleted(lv_event_t *e)
{
    lv_obj_t *root = lv_event_get_current_target(e);
    if (ask.owner == root)
        clear_ask(); /* the card is its child, deleted with it */
    size_t i = find(root);
    if (i != SIZE_MAX)
        forget(i);
}

static void opener_deleted(lv_event_t *e)
{
    lv_obj_t *opener = lv_event_get_current_target(e);
    for (size_t i = 0; i < count; ++i)
        if (entries[i].opener == opener)
            entries[i].opener = NULL;
}

static void park_deleted(lv_event_t *e)
{
    (void)e;
    park = NULL;
}

static void restore_focus(lv_obj_t *root, lv_obj_t *opener)
{
    lv_group_t *group = lv_group_get_default();
    lv_obj_t *focused = group ? lv_group_get_focused(group) : NULL;
    if (focused == NULL || !inside(focused, root))
        return;
    if (opener != NULL && lv_obj_get_group(opener) == group && !lv_obj_is_hidden(opener)) {
        lv_group_focus_obj(opener);
        return;
    }
    if (park == NULL) {
        park = lv_obj_create(lv_display_get_layer_top(lv_obj_get_display(root)));
        if (park == NULL)
            return;
        lv_obj_set_size(park, 0, 0);
        lv_obj_set_clickable(park, false);
        lv_obj_set_hidden(park, true);
        lv_obj_add_event_cb(park, park_deleted, LV_EVENT_DELETE, NULL);
        lv_group_add_obj(group, park);
    }
    lv_group_focus_obj(park);
}

bool meshcore_overlay_shown(lv_obj_t *root, const meshcore_overlay_ops_t *ops, void *user)
{
    if (root == NULL || ops == NULL || ops->close == NULL)
        return false;
    lv_indev_t *indev = lv_indev_active();
    lv_obj_t *opener = indev != NULL ? lv_indev_get_active_obj() : NULL;
    size_t i = find(root);
    if (i != SIZE_MAX) {
        if (opener == NULL || inside(opener, root))
            opener = entries[i].opener; /* reopened from inside: same opener */
        forget(i);
    } else {
        if (count == MESHCORE_OVERLAY_MAX) {
            LV_LOG_WARN("Too many overlays open");
            return false;
        }
        lv_obj_remove_event_cb_with_user_data(root, root_deleted, NULL);
        if (lv_obj_add_event_cb(root, root_deleted, LV_EVENT_DELETE, NULL) == NULL)
            return false;
    }
    if (opener != NULL && inside(opener, root))
        opener = NULL;
    if (opener != NULL) {
        lv_obj_remove_event_cb_with_user_data(opener, opener_deleted, NULL);
        if (lv_obj_add_event_cb(opener, opener_deleted, LV_EVENT_DELETE, NULL) == NULL)
            opener = NULL;
    }
    entries[count++] = (entry_t){root, opener, ops, user};
    return true;
}

void meshcore_overlay_hidden(lv_obj_t *root)
{
    if (ask.owner != NULL && root != NULL && inside(ask.owner, root))
        drop_ask();
    size_t i = find(root);
    if (i == SIZE_MAX)
        return;
    lv_obj_t *opener = entries[i].opener;
    forget(i);
    restore_focus(root, opener);
}

static bool unsaved(const entry_t *e) { return e->ops->unsaved != NULL && e->ops->unsaved(e->user); }

bool meshcore_overlay_request_close(lv_obj_t *root)
{
    size_t i = find(root);
    if (i == SIZE_MAX || ask.owner == root)
        return false;
    if (unsaved(&entries[i])) {
        meshcore_overlay_confirm(root, NULL, NULL);
        return false;
    }
    entry_t e = entries[i];
    e.ops->close(e.user);
    if (find(root) != SIZE_MAX) /* a close path that forgot to say so */
        meshcore_overlay_hidden(root);
    return true;
}

bool meshcore_overlay_escape(void)
{
    if (ask.card != NULL) {
        drop_ask();
        return true;
    }
    if (count == 0)
        return false;
    meshcore_overlay_request_close(entries[count - 1].root);
    return true;
}

void meshcore_overlay_close_outside(lv_obj_t *keep)
{
    /* Topmost first; each close removes its entry (and maybe nested ones). */
    for (size_t guard = 0; guard < MESHCORE_OVERLAY_MAX * 2; ++guard) {
        size_t i = count;
        while (i > 0 && keep != NULL && inside(entries[i - 1].root, keep))
            --i;
        if (i == 0)
            return;
        entry_t e = entries[i - 1];
        e.ops->close(e.user);
        if (find(e.root) != SIZE_MAX)
            meshcore_overlay_hidden(e.root);
    }
}

lv_obj_t *meshcore_overlay_unsaved_outside(lv_obj_t *keep)
{
    for (size_t i = count; i > 0; --i)
        if ((keep == NULL || !inside(entries[i - 1].root, keep)) && unsaved(&entries[i - 1]))
            return entries[i - 1].root;
    return NULL;
}

/* ---- Confirmation card ---------------------------------------------------- */

static void keep_clicked(lv_event_t *e)
{
    (void)e;
    lv_obj_t *keyboard = ask.keyboard; /* the editor stays open: so does its keyboard */
    drop_ask();
    if (keyboard != NULL)
        meshcore_keyboard_show(keyboard, true);
}

static void discard_clicked(lv_event_t *e)
{
    (void)e;
    lv_obj_t *owner = ask.owner;
    void (*on_discard)(void *) = ask.on_discard;
    void *user = ask.user;
    drop_ask();
    if (on_discard != NULL) {
        on_discard(user);
        return;
    }
    size_t i = find(owner);
    if (i != SIZE_MAX) {
        entry_t entry = entries[i];
        entry.ops->close(entry.user);
        if (find(owner) != SIZE_MAX)
            meshcore_overlay_hidden(owner);
    }
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, text);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, bool primary, bool compact, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_obj_create(parent);
    if (b == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_t *l = lv_label_create(b);
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL) == NULL)
        return NULL;
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, compact ? meshcore_typography_micro() : meshcore_typography_controls(), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xF0E8FF), 0);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_obj_center(l);
    lv_obj_set_size(b, LV_SIZE_CONTENT, compact ? 28 : 40);
    lv_obj_set_style_pad_hor(b, compact ? 8 : 16, 0);
    lv_obj_set_style_radius(b, 9, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x7B5BB0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    return b;
}

bool meshcore_overlay_confirm(lv_obj_t *root, void (*discard)(void *user), void *user)
{
    if (find(root) == SIZE_MAX)
        return false;
    if (ask.card != NULL)
        drop_ask();
    bool c = meshcore_ui_compact(root);
    lv_obj_t *card = lv_obj_create(root);
    if (card == NULL)
        return false;
    meshcore_ui_surface(card);
    lv_obj_set_floating(card, true);
    lv_obj_set_size(card, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(card, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(card, 150, 0);
    lv_obj_t *panel = lv_obj_create(card);
    if (panel != NULL)
        meshcore_ui_surface(panel);
    lv_obj_t *title = panel ? label(panel, _("Discard what you typed?"), meshcore_typography_controls(), 0xE2CCFF) : NULL;
    lv_obj_t *text = title ? label(panel, _("The text you typed will be erased."),
                                   c ? meshcore_typography_micro() : meshcore_typography_mono(), 0xB7A3CF)
                           : NULL;
    lv_obj_t *row = text ? lv_obj_create(panel) : NULL;
    if (row != NULL)
        meshcore_ui_surface(row);
    lv_obj_t *keep = row ? button(row, _("KEEP EDITING"), true, c, keep_clicked) : NULL;
    lv_obj_t *drop = keep ? button(row, _("DISCARD"), false, c, discard_clicked) : NULL;
    if (drop == NULL) {
        lv_obj_delete(card);
        return false;
    }
    lv_obj_set_size(panel, c ? lv_pct(92) : 520, LV_SIZE_CONTENT);
    lv_obj_center(panel);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(panel, c ? 10 : 20, 0);
    lv_obj_set_style_pad_row(panel, c ? 6 : 10, 0);
    lv_obj_set_style_radius(panel, 16, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    meshcore_ui_shadow(panel, 40, 0);
    lv_obj_set_style_shadow_color(panel, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(panel, 70, 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, c ? 6 : 12, 0);
    lv_obj_set_style_pad_top(row, c ? 4 : 8, 0);
    lv_obj_move_foreground(card);
    ask.card = card;
    ask.owner = root;
    ask.keyboard = meshcore_keyboard_find(root);
    if (ask.keyboard != NULL && (!meshcore_keyboard_docked(ask.keyboard) || !meshcore_keyboard_shown(ask.keyboard)))
        ask.keyboard = NULL;
    if (ask.keyboard != NULL)
        lv_obj_set_hidden(ask.keyboard, true); /* its room stays: the editor does not move */
    ask.keep = keep;
    ask.discard = drop;
    ask.on_discard = discard;
    ask.user = user;
    return true;
}

size_t meshcore_overlay_count(void) { return count; }
lv_obj_t *meshcore_overlay_top(void) { return count > 0 ? entries[count - 1].root : NULL; }
bool meshcore_overlay_is_open(lv_obj_t *root) { return root != NULL && find(root) != SIZE_MAX; }

lv_obj_t *meshcore_overlay_confirmation(lv_obj_t **keep, lv_obj_t **discard)
{
    if (keep != NULL)
        *keep = ask.keep;
    if (discard != NULL)
        *discard = ask.discard;
    return ask.card;
}
