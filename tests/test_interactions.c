/* Interactions driven by real SDL events, as a mouse or a finger produces
 * them, through the simulator's own input path (simulator_input.c, LVGL's
 * SDL driver): wheel under the pointer, drag, rail, clicks, Escape, typed
 * text, page changes. One configuration per run:
 *     test_interactions <width> <height> <zoom>
 * (1280 720 1 | 0.75 | 0.5, 320 480 1, ...), SDL_VIDEODRIVER=dummy. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "simulator.h"
#include "simulator_input.h"
#include "app/meshcore_keys.h"
#include "app/meshcore_sim.h"
#include "ui/meshcore_contacts.h"
#include "ui/meshcore_input.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_map_settings.h"
#include "ui/meshcore_messages.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_overlay.h"
#include "ui/meshcore_settings.h"
#include "ui/meshcore_ui_common.h"
#include "ui/meshcore_workspace.h"

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s [%s]\n", __FILE__, __LINE__, #expr, config); \
    exit(EXIT_FAILURE); \
} } while(0)

static char config[48];
static uint32_t tick;
static uint32_t clock_now(void) { return tick; }
static meshcore_model_t model;
static meshcore_sim_t sim;
static lv_display_t *display;
static lv_obj_t *nav;
static Uint32 window;
static float zoom;

static void pump(unsigned int frames)
{
    for (unsigned int i = 0; i < frames; ++i) {
        meshcore_sim_advance(&sim, 10);
        tick += 10;
        lv_timer_handler();
    }
}

/* ---- SDL events, in window coordinates (logical point times the zoom) ---- */

static int wx(int32_t x) { return (int)((float)x * zoom + 0.5f); }
static int wy(int32_t y) { return (int)((float)y * zoom + 0.5f); }

static void push(SDL_Event *e)
{
    CHECK(SDL_PushEvent(e) >= 0); /* 0: consumed by the simulator filter */
    pump(2);
}

static void move(lv_point_t p)
{
    SDL_Event e = {0};
    e.type = SDL_MOUSEMOTION;
    e.motion.windowID = window;
    e.motion.x = wx(p.x);
    e.motion.y = wy(p.y);
    push(&e);
}

static void button(lv_point_t p, bool down)
{
    SDL_Event e = {0};
    e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.windowID = window;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.button.x = wx(p.x);
    e.button.y = wy(p.y);
    push(&e);
}

static void wheel(lv_point_t p, int notches)
{
    move(p);
    SDL_Event e = {0};
    e.type = SDL_MOUSEWHEEL;
    e.wheel.windowID = window;
    e.wheel.y = notches;
#if SDL_VERSION_ATLEAST(2, 0, 18)
    e.wheel.preciseY = (float)notches;
#endif
    e.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    push(&e);
    pump(3);
}

static void key(SDL_Keycode code)
{
    SDL_Event e = {0};
    e.type = SDL_KEYDOWN;
    e.key.windowID = window;
    e.key.state = SDL_PRESSED;
    e.key.keysym.sym = code;
    push(&e);
    e.type = SDL_KEYUP;
    e.key.state = SDL_RELEASED;
    push(&e);
    pump(3);
}

static void type_text(const char *text)
{
    SDL_Event e = {0};
    e.type = SDL_TEXTINPUT;
    e.text.windowID = window;
    snprintf(e.text.text, sizeof(e.text.text), "%s", text);
    push(&e);
    pump(3);
}

