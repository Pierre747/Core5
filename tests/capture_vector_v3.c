#include "simulator.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_workspace.h"
#include "app/meshcore_sim.h"
#include "ui_test_helpers.h"
#include <SDL.h>
static uint32_t now;
static uint32_t clock_now(void) { return now; }
static void advance(uint32_t target)
{
    while (now < target) {
        now += LV_MIN(8U, target - now);
        lv_timer_handler();
    }
}
static void save(lv_display_t *display, const char *directory, const char *name)
{
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/%s.bmp", directory, name);
    CHECK(n > 0 && (size_t)n < sizeof(path));
    lv_refr_now(display);
    lv_draw_buf_t *b = lv_display_get_buf_active(display);
    CHECK(b && b->header.cf == LV_COLOR_FORMAT_RGB565);
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(b->data, 1280, 720, 16, (int)b->header.stride,
                                                              SDL_PIXELFORMAT_RGB565);
    CHECK(surface);
    CHECK(SDL_SaveBMP(surface, path) == 0);
    SDL_FreeSurface(surface);
}
int main(int argc, char **argv)
{
    CHECK(argc == 2);
    lv_init();
    lv_display_t *d = meshcore_simulator_create(1);
    CHECK(d);
    lv_tick_set_cb(clock_now);
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(d));
    CHECK(nav);
    /* Fixed, reproducible status bar: simulated scenario A at 14:32. */
    static meshcore_model_t model;
    static meshcore_sim_t sim;
    meshcore_model_init(&model);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 1));
    CHECK(meshcore_sim_set_wall_clock(&sim, 14 * 60 + 32));
    CHECK(meshcore_navigation_bind_model(nav, &model));
    /* Remove the simulator cursor from comparison captures. */
    for (lv_indev_t *input = lv_indev_get_next(NULL); input; input = lv_indev_get_next(input))
        if (lv_indev_get_type(input) == LV_INDEV_TYPE_POINTER) {
            lv_obj_t *cursor = lv_indev_get_cursor(input);
            if (cursor)
                lv_obj_set_hidden(cursor, true);
            lv_indev_set_cursor(input, NULL);
        }
    lv_obj_t *screen = lv_display_get_screen_active(d);
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t *child = lv_obj_get_child(screen, (int32_t)i);
        if (child != nav)
            lv_obj_set_hidden(child, true);
    }
    static const uint32_t times[] = {0, 250, 500, 800, 1200, 2800};
    static const char *const names[] = {"native-0000", "native-0250", "native-0500",
                                        "native-0800", "native-1200", "native"};
    for (unsigned int i = 0; i < 6; ++i) {
        advance(times[i]);
        save(d, argv[1], names[i]);
    }
    for (unsigned int i = 1; i < 5; ++i) {
        CHECK(meshcore_navigation_select(nav, i));
        advance(now + 1400);
        static const char *const pages[] = {"home", "messages", "contacts", "map", "settings"};
        save(d, argv[1], pages[i]);
    }
    lv_obj_delete(nav);
    advance(now + 2000);
    lv_deinit();
    SDL_Quit();
    return EXIT_SUCCESS;
}
