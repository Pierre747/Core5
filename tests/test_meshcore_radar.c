#include "ui_test_helpers.h"
#include "ui/meshcore_radar.h"

static uint32_t now;
static uint32_t clock_now(void) { return now; }
static void advance(uint32_t elapsed) { now += elapsed; lv_timer_handler(); }

static meshcore_radar_echo_snapshot_t echo_at(lv_obj_t * radar, size_t index)
{
    meshcore_radar_echo_snapshot_t echo;
    CHECK(meshcore_radar_echo_snapshot(radar, index, &echo));
    return echo;
}

static void check_detections(lv_obj_t * screen)
{
    unsigned int timers = timer_count();
    lv_obj_t * radar = meshcore_radar_create(screen);
    CHECK(radar != NULL);
    lv_obj_set_size(radar, 240, 240);
    lv_obj_update_layout(radar);
    const meshcore_radar_node_t quadrants[] = {{500,0}, {0,500}, {-500,0}, {0,-500}};
    CHECK(meshcore_radar_set_nodes(radar, quadrants, 4));
    CHECK(!meshcore_radar_echo_snapshot(NULL, 0, NULL));
    CHECK(!meshcore_radar_echo_snapshot(radar, 0, NULL));
    meshcore_radar_echo_snapshot_t echo, earlier;
    CHECK(!meshcore_radar_echo_snapshot(radar, 4, &echo));
    CHECK(!meshcore_radar_echo_snapshot(radar, SIZE_MAX, &echo));
    for(size_t i = 0; i < 4; ++i) {
        echo = echo_at(radar, i);
        CHECK(!echo.active && echo.detections == 0 && echo.brightness <= 16 && echo.wave_opacity == 0);
    }
    meshcore_radar_set_active(radar, true);
    advance(40);
    earlier = echo_at(radar, 0);
    CHECK(earlier.active && earlier.detections == 1 && earlier.age_ms == 40);
    CHECK(earlier.brightness > 230 && earlier.wave_opacity > 0);
    CHECK(echo_at(radar, 1).detections == 0);
    advance(400);
    echo = echo_at(radar, 0);
    CHECK(echo.detections == 1 && echo.age_ms == 440);
    CHECK(echo.brightness < earlier.brightness && echo.wave_opacity < earlier.wave_opacity);
    CHECK(echo.wave_progress > earlier.wave_progress);
    meshcore_radar_set_active(radar, false);
    earlier = echo;
    advance(5000);
    echo = echo_at(radar, 0);
    CHECK(echo.age_ms == earlier.age_ms && echo.brightness == earlier.brightness);
    CHECK(echo.wave_progress == earlier.wave_progress && echo.detections == earlier.detections);
    meshcore_radar_set_active(radar, true);
    advance(40);
    CHECK(echo_at(radar, 0).age_ms == 480); /* No catch-up while hidden. */
    advance(1320);
    echo = echo_at(radar, 0);
    CHECK(!echo.active && echo.age_ms == MESHCORE_RADAR_ECHO_MS);
    CHECK(echo.brightness <= 16 && echo.wave_opacity == 0);
    advance(1200); /* Precisely cross the 90-degree node at 3000 ms. */
    echo = echo_at(radar, 1);
    CHECK(echo.active && echo.age_ms == 0 && echo.detections == 1);
    CHECK(echo.brightness == 255 && echo.wave_opacity == 110 && echo.wave_progress == 0);
    CHECK(echo_at(radar, 2).detections == 0);
    advance(40);
    CHECK(echo_at(radar, 1).detections == 1); /* No repeated hit behind the ray. */
    advance(MESHCORE_RADAR_REVOLUTION_MS);
    echo = echo_at(radar, 1);
    CHECK(echo.age_ms == 40 && echo.detections == 2);
    CHECK(echo_at(radar, 2).detections == 1 && echo_at(radar, 3).detections == 1);
    advance(8960); /* Cross 360 -> 0 exactly, without missing or double counting. */
    echo = echo_at(radar, 0);
    CHECK(echo.age_ms == 0 && echo.detections == 3);
    advance(2 * MESHCORE_RADAR_REVOLUTION_MS + 600);
    echo = echo_at(radar, 0);
    CHECK(echo.detections == 5 && echo.age_ms == 600);
    CHECK(echo.wave_progress == 500 && echo.wave_opacity > 0);
    CHECK(echo_at(radar, 1).wave_opacity == 0); /* Old crossings do not flash late. */
    const meshcore_radar_node_t invalid = {1001,0};
    CHECK(!meshcore_radar_set_nodes(radar, &invalid, 1));
    CHECK(echo_at(radar, 0).detections == 5 && echo_at(radar, 0).age_ms == 600);
    meshcore_radar_set_active(radar, false);
    now = UINT32_MAX - 20;
    meshcore_radar_set_active(radar, true);
    advance(40);
    CHECK(echo_at(radar, 0).age_ms == 640); /* Envelope survives clock wrap too. */
    CHECK(meshcore_radar_set_nodes(radar, &quadrants[1], 1));
    CHECK(!echo_at(radar, 0).active && echo_at(radar, 0).detections == 0);
    advance(2360);
    CHECK(echo_at(radar, 0).age_ms == 0);
    advance(MESHCORE_RADAR_WAVE_MS);
    echo = echo_at(radar, 0);
    CHECK(echo.active && echo.wave_opacity == 0 && echo.wave_progress == 1000);
    advance(MESHCORE_RADAR_ECHO_MS - MESHCORE_RADAR_WAVE_MS);
    CHECK(!echo_at(radar, 0).active);
    const meshcore_radar_node_t center = {0,0};
    CHECK(meshcore_radar_set_nodes(radar, &center, 1)); /* No atan2(0,0). */
    advance(7200);
    CHECK(echo_at(radar, 0).detections == 1 && echo_at(radar, 0).age_ms == 0);
    lv_obj_delete(radar); /* Destroy with a live detection wave. */
    CHECK(timer_count() == timers);
    advance(2000);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    CHECK(meshcore_radar_create(NULL) == NULL);
    CHECK(!meshcore_radar_snapshot(NULL, NULL));
    unsigned int initial_timers = timer_count();
    lv_display_t * display = lv_display_create(320, 480);
    CHECK(display != NULL);
    lv_display_delete_refr_timer(display);
    lv_obj_t * screen = lv_display_get_screen_active(display);
    unsigned int baseline = timer_count();
    for(unsigned int cycle = 0; cycle < 100; ++cycle) {
        lv_obj_t * radar = meshcore_radar_create(screen);
        CHECK(radar != NULL);
        lv_obj_set_size(radar, 240, 240);
        lv_obj_update_layout(radar);
        CHECK(timer_count() == baseline + 1);
        meshcore_radar_snapshot_t state, previous;
        CHECK(meshcore_radar_snapshot(radar, &state));
        CHECK(!state.running && state.node_count == 5 && state.updates == 0);
        CHECK(!meshcore_radar_snapshot(radar, NULL));
        CHECK(!meshcore_radar_set_nodes(radar, NULL, 1));
        meshcore_radar_node_t invalid[] = {{1001, 0}, {800, 800}};
        CHECK(!meshcore_radar_set_nodes(radar, invalid, MESHCORE_RADAR_MAX_NODES + 1));
        CHECK(!meshcore_radar_set_nodes(radar, invalid, 1));
        CHECK(!meshcore_radar_set_nodes(radar, &invalid[1], 1));
        CHECK(meshcore_radar_snapshot(radar, &state) && state.node_count == 5);
        meshcore_radar_node_t valid[] = {{0,0}, {-500,500}, {1000,0}};
        CHECK(meshcore_radar_set_nodes(radar, valid, 3));
        valid[0].x = 30000; /* Caller storage is not retained. */
        CHECK(meshcore_radar_snapshot(radar, &state) && state.node_count == 3);
        meshcore_radar_set_active(radar, true);
        advance(MESHCORE_RADAR_PERIOD_MS);
        CHECK(meshcore_radar_snapshot(radar, &state));
        CHECK(state.running && state.updates == 1 && state.angle_tenths == 12);
        meshcore_radar_set_active(radar, false);
        previous = state;
        advance(10000);
        CHECK(meshcore_radar_snapshot(radar, &state));
        CHECK(!state.running && state.updates == previous.updates && state.angle_tenths == previous.angle_tenths);
        meshcore_radar_set_active(radar, true);
        advance(MESHCORE_RADAR_PERIOD_MS);
        CHECK(meshcore_radar_snapshot(radar, &state));
        CHECK(state.updates == 2 && state.angle_tenths == 24);
        previous = state;
        advance(MESHCORE_RADAR_REVOLUTION_MS);
        CHECK(meshcore_radar_snapshot(radar, &state) && state.angle_tenths == previous.angle_tenths);
        CHECK(meshcore_radar_set_nodes(radar, NULL, 0));
        CHECK(meshcore_radar_snapshot(radar, &state) && state.node_count == 0);
        meshcore_radar_set_active(radar, false);
        now = UINT32_MAX - 20;
        meshcore_radar_set_active(radar, true);
        advance(40); /* Verify unsigned millisecond-clock wrap. */
        CHECK(meshcore_radar_snapshot(radar, &state) && state.angle_tenths == 36);
        lv_obj_delete(radar);
        CHECK(timer_count() == baseline);
        advance(1000);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    check_detections(screen);
    CHECK(meshcore_radar_create(screen) != NULL);
    lv_display_delete(display);
    CHECK(timer_count() == initial_timers);
    advance(1000);
    lv_deinit();
    puts("Radar: crossings, echo/wave decay, pause/resume, clock wrap, validated nodes and timer cleanup passed");
    return EXIT_SUCCESS;
}