static lv_point_t centre(lv_obj_t *obj)
{
    lv_area_t a;
    lv_obj_update_layout(obj);
    lv_obj_get_coords(obj, &a);
    return (lv_point_t){(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
}

static bool inside(lv_obj_t *obj, lv_obj_t *ancestor)
{
    for (; obj != NULL; obj = lv_obj_get_parent(obj))
        if (obj == ancestor)
            return true;
    return false;
}

/* What a press at p reaches, as LVGL searches it. */
static lv_obj_t *hit(lv_point_t p)
{
    lv_obj_t *layers[] = {lv_display_get_layer_sys(display), lv_display_get_layer_top(display),
                          lv_display_get_screen_active(display)};
    for (size_t i = 0; i < 3; ++i) {
        lv_point_t q = p;
        lv_obj_t *found = lv_indev_search_obj(layers[i], &q);
        if (found != NULL)
            return found;
    }
    return NULL;
}

/* No invisible object takes the press meant for obj. */
static void reachable(lv_obj_t *obj)
{
    lv_obj_t *found = hit(centre(obj));
    if (!inside(found, obj)) {
        lv_point_t p = centre(obj);
        fprintf(stderr, "press at %d,%d reaches %p, not %p\n", (int)p.x, (int)p.y, (void *)found, (void *)obj);
    }
    CHECK(inside(found, obj));
}

static void click(lv_obj_t *obj)
{
    reachable(obj);
    lv_point_t p = centre(obj);
    move(p);
    button(p, true);
    pump(3);
    button(p, false);
    pump(8);
}

static void drag(lv_point_t from, lv_point_t to)
{
    move(from);
    button(from, true);
    for (int i = 1; i <= 12; ++i)
        move((lv_point_t){from.x + (to.x - from.x) * i / 12, from.y + (to.y - from.y) * i / 12});
    button(to, false);
    pump(30); /* scroll throw settles */
}

/* ---- The pages ------------------------------------------------------------- */

static lv_obj_t *page(unsigned int tab)
{
    lv_obj_t *workspace = meshcore_navigation_get_home(nav);
    if (tab == MESHCORE_TAB_HOME)
        return workspace;
    /* Workspaces are the only child of each tab page. */
    lv_obj_t *content = lv_tabview_get_content(nav);
    return lv_obj_get_child(lv_obj_get_child(content, (int32_t)tab), 0);
}

static void select_tab(unsigned int tab)
{
    click(lv_tabview_get_tab_button(nav, (int32_t)tab));
    pump(10);
}

/* First visible vertical scroller with overflowing content under root. */
static lv_obj_t *scroller(lv_obj_t *root)
{
    if (lv_obj_is_hidden(root))
        return NULL;
    if (lv_obj_is_scrollable(root) && lv_obj_get_scroll_dir(root) == LV_DIR_VER &&
        lv_obj_get_scroll_top(root) + lv_obj_get_scroll_bottom(root) > 0)
        return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t *found = scroller(lv_obj_get_child(root, (int32_t)i));
        if (found != NULL)
            return found;
    }
    return NULL;
}

/* A point of the scroller clear of its children's buttons: its left
 * padding column, and its middle height. */
static lv_point_t inner(lv_obj_t *obj)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    return (lv_point_t){(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
}

static void nothing_left_open(void)
{
    CHECK(meshcore_overlay_count() == 0);
    CHECK(meshcore_overlay_confirmation(NULL, NULL) == NULL);
}

static void check_nav_reachable(void)
{
    for (unsigned int t = 0; t < MESHCORE_TAB_COUNT; ++t)
        reachable(lv_tabview_get_tab_button(nav, (int32_t)t));
}

/* The navigation never scrolls nor takes the focus from a wheel. */
static void check_nav_still(unsigned int tab)
{
    CHECK(lv_tabview_get_tab_active(nav) == tab);
    CHECK(lv_obj_get_scroll_y(lv_tabview_get_tab_bar(nav)) == 0);
    lv_group_t *g = lv_group_get_default();
    lv_obj_t *focused = g ? lv_group_get_focused(g) : NULL;
    CHECK(focused == NULL || !lv_obj_has_state(focused, LV_STATE_FOCUS_KEY) ||
          !inside(focused, lv_tabview_get_tab_bar(nav)));
}

/* The page shown is the selected one: the stack of pages sits on it. */
static void check_page_shown(unsigned int tab)
{
    lv_area_t content, p;
    lv_obj_get_coords(lv_tabview_get_content(nav), &content);
    lv_obj_get_coords(lv_obj_get_child(lv_tabview_get_content(nav), (int32_t)tab), &p);
    CHECK(p.y1 == content.y1 && p.x1 == content.x1);
}

static void test_wheel_and_drag(void)
{
    select_tab(MESHCORE_TAB_SETTINGS);
    check_page_shown(MESHCORE_TAB_SETTINGS);
    lv_obj_t *frame = scroller(page(MESHCORE_TAB_SETTINGS));
    CHECK(frame != NULL);
    CHECK(lv_obj_is_clickable(frame));
    lv_obj_scroll_to_y(frame, 0, LV_ANIM_OFF);
    pump(2);

    /* Wheel over the page: the page scrolls, the navigation does not move. */
    wheel(inner(frame), -2);
    int32_t y = lv_obj_get_scroll_y(frame);
    CHECK(y > 0);
    check_nav_still(MESHCORE_TAB_SETTINGS);
    check_page_shown(MESHCORE_TAB_SETTINGS);
    wheel(inner(frame), 1);
    CHECK(lv_obj_get_scroll_y(frame) < y);
    /* Wheel over the navigation: nothing scrolls, no page changes. */
    y = lv_obj_get_scroll_y(frame);
    wheel(centre(lv_tabview_get_tab_button(nav, MESHCORE_TAB_MAP)), -3);
    CHECK(lv_obj_get_scroll_y(frame) == y);
    check_nav_still(MESHCORE_TAB_SETTINGS);
    check_page_shown(MESHCORE_TAB_SETTINGS);
    /* Wheel over the header of the page (no scroller): nothing moves. */
    lv_area_t f;
    lv_obj_get_coords(frame, &f);
    lv_area_t w;
    lv_obj_get_coords(page(MESHCORE_TAB_SETTINGS), &w);
    if (f.y1 - w.y1 > 30) {
        wheel((lv_point_t){(f.x1 + f.x2) / 2, w.y1 + 10}, -3);
        CHECK(lv_obj_get_scroll_y(frame) == y);
        check_page_shown(MESHCORE_TAB_SETTINGS);
    }

    /* Drag with the left button held, as a finger. */
    lv_obj_scroll_to_y(frame, 0, LV_ANIM_OFF);
    pump(2);
    lv_area_t a;
    lv_obj_get_coords(frame, &a);
    int32_t h = lv_area_get_height(&a);
    lv_point_t low = {(a.x1 + a.x2) / 2, a.y1 + h * 3 / 4}, high = {(a.x1 + a.x2) / 2, a.y1 + h / 4};
    drag(low, high);
    y = lv_obj_get_scroll_y(frame);
    CHECK(y > 0);
    check_page_shown(MESHCORE_TAB_SETTINGS);
    drag(high, low);
    CHECK(lv_obj_get_scroll_y(frame) < y);
    check_nav_still(MESHCORE_TAB_SETTINGS);

    /* A drag starting on a button scrolls and does not press it. */
    meshcore_settings_snapshot_t snap;
    CHECK(meshcore_settings_snapshot(meshcore_navigation_get_settings(nav), &snap));
    lv_obj_scroll_to_y(frame, 0, LV_ANIM_OFF);
    pump(2);
    lv_point_t on = centre(snap.edit);
    CHECK(on.y > a.y1 && on.y < a.y2);
    reachable(snap.edit);
    drag(on, (lv_point_t){on.x, on.y - h / 3});
    CHECK(lv_obj_get_scroll_y(frame) > 0);
    CHECK(meshcore_settings_snapshot(meshcore_navigation_get_settings(nav), &snap) && !snap.editing);
    nothing_left_open();

    /* The rail: pressed near the bottom, the content follows; back up. */
    lv_obj_scroll_to_y(frame, 0, LV_ANIM_OFF);
    pump(2);
    lv_point_t rail_low = {a.x2 - 4, a.y2 - 6}, rail_high = {a.x2 - 4, a.y1 + 6};
    CHECK(meshcore_ui_rail_hit(frame, rail_low));
    reachable(frame); /* its middle */
    CHECK(inside(hit(rail_low), frame));
    move(rail_low);
    button(rail_low, true);
    pump(3);
    CHECK(meshcore_ui_rail_dragging());
    int32_t bottom = lv_obj_get_scroll_y(frame) + lv_obj_get_scroll_bottom(frame);
    CHECK(lv_obj_get_scroll_bottom(frame) <= 2 && bottom > 0);
    move(rail_high);
    pump(3);
    CHECK(lv_obj_get_scroll_y(frame) <= 2);
    button(rail_high, false);
    pump(3);
    CHECK(!meshcore_ui_rail_dragging());
    nothing_left_open();
}

/* Brings obj into its scroller with the wheel, as a user would. */
static void wheel_to(lv_obj_t *frame, lv_obj_t *obj)
{
    lv_area_t a, o;
    for (int guard = 0; guard < 80; ++guard) {
        lv_obj_get_coords(frame, &a);
        lv_obj_get_coords(obj, &o);
        if (o.y1 >= a.y1 && o.y2 <= a.y2)
            return;
        wheel(inner(frame), o.y2 > a.y2 ? -1 : 1);
    }
    CHECK(false);
}

/* A point of the scrim root outside the panel (left of it or above it). */
static lv_point_t beside(lv_obj_t *root, lv_obj_t *panel)
{
    lv_area_t r, p;
    lv_obj_update_layout(root);
    lv_obj_get_coords(root, &r);
    lv_obj_get_coords(panel, &p);
    if (p.x1 - r.x1 >= 8)
        return (lv_point_t){r.x1 + (p.x1 - r.x1) / 2, (p.y1 + p.y2) / 2};
    if (p.y1 - r.y1 >= 4)
        return (lv_point_t){(r.x1 + r.x2) / 2, r.y1 + (p.y1 - r.y1) / 2};
    return (lv_point_t){(r.x1 + r.x2) / 2, r.y2 - (r.y2 - p.y2) / 2};
}

static void test_map_sheet(void)
{
    select_tab(MESHCORE_TAB_SETTINGS);
    lv_obj_t *frame = scroller(page(MESHCORE_TAB_SETTINGS));
    lv_obj_t *section = meshcore_settings_map(meshcore_navigation_get_settings(nav));
    meshcore_map_settings_snapshot_t ms;
    CHECK(meshcore_map_settings_snapshot(section, &ms));
    lv_obj_t *root = lv_obj_get_parent(ms.sheet);

    /* RÉGLER reached with the wheel, then clicked. */
    wheel_to(frame, ms.configure);
    click(ms.configure);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.open);
    CHECK(meshcore_overlay_count() == 1 && meshcore_overlay_top() == root);
    /* The wheel scrolls the sheet, never the page behind it. */
    int32_t behind = lv_obj_get_scroll_y(frame);
    CHECK(lv_obj_get_scroll_top(ms.content) + lv_obj_get_scroll_bottom(ms.content) > 0);
    lv_obj_scroll_to_y(ms.content, 0, LV_ANIM_OFF);
    wheel(centre(ms.content), -2);
    CHECK(lv_obj_get_scroll_y(ms.content) > 0);
    CHECK(lv_obj_get_scroll_y(frame) == behind);
    /* At the end of the sheet the wheel goes no further. */
    wheel(centre(ms.content), -60);
    CHECK(lv_obj_get_scroll_bottom(ms.content) <= 1);
    CHECK(lv_obj_get_scroll_y(frame) == behind);
    /* A drag in the sheet scrolls it too. */
    lv_area_t c;
    lv_obj_get_coords(ms.content, &c);
    int32_t y = lv_obj_get_scroll_y(ms.content);
    drag((lv_point_t){(c.x1 + c.x2) / 2 - 40, c.y1 + lv_area_get_height(&c) / 4},
         (lv_point_t){(c.x1 + c.x2) / 2 - 40, c.y1 + lv_area_get_height(&c) * 3 / 4});
    CHECK(lv_obj_get_scroll_y(ms.content) < y);
    CHECK(lv_obj_get_scroll_y(frame) == behind);

    /* A press outside the panel closes it. */
    lv_point_t out = beside(root, ms.sheet);
    CHECK(hit(out) == root);
    move(out);
    button(out, true);
    pump(2);
    button(out, false);
    pump(5);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.open);
    nothing_left_open();

    /* Escape closes it. */
    click(ms.configure);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.open);
    key(SDLK_ESCAPE);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.open);
    nothing_left_open();
    key(SDLK_ESCAPE); /* nothing open: nothing happens */
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_SETTINGS);

    /* Another page: the sheet closes, nothing of Options stays over it. */
    for (unsigned int t = 0; t < MESHCORE_TAB_COUNT; ++t) {
        if (t == MESHCORE_TAB_SETTINGS)
            continue;
        select_tab(MESHCORE_TAB_SETTINGS);
        wheel_to(frame, ms.configure);
        click(ms.configure);
        CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.open);
        select_tab(t);
        CHECK(lv_tabview_get_tab_active(nav) == t);
        check_page_shown(t);
        CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.open);
        CHECK(lv_obj_is_hidden(root));
        nothing_left_open();
        check_nav_reachable();
    }

    /* Typed key, then another page: asked first. */
    select_tab(MESHCORE_TAB_SETTINGS);
    wheel_to(frame, ms.configure);
    click(ms.configure);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.open);
    lv_obj_scroll_to_view_recursive(ms.key_edit[0], LV_ANIM_OFF); /* placement only */
    pump(2);
    click(ms.key_edit[0]);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open);
    CHECK(meshcore_overlay_top() == lv_obj_get_parent(ms.editor) && meshcore_overlay_count() == 2);
    /* The computer keyboard types into the field as soon as it opens. */
    type_text("abcd1234efgh5678");
    CHECK(strcmp(lv_textarea_get_text(ms.field), "abcd1234efgh5678") == 0);
    select_tab(MESHCORE_TAB_MESSAGES);
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_SETTINGS);
    check_page_shown(MESHCORE_TAB_SETTINGS);
    lv_obj_t *keep = NULL, *discard = NULL;
    CHECK(meshcore_overlay_confirmation(&keep, &discard) != NULL && keep && discard);
    /* Escape keeps the text: back to the editor. */
    key(SDLK_ESCAPE);
    pump(3);
    CHECK(meshcore_overlay_confirmation(NULL, NULL) == NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open);
    CHECK(strcmp(lv_textarea_get_text(ms.field), "abcd1234efgh5678") == 0);
    /* Escape on the editor asks too; CONTINUER keeps it. */
    key(SDLK_ESCAPE);
    CHECK(meshcore_overlay_confirmation(&keep, &discard) != NULL);
    click(keep);
    pump(3);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open);
    /* A press beside the editor's panel asks as well. */
    select_tab(MESHCORE_TAB_MESSAGES);
    CHECK(meshcore_overlay_confirmation(&keep, &discard) != NULL);
    click(discard);
    pump(5);
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_MESSAGES);
    check_page_shown(MESHCORE_TAB_MESSAGES);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.editor_open && !ms.open);
    CHECK(strcmp(lv_textarea_get_text(ms.field), "") == 0); /* wiped */
    CHECK(!meshcore_keys_has(meshcore_map_keys(), MESHCORE_KEY_CARTO));
    nothing_left_open();
    /* The focus is not left on the hidden field. */
    lv_group_t *g = lv_group_get_default();
    CHECK(g == NULL || lv_group_get_focused(g) != ms.field);

    /* Escape on an empty editor closes it without asking. */
    select_tab(MESHCORE_TAB_SETTINGS);
    wheel_to(frame, ms.configure);
    click(ms.configure);
    lv_obj_scroll_to_view_recursive(ms.key_edit[1], LV_ANIM_OFF);
    pump(2);
    click(ms.key_edit[1]);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open);
    key(SDLK_ESCAPE);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.editor_open && ms.open);
    CHECK(meshcore_overlay_count() == 1);
    key(SDLK_ESCAPE);
    nothing_left_open();
}

