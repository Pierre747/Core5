/* Rendering cost of each CORE5 page, independent of the hardware.
 *
 * Builds the navigation on a headless 1280x720 RGB565 display (partial
 * rendering, as on the Tab5), lets each page run for a few simulated
 * seconds at 30 frames per second, and reports per page:
 * - the pixels LVGL redraws each second (what the Tab5 must render, turn by
 *   90° and copy), and as a share of the screen;
 * - the largest redraw in one frame;
 * - the CPU time this computer spent rendering, per second of animation.
 * The Tab5 renders in software, many times slower than a desktop: the pixel
 * counts are what to compare between versions.
 *
 * Usage: render_profile [seconds per page] [still] [app]
 * "still": no animations, as on the Tab5.
 * "app": also what the Tab5 firmware starts around the pages (device
 * settings, simulated mesh bound to the pages), to see their CPU cost. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "lvgl/lvgl.h"
#include "ui/meshcore_motion.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_sim_driver.h"
#include <string.h>

#define WIDTH 1280
#define HEIGHT 720

static uint32_t now;
static uint64_t pixels, frames_with_pixels, areas;
static uint32_t frame_pixels, frame_max;

static uint32_t clock_now(void)
{
    return now;
}

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *map)
{
    (void)map;
    uint32_t n = (uint32_t)lv_area_get_size(area);
    pixels += n;
    frame_pixels += n;
    ++areas;
    lv_display_flush_ready(display);
}

static uint32_t count_objects(lv_obj_t *obj)
{
    uint32_t n = 1;
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i)
        n += count_objects(lv_obj_get_child(obj, (int32_t)i));
    return n;
}

static void run(const char *name, double duration)
{
    pixels = frames_with_pixels = areas = 0;
    frame_max = 0;
    double cpu = 0.0;
    unsigned int steps = (unsigned int)(duration * 1000.0 / 33.0);
    for (unsigned int i = 0; i < steps; ++i) {
        now += 33;
        frame_pixels = 0;
        double t0 = seconds();
        lv_timer_handler();
        cpu += seconds() - t0;
        if (frame_pixels > 0)
            ++frames_with_pixels;
        if (frame_pixels > frame_max)
            frame_max = frame_pixels;
    }
    double per_s = (double)pixels / duration;
    printf("%-9s %10.0f px/s  %5.1f screens/s  %5.1f frames/s drawn  max %3.0f %% of the screen  %6.1f ms CPU/s\n",
           name, per_s, per_s / (WIDTH * HEIGHT), (double)frames_with_pixels / duration,
           100.0 * frame_max / (WIDTH * HEIGHT), 1000.0 * cpu / duration);
}

int main(int argc, char **argv)
{
    double duration = argc > 1 ? atof(argv[1]) : 5.0;
    if (duration <= 0.0)
        duration = 5.0;
    lv_init();
    lv_tick_set_cb(clock_now);
    meshcore_motion_set_animated(!(argc > 2 && strcmp(argv[2], "still") == 0));
    lv_display_t *display = lv_display_create(WIDTH, HEIGHT);
    size_t bytes = (size_t)WIDTH * HEIGHT * 2;
    void *a = malloc(bytes), *b = malloc(bytes);
    if (display == NULL || a == NULL || b == NULL)
        return EXIT_FAILURE;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, a, b, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    bool app = argc > 3 && strcmp(argv[3], "app") == 0;
    if (app)
        meshcore_device_attach(display);
    lv_obj_t *navigation = meshcore_navigation_create(lv_display_get_screen_active(display));
    if (navigation == NULL)
        return EXIT_FAILURE;
    static meshcore_model_t model;
    static meshcore_sim_t sim;
    static meshcore_sim_driver_t driver;
    if (app) {
        meshcore_model_init(&model);
        if (!meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 1) || !meshcore_sim_driver_start(&driver, &sim) ||
            !meshcore_navigation_bind_model(navigation, &model))
            return EXIT_FAILURE;
    }
    static const char *const names[] = {"Accueil", "Messages", "Contacts", "Carte", "Options"};
    lv_obj_t *content = lv_tabview_get_content(navigation);
    printf("Objects: %u in the whole interface", (unsigned)count_objects(lv_display_get_screen_active(display)));
    for (unsigned int tab = 0; tab < MESHCORE_TAB_COUNT && tab < lv_obj_get_child_count(content); ++tab)
        printf(", %s %u", names[tab], (unsigned)count_objects(lv_obj_get_child(content, (int32_t)tab)));
    printf("\n");
    printf("Page change (the first second after selecting the page):\n");
    for (unsigned int tab = 0; tab < MESHCORE_TAB_COUNT; ++tab) {
        meshcore_navigation_select(navigation, (tab + 1) % MESHCORE_TAB_COUNT);
        now += 2000;
        lv_timer_handler();
        meshcore_navigation_select(navigation, tab);
        run(names[tab], 1.0);
    }
    printf("Page left alone (%.0f s):\n", duration);
    for (unsigned int tab = 0; tab < MESHCORE_TAB_COUNT; ++tab) {
        meshcore_navigation_select(navigation, tab);
        now += 2000; /* the page change settles */
        lv_timer_handler();
        run(names[tab], duration);
    }
    lv_obj_delete(navigation);
    lv_display_delete(display);
    free(a);
    free(b);
    lv_deinit();
    return EXIT_SUCCESS;
}
