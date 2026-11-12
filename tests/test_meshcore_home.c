#include "ui_test_helpers.h"
#include "ui/meshcore_home.h"
#include "ui/meshcore_radar.h"
#include "ui/meshcore_typography.h"

static void check_layout(int32_t width, int32_t height)
{
    lv_display_t * display = lv_display_create(width, height);
    CHECK(display != NULL);
    lv_obj_t * parent = lv_display_get_screen_active(display);
    CHECK(parent != NULL);
    unsigned int timers = timer_count();
    for(unsigned int i = 0; i < 100; ++i) {
        lv_obj_t * home = meshcore_home_create(parent);
        CHECK(home != NULL);
        lv_obj_update_layout(home);
        CHECK(lv_obj_get_width(home) == width && lv_obj_get_height(home) == height);
        CHECK(lv_color_eq(lv_obj_get_style_bg_color(home, 0), lv_color_hex(0x0B0B10)));
        CHECK(!lv_obj_is_scrollable(home));
        CHECK(timer_count() == timers + 1);
        lv_obj_t * title = find_text(home, "MeshCore T5");
        CHECK(title != NULL);
        lv_obj_t * mode = find_text(home, "MODE // SIMULATION");
        CHECK(mode != NULL && find_text(home, "SCAN // ACTIVE") != NULL);
        CHECK(find_text(home, "NODES // 05") != NULL && find_text(home, "MAP // OFFLINE") != NULL);
        lv_obj_t * telemetry = lv_obj_get_parent(mode);
        CHECK(lv_obj_get_style_border_width(telemetry, 0) == 0);
        CHECK(lv_obj_get_style_bg_opa(telemetry, 0) == LV_OPA_TRANSP);
        CHECK(lv_obj_get_child_count(telemetry) == 4);
        CHECK(lv_obj_get_style_text_font(mode, 0) == meshcore_typography_body());
        CHECK(find_text(home, "MODE LOCAL") == NULL);
        CHECK(lv_obj_get_style_text_font(title, 0) == (width < 640 ? meshcore_typography_section() : meshcore_typography_title()));
        CHECK(lv_color_eq(lv_obj_get_style_text_color(title, 0), lv_color_hex(0xA855F7)));
        lv_obj_t * radar = meshcore_home_get_radar(home);
        CHECK(radar != NULL);
        CHECK(lv_obj_get_width(radar) >= 200 && lv_obj_get_height(radar) >= 150);
        check_tree(home);
        meshcore_radar_snapshot_t state;
        CHECK(meshcore_radar_snapshot(radar, &state) && state.node_count == 5 && !state.running);
        lv_obj_delete(home);
        CHECK(timer_count() == timers);
        CHECK(lv_obj_get_child_count(parent) == 0);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    CHECK(meshcore_home_create(parent) != NULL);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    CHECK(meshcore_home_create(NULL) == NULL);
    unsigned int timers = timer_count();
    check_layout(320, 480);
    check_layout(1280, 720);
    CHECK(timer_count() == timers);
    lv_deinit();
    puts("Dashboard: responsive bounds, typography, simulation labels and lifetime passed");
    return EXIT_SUCCESS;
}
