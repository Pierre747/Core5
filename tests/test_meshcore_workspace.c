#include "ui/meshcore_workspace.h"
#include "ui/meshcore_radar.h"
#include "ui_test_helpers.h"
static uint32_t now;
static uint32_t clock_now(void) { return now; }
static void advance(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; ++i) {
        ++now;
        lv_timer_handler();
    }
}
/* Areas that must stay untouched once the entrance has settled. */
static lv_area_t quiet[6];
static unsigned int quiet_count, invalidations;
static bool measuring;
static void check_invalidation(lv_event_t *e)
{
    if (!measuring)
        return;
    const lv_area_t *area = lv_event_get_param(e);
    CHECK(area != NULL);
    for (unsigned int i = 0; i < quiet_count; ++i)
        if (area->x1 <= quiet[i].x2 && area->x2 >= quiet[i].x1 && area->y1 <= quiet[i].y2 &&
            area->y2 >= quiet[i].y1) {
            fprintf(stderr, "Settled invalidation (%d,%d)-(%d,%d) hits quiet area %u\n", (int)area->x1,
                    (int)area->y1, (int)area->x2, (int)area->y2, i);
            CHECK(false);
        }
    ++invalidations;
}
static void watch(lv_obj_t *object)
{
    CHECK(object != NULL && quiet_count < sizeof(quiet) / sizeof(quiet[0]));
    lv_obj_get_coords(object, &quiet[quiet_count++]);
}
/* After the entrance, only the blinking cursor and the status signal may be
 * redrawn: title, cards and lower module must not be restyled every tick. */
