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
        lv_obj_t *title = find_text(w, "RADAR SYSTEM");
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
    lv_display_delete(d);
    lv_deinit();
    puts("Workspace: terminal, staggered reveals, restart, tick wrap and deletion passed");
    return EXIT_SUCCESS;
}