static void test_messages_and_contacts(void)
{
    /* Messages: the list scrolls under the wheel when it overflows. */
    select_tab(MESHCORE_TAB_MESSAGES);
    lv_obj_t *messages = meshcore_navigation_get_messages(nav);
    lv_obj_t *list = scroller(page(MESHCORE_TAB_MESSAGES));
    if (list != NULL) {
        lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
        wheel(inner(list), -1);
        CHECK(lv_obj_get_scroll_y(list) > 0);
        check_nav_still(MESHCORE_TAB_MESSAGES);
    }
    /* An open conversation: its history scrolls under the wheel. */
    lv_obj_t *history = NULL;
    for (size_t i = 0; history == NULL && i < meshcore_model_conversation_count(&model); ++i) {
        CHECK(meshcore_messages_open(messages, i));
        pump(10);
        history = scroller(page(MESHCORE_TAB_MESSAGES));
    }
    /* The demo conversations overflow the compact screen only. */
    CHECK(history != NULL || lv_display_get_horizontal_resolution(display) >= 640);
    if (history != NULL) {
        lv_obj_scroll_to_y(history, lv_obj_get_scroll_y(history) + lv_obj_get_scroll_bottom(history), LV_ANIM_OFF);
        int32_t end = lv_obj_get_scroll_y(history);
        wheel(inner(history), 2);
        CHECK(lv_obj_get_scroll_y(history) < end);
        check_nav_still(MESHCORE_TAB_MESSAGES);
    }
    meshcore_messages_close(messages);
    pump(10);
    /* The channel sheet: outside press, then a page change. */
    lv_obj_t *add = meshcore_messages_header_button(messages, true);
    lv_obj_t *sheet = meshcore_messages_channel_sheet(messages);
    CHECK(add != NULL && sheet != NULL);
    click(add);
    CHECK(!lv_obj_is_hidden(sheet) && meshcore_overlay_top() == sheet);
    key(SDLK_ESCAPE);
    CHECK(lv_obj_is_hidden(sheet));
    nothing_left_open();
    click(add);
    CHECK(!lv_obj_is_hidden(sheet));
    select_tab(MESHCORE_TAB_CONTACTS);
    CHECK(lv_obj_is_hidden(sheet));
    nothing_left_open();

    /* Contacts: the QR card closes on a press outside and on a page change. */
    lv_obj_t *contacts = meshcore_navigation_get_contacts(nav);
    meshcore_contacts_snapshot_t cs;
    CHECK(meshcore_contacts_snapshot(contacts, &cs) && cs.qr_button != NULL);
    lv_obj_t *cl = scroller(page(MESHCORE_TAB_CONTACTS));
    if (cl != NULL) {
        lv_obj_scroll_to_y(cl, 0, LV_ANIM_OFF);
        wheel(inner(cl), -1);
        CHECK(lv_obj_get_scroll_y(cl) > 0);
        check_nav_still(MESHCORE_TAB_CONTACTS);
    }
    click(cs.qr_button);
    CHECK(meshcore_contacts_snapshot(contacts, &cs) && cs.share);
    lv_obj_t *card = meshcore_overlay_top();
    CHECK(card != NULL);
    lv_obj_t *panel = lv_obj_get_child(card, 0);
    lv_point_t out = beside(card, panel);
    if (hit(out) == card) {
        move(out);
        button(out, true);
        pump(2);
        button(out, false);
        pump(5);
        CHECK(meshcore_contacts_snapshot(contacts, &cs) && !cs.share);
        nothing_left_open();
        click(cs.qr_button);
    }
    select_tab(MESHCORE_TAB_HOME);
    CHECK(meshcore_contacts_snapshot(contacts, &cs) && !cs.share);
    nothing_left_open();
}