static void check_settled(lv_display_t *display, lv_obj_t *parent)
{
    lv_obj_t *w = meshcore_workspace_create(parent, 0);
    CHECK(w);
    meshcore_workspace_set_active(w, true);
    meshcore_workspace_snapshot_t s;
    advance(1100);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.running && !s.settled);
    advance(100);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled);
    CHECK(s.cards[0] == 1000 && s.cards[1] == 1000 && s.cards[2] == 1000 && s.typed_characters == 18);
    CHECK(lv_obj_get_style_opa(meshcore_workspace_body(w), 0) == 255);
    lv_obj_update_layout(w);
    quiet_count = 0;
    watch(find_text(w, "ACCUEIL"));
    watch(meshcore_workspace_body(w));
    watch(lv_obj_get_parent(find_text(w, "OPERATING FREQUENCY")));
    watch(lv_obj_get_parent(find_text(w, "SPREADING FACTOR")));
    watch(lv_obj_get_parent(find_text(w, "CODING RATE")));
    /* No module: the indicator is static, only the cursor blinks. */
    lv_obj_t *status = find_text(w, "AUCUN MODULE");
    CHECK(status != NULL && s.link == MESHCORE_LINK_DISCONNECTED && s.announce == 1000);
    lv_obj_t *signal = lv_obj_get_parent(status);
    watch(signal);
    lv_display_add_event_cb(display, check_invalidation, LV_EVENT_INVALIDATE_AREA, NULL);
    invalidations = 0;
    measuring = true;
    advance(3000);
    measuring = false;
    CHECK(invalidations > 0 && invalidations < 20);

    /* Connected: a burst, then permanent waves; still nothing else redrawn. */
    --quiet_count; /* the signal may animate now */
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTED);
    CHECK(strcmp(lv_label_get_text(status), "MODULE CONNECTÉ") == 0);
    lv_obj_update_layout(w);
    check_inside(status, signal);
    check_inside(signal, w);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.link == MESHCORE_LINK_CONNECTED && s.announce == 0);
    advance(600);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.announce >= 450 && s.announce <= 550);
    advance(600);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.announce == 1000);
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTED); /* same state: no new burst */
    CHECK(meshcore_workspace_snapshot(w, &s) && s.announce == 1000);
    invalidations = 0;
    measuring = true;
    advance(3000);
    measuring = false;
    CHECK(invalidations > 100);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled && s.running);

    /* Connecting animates; an error is static; invalid states are ignored. */
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTING);
    CHECK(strcmp(lv_label_get_text(status), "CONNEXION EN COURS…") == 0);
    lv_obj_update_layout(w);
    check_inside(status, signal);
    check_inside(signal, w);
    /* One line, and the indicator keeps the page's right margin. */
    CHECK(lv_obj_get_height(status) <= lv_font_get_line_height(lv_obj_get_style_text_font(status, 0)) + 2);
    lv_area_t sig, page;
    lv_obj_get_coords(signal, &sig);
    lv_obj_get_coords(w, &page);
    CHECK(sig.x2 <= page.x2 - 52 + 1);
    invalidations = 0;
    measuring = true;
    advance(1000);
    measuring = false;
    CHECK(invalidations > 30);
    meshcore_workspace_set_link(w, MESHCORE_LINK_ERROR);
    CHECK(strcmp(lv_label_get_text(status), "ERREUR MODULE") == 0);
    meshcore_workspace_set_link(w, (meshcore_link_state_t)9);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.link == MESHCORE_LINK_ERROR);
    lv_obj_update_layout(w);
    watch(signal);
    advance(16); /* let the label change land outside the measurement */
    invalidations = 0;
    measuring = true;
    advance(2000);
    measuring = false;
    CHECK(invalidations < 10);
    --quiet_count;
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTED);
    advance(525);
    bool phase = s.cursor_visible;
    CHECK(meshcore_workspace_snapshot(w, &s) && s.cursor_visible != phase);

    /* A resize re-lays out clips and cursor; the final state is reapplied. */
    lv_obj_t *clip = lv_obj_get_parent(lv_obj_get_parent(find_text(w, "CODING RATE")));
    lv_obj_set_width(w, 1000);
    lv_obj_update_layout(w);
    advance(16);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled && s.cards[2] == 1000);
    lv_obj_t *card = lv_obj_get_parent(find_text(w, "CODING RATE"));
    CHECK(lv_obj_get_width(clip) == lv_obj_get_width(card) && lv_obj_get_width(card) < 341);
    CHECK(lv_obj_get_style_opa(clip, 0) == 255);

    /* Leaving and returning replays the full entrance. */
    meshcore_workspace_set_active(w, false);
    meshcore_workspace_set_active(w, true);
    CHECK(meshcore_workspace_snapshot(w, &s) && !s.settled && s.elapsed_ms == 0 && s.cards[0] == 0);
    advance(1200);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled);
    lv_display_remove_event_cb_with_user_data(display, check_invalidation, NULL);
    lv_obj_delete(w);
}
int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    lv_display_t *d = lv_display_create(1280, 720);
    CHECK(d);
    lv_display_delete_refr_timer(d);
    lv_obj_t *parent = lv_display_get_screen_active(d);
    unsigned int timers = timer_count();
    CHECK(!meshcore_workspace_create(NULL, 0) && !meshcore_workspace_create(parent, 5));
    lv_obj_t * isolated=meshcore_workspace_create(parent,0);
    lv_obj_t * external=meshcore_radar_create(parent);
    CHECK(isolated && external);
    meshcore_workspace_set_radar(isolated,external);
    CHECK(meshcore_workspace_radar(isolated)==NULL);
    lv_obj_delete(isolated);
    meshcore_radar_snapshot_t untouched;
    CHECK(meshcore_radar_snapshot(external,&untouched));
    lv_obj_delete(external);
    CHECK(timer_count()==timers);
    for (unsigned int i = 0; i < 30; ++i) {
        now = UINT32_MAX - 500;
        lv_obj_t *w = meshcore_workspace_create(parent, 0);
        CHECK(w);
        meshcore_workspace_snapshot_t s;
        CHECK(meshcore_workspace_snapshot(w, &s) && !s.running && s.typed_characters == 0);
        meshcore_workspace_set_active(w, true);
        advance(48);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.typed_characters == 1 && s.cards[0] == 0);
        advance(64);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[0] > 0 && s.cards[1] == 0 && s.cards[2] == 0);
        advance(176);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[1] > 0 && s.cards[2] == 0);
        advance(160);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[2] > 0);
        advance(320);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[0] == 1000 && s.cards[1] < 1000);
        advance(432);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[2] == 1000 && s.typed_characters == 18);
        CHECK(find_text(w, "NETWORK / OVERVIEW"));
        lv_obj_t *title = find_text(w, "ACCUEIL");
        CHECK(title && lv_obj_get_style_opa(title, 0) == 255);
        CHECK(lv_obj_get_style_opa(meshcore_workspace_body(w), 0) == 255);
        meshcore_workspace_set_active(w, false);
        uint32_t frozen = s.elapsed_ms;
        advance(2000);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.elapsed_ms == frozen);
        meshcore_workspace_set_active(w, true);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.elapsed_ms == 0 && !s.cards[0]);
        advance(528);
        CHECK(meshcore_workspace_snapshot(w,&s) && !s.cursor_visible);
        advance(528);
        CHECK(meshcore_workspace_snapshot(w,&s) && s.cursor_visible);
        advance(300);
        meshcore_workspace_replay(w);
        advance(50);
        lv_obj_delete(w);
        CHECK(timer_count() == timers);
        advance(2000);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    now = UINT32_MAX - 1500; /* Settle across the tick wrap as well. */
    check_settled(d, parent);
    CHECK(timer_count() == timers);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_display_delete(d);
    lv_deinit();
    puts("Workspace: terminal, staggered reveals, restart, tick wrap and deletion passed");
    return EXIT_SUCCESS;
}
