#include "ui/meshcore_home.h"
#include "ui/meshcore_radar.h"
#include "ui/meshcore_typography.h"
#include "ui/meshcore_workspace.h"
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
static void check_layout(int32_t width, int32_t height)
{
    lv_display_t *d = lv_display_create(width, height);
    CHECK(d);
    lv_display_delete_refr_timer(d);
    lv_obj_t *parent = lv_display_get_screen_active(d);
    unsigned int timers = timer_count();
    for (unsigned int i = 0; i < 50; ++i) {
        lv_obj_t *home = meshcore_home_create(parent);
        CHECK(home);
        CHECK(timer_count() == timers + 2);
        lv_obj_t *title = find_text(home, "ACCUEIL");
        CHECK(title);
        CHECK(lv_obj_get_style_text_font(title, 0) == meshcore_typography_hero(width < 640));
        CHECK(lv_color_eq(lv_obj_get_style_text_color(title, 0), lv_color_hex(0xF3EFFF)));
        CHECK(find_text(home, "AUCUN MODULE") && find_text(home, "OPERATING FREQUENCY"));
        CHECK(find_text(home, "SPREADING FACTOR") && find_text(home, "CODING RATE") && find_text(home, "BANDWIDTH"));
        CHECK(find_text(home, "NODE TELEMETRY") && find_text(home, "LoRa / MESH"));
        lv_obj_t *radar = meshcore_home_get_radar(home);
        CHECK(radar);
        meshcore_radar_snapshot_t r;
        CHECK(meshcore_radar_snapshot(radar, &r) && r.node_count == 5 && !r.running);
        meshcore_home_set_active(home, true);
        advance(1300); /* four cards: the last sweep ends at 1280 ms */
        lv_obj_update_layout(home);
        CHECK(lv_obj_get_width(home) == width && lv_obj_get_height(home) == height);
        CHECK(lv_obj_get_width(radar) > 100 && lv_obj_get_height(radar) > 80);
        check_tree(home);
        meshcore_home_set_active(home, false);
        lv_obj_delete(home);
        CHECK(timer_count() == timers);
        advance(200);
        CHECK(lv_mem_test() == LV_RESULT_OK && lv_obj_get_child_count(parent) == 0);
    }
    CHECK(meshcore_home_create(parent));
    lv_display_delete(d);
    advance(100);
}
int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    CHECK(!meshcore_home_create(NULL));
    unsigned int timers = timer_count();
    check_layout(1280, 720);
    check_layout(320, 480);
    CHECK(timer_count() == timers);
    lv_deinit();
    puts("Vector dashboard: composition, typography, responsive bounds and lifetime passed");
    return EXIT_SUCCESS;
}