static void test_rapid_changes(void)
{
    unsigned int seed = 7;
    unsigned int last = lv_tabview_get_tab_active(nav);
    for (int i = 0; i < 60; ++i) {
        seed = seed * 1103515245U + 12345U;
        unsigned int t = (seed >> 16) % MESHCORE_TAB_COUNT;
        lv_point_t p = centre(lv_tabview_get_tab_button(nav, (int32_t)t));
        move(p);
        button(p, true);
        button(p, false); /* one frame each: as fast as clicks go */
        last = t;
        if (i % 7 == 0) {
            /* A sheet opened on the way is closed by the next change. */
            if (t == MESHCORE_TAB_SETTINGS)
                meshcore_map_settings_open(meshcore_settings_map(meshcore_navigation_get_settings(nav)));
        }
    }
    pump(20);
    CHECK(lv_tabview_get_tab_active(nav) == last);
    check_page_shown(last);
    if (last != MESHCORE_TAB_SETTINGS)
        nothing_left_open();
    else
        meshcore_overlay_close_outside(NULL);
    nothing_left_open();
    check_nav_reachable();
    CHECK(lv_mem_test() == LV_RESULT_OK);
}

static void test_every_page(void)
{
    for (unsigned int t = 0; t < MESHCORE_TAB_COUNT; ++t) {
        select_tab(t);
        CHECK(lv_tabview_get_tab_active(nav) == t);
        check_page_shown(t);
        nothing_left_open();
        check_nav_reachable();
        /* Whatever the page, a wheel never changes the page shown. */
        lv_obj_t *w = page(t);
        wheel(centre(w), -3);
        wheel(centre(w), 3);
        CHECK(lv_tabview_get_tab_active(nav) == t);
        check_page_shown(t);
        /* Its scroller, if any, is reachable by a press (no invisible cover). */
        lv_obj_t *s = scroller(w);
        if (s != NULL)
            CHECK(inside(hit(inner(s)), s));
    }
}

static void test_map_wheel(void)
{
    select_tab(MESHCORE_TAB_MAP);
    lv_obj_t *w = page(MESHCORE_TAB_MAP);
    meshcore_map_snapshot_t before, after;
    (void)w;
    lv_obj_t *map = meshcore_navigation_get_map(nav);
    CHECK(map != NULL && meshcore_map_snapshot(map, &before));
    wheel(centre(map), 1);
    CHECK(meshcore_map_snapshot(map, &after) && after.zoom == before.zoom + 1);
    wheel(centre(map), -1);
    CHECK(meshcore_map_snapshot(map, &after) && after.zoom == before.zoom);
    CHECK(lv_tabview_get_tab_active(nav) == MESHCORE_TAB_MAP);
}

int main(int argc, char **argv)
{
    int32_t width = 1280, height = 720;
    zoom = 1.0f;
    if (argc == 4) {
        width = atoi(argv[1]);
        height = atoi(argv[2]);
        CHECK(meshcore_simulator_parse_zoom(argv[3], &zoom));
    }
    snprintf(config, sizeof(config), "%dx%d zoom %.2f", (int)width, (int)height, (double)zoom);

    lv_init();
    display = meshcore_simulator_create_sized(width, height, zoom);
    CHECK(display != NULL);
    tick = lv_tick_get();
    lv_tick_set_cb(clock_now);
    window = SDL_GetWindowID(lv_sdl_window_get_window(display));
    static meshcore_keys_memory_t memory;
    static meshcore_keys_t keys;
    meshcore_key_backend_t ram = meshcore_keys_memory_backend(&memory);
    meshcore_keys_init(&keys, &ram, true);
    meshcore_map_set_keys(&keys);
    nav = meshcore_navigation_create(lv_screen_active());
    CHECK(nav != NULL);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 3));
    CHECK(meshcore_navigation_bind_model(nav, &model));
    pump(150);
    int ww, wh;
    SDL_GetWindowSize(lv_sdl_window_get_window(display), &ww, &wh);
    CHECK(ww == (int)((float)width * zoom) && wh == (int)((float)height * zoom));

    /* Window options of the simulator. */
    int32_t pw = 0, ph = 0;
    float pz = 0.0f;
    CHECK(meshcore_simulator_parse_size("320x480", &pw, &ph) && pw == 320 && ph == 480);
    CHECK(!meshcore_simulator_parse_size("320x", &pw, &ph) && !meshcore_simulator_parse_size("x480", &pw, &ph));
    CHECK(!meshcore_simulator_parse_size("320x480px", &pw, &ph) && !meshcore_simulator_parse_size(NULL, &pw, &ph));
    CHECK(meshcore_simulator_parse_zoom("0.75", &pz) && pz == 0.75f && !meshcore_simulator_parse_zoom("2", &pz));
    CHECK(meshcore_simulator_create_sized(321, 480, 1.0f) == NULL);

    /* Tab does not walk the focus through the pages (and their buttons). */
    select_tab(MESHCORE_TAB_HOME);
    for (int i = 0; i < 12; ++i)
        key(SDLK_TAB);
    check_nav_still(MESHCORE_TAB_HOME);
    check_page_shown(MESHCORE_TAB_HOME);

    test_every_page();
    test_wheel_and_drag();
    test_map_sheet();
    test_messages_and_contacts();
    test_map_wheel();
    test_rapid_changes();

    CHECK(meshcore_navigation_bind_model(nav, NULL));
    lv_obj_delete(nav);
    meshcore_map_set_keys(NULL);
    meshcore_keys_deinit(&keys);
    meshcore_map_shutdown();
    meshcore_simulator_input_detach();
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_deinit();
    SDL_Quit();
    printf("Interactions %s: wheel, drag, rail, sheets, Escape, unsaved text, page changes passed\n", config);
    return EXIT_SUCCESS;
}
