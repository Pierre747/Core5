#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "simulator.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_typography.h"
#include "ui/meshcore_home.h"
#include "ui/meshcore_radar.h"
#include "font_samples.h"

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s (SDL: %s)\n", __FILE__, __LINE__, #expr, SDL_GetError()); \
    exit(EXIT_FAILURE); \
} } while(0)

static uint32_t test_tick;
static uint32_t simulated_clock(void) { return test_tick; }

static void pump_events(void)
{
    /* Let both SDL's event timer and LVGL's input read timer run. */
    for(unsigned int frame = 0; frame < 5; ++frame) {
        test_tick += 10;
        lv_timer_handler();
    }
}

static uint32_t framebuffer_hash(lv_display_t * display)
{
    lv_draw_buf_t * buffer = lv_display_get_buf_active(display);
    CHECK(buffer != NULL && buffer->data != NULL);
    uint32_t hash = 2166136261U;
    for(uint32_t i = 0; i < buffer->data_size; ++i) hash = (hash ^ buffer->data[i]) * 16777619U;
    return hash;
}

static lv_area_t radar_bounds;
static bool measure_invalidations;
static unsigned int invalidations;

static void check_invalidation(lv_event_t * event)
{
    if(!measure_invalidations) return;
    const lv_area_t * area = lv_event_get_param(event);
    CHECK(area != NULL);
    CHECK(area->x1 >= radar_bounds.x1 && area->x2 <= radar_bounds.x2);
    CHECK(area->y1 >= radar_bounds.y1 && area->y2 <= radar_bounds.y2);
    ++invalidations;
}

static int compare_double(const void * left, const void * right)
{
    double a = *(const double *)left, b = *(const double *)right;
    return (a > b) - (a < b);
}

static void benchmark_radar(lv_display_t * display, lv_obj_t * navigation, float zoom)
{
    CHECK(meshcore_navigation_select(navigation, MESHCORE_TAB_HOME));
    lv_obj_t * radar = meshcore_home_get_radar(meshcore_navigation_get_home(navigation));
    CHECK(radar != NULL);
    test_tick += 500; lv_timer_handler(); lv_refr_now(display);
    uint32_t before = framebuffer_hash(display);
    meshcore_radar_snapshot_t first, last;
    CHECK(meshcore_radar_snapshot(radar, &first) && first.running);
    /* V3 also animates the shared field, so invalidations span navigation. */
    lv_obj_get_coords(navigation, &radar_bounds);
    invalidations = 0;
    measure_invalidations = true;
    double times[60];
    Uint64 frequency = SDL_GetPerformanceFrequency();
    CHECK(frequency > 0);
    for(size_t i = 0; i < sizeof(times) / sizeof(times[0]); ++i) {
        Uint64 begin = SDL_GetPerformanceCounter();
        test_tick += MESHCORE_RADAR_PERIOD_MS;
        lv_timer_handler();
        times[i] = (double)(SDL_GetPerformanceCounter() - begin) * 1000.0 / (double)frequency;
    }
    measure_invalidations = false;
    CHECK(invalidations >= 60);
    lv_refr_now(display);
    CHECK(framebuffer_hash(display) != before);
    CHECK(meshcore_radar_snapshot(radar, &last) && last.updates == first.updates + 60);
    qsort(times, 60, sizeof(times[0]), compare_double);
    printf("Radar zoom %.2f: 60 frames, p50 %.3f ms, p95 %.3f ms, max %.3f ms (budget %u ms)\n",
           (double)zoom, times[30], times[57], times[59], MESHCORE_RADAR_PERIOD_MS);
}

static void save_preview(lv_display_t * display, const char * name)
{
    const char * directory = getenv("MESHCORE_PREVIEW_DIR");
    if(directory == NULL) return;
    char path[512];
    int length = snprintf(path, sizeof(path), "%s/%s.bmp", directory, name);
    CHECK(length > 0 && (size_t)length < sizeof(path));
    lv_refr_now(display);
    lv_draw_buf_t * buffer = lv_display_get_buf_active(display);
    CHECK(buffer != NULL && buffer->header.cf == LV_COLOR_FORMAT_RGB565);
    SDL_Surface * surface = SDL_CreateRGBSurfaceWithFormatFrom(buffer->data, 1280, 720,
        16, (int)buffer->header.stride, SDL_PIXELFORMAT_RGB565);
    CHECK(surface != NULL);
    CHECK(SDL_SaveBMP(surface, path) == 0);
    SDL_FreeSurface(surface);
}

static uint32_t annulus_hash(lv_display_t * display, lv_point_t center)
{
    lv_draw_buf_t * buffer = lv_display_get_buf_active(display);
    CHECK(buffer != NULL && buffer->data != NULL);
    uint8_t size = lv_color_format_get_size((lv_color_format_t)buffer->header.cf);
    CHECK(size > 0);
    uint32_t hash = 2166136261U;
    for(int32_t y = -28; y <= 28; ++y) {
        for(int32_t x = -28; x <= 28; ++x) {
            int32_t distance = x*x + y*y;
            if(distance < 81 || distance > 784) continue; /* Exclude core and halo. */
            CHECK(center.x + x >= 0 && center.y + y >= 0);
            size_t offset = (size_t)(center.y + y) * buffer->header.stride + (size_t)(center.x + x) * size;
            CHECK(offset + size <= buffer->data_size);
            for(uint8_t b = 0; b < size; ++b) hash = (hash ^ buffer->data[offset + b]) * 16777619U;
        }
    }
    return hash;
}

static void check_detection_rendering(lv_display_t * display, lv_obj_t * navigation)
{
    CHECK(meshcore_navigation_select(navigation, MESHCORE_TAB_MAP));
    lv_obj_t * radar = meshcore_radar_create(lv_display_get_screen_active(display));
    CHECK(radar != NULL);
    lv_obj_set_size(radar, 400, 400);
    lv_obj_set_pos(radar, 64, 64);
    lv_obj_update_layout(radar);
    const meshcore_radar_node_t node = {0,500};
    CHECK(meshcore_radar_set_nodes(radar, &node, 1));
    meshcore_radar_set_active(radar, true);
    test_tick += 3000; lv_timer_handler();
    test_tick += 600; lv_timer_handler();
    meshcore_radar_set_active(radar, false);
    meshcore_radar_echo_snapshot_t echo;
    CHECK(meshcore_radar_echo_snapshot(radar, 0, &echo) && echo.active && echo.wave_opacity > 0);
    lv_area_t area;
    lv_obj_get_coords(radar, &area);
    lv_point_t point = {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2 + 91};
    lv_refr_now(display);
    uint32_t with_wave = annulus_hash(display, point);
    save_preview(display, "echo-wave");
    CHECK(meshcore_radar_set_nodes(radar, NULL, 0));
    lv_refr_now(display);
    CHECK(annulus_hash(display, point) != with_wave);
    /* Same scene/beam, expired echo: the outer ring must disappear completely. */
    CHECK(meshcore_radar_set_nodes(radar, &node, 1));
    meshcore_radar_set_active(radar, true);
    test_tick += 11400; lv_timer_handler();
    test_tick += MESHCORE_RADAR_ECHO_MS; lv_timer_handler();
    meshcore_radar_set_active(radar, false);
    CHECK(meshcore_radar_echo_snapshot(radar, 0, &echo) && !echo.active);
    lv_refr_now(display);
    uint32_t expired = annulus_hash(display, point);
    CHECK(meshcore_radar_set_nodes(radar, NULL, 0));
    lv_refr_now(display);
    CHECK(annulus_hash(display, point) == expired);
    lv_obj_delete(radar);
    CHECK(meshcore_navigation_select(navigation, MESHCORE_TAB_HOME));
}

static void click_button(SDL_Window * window, lv_obj_t * button, float zoom)
{
    lv_area_t area;
    lv_obj_get_coords(button, &area);
    SDL_Event event;
    memset(&event, 0, sizeof(event)); /* {0} would clear only the first member (GCC 15) */
    event.type = SDL_MOUSEBUTTONDOWN;
    event.button.windowID = SDL_GetWindowID(window);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.state = SDL_PRESSED;
    event.button.x = (int)((float)(area.x1 + area.x2) * zoom / 2.0f);
    event.button.y = (int)((float)(area.y1 + area.y2) * zoom / 2.0f);
    CHECK(SDL_PushEvent(&event) == 1);
    pump_events();
    event.type = SDL_MOUSEBUTTONUP;
    event.button.state = SDL_RELEASED;
    CHECK(SDL_PushEvent(&event) == 1);
    pump_events();
}

static void check_french_rendering(lv_display_t * display)
{
    const lv_font_t * fonts[] = {
        meshcore_typography_title(), meshcore_typography_section(),
        meshcore_typography_body(), meshcore_typography_navigation(1280),
        meshcore_typography_navigation(320),
    };
    lv_obj_t * label = lv_label_create(lv_display_get_screen_active(display));
    CHECK(label != NULL);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x0B0B10), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(label, 0, 0);
    lv_obj_set_style_text_letter_space(label, 0, 0);
    lv_obj_center(label);
    for(size_t f = 0; f < sizeof(fonts) / sizeof(fonts[0]); ++f) {
        lv_obj_set_style_text_font(label, fonts[f], 0);
        for(size_t sample = 0; sample < sizeof(font_samples) / sizeof(font_samples[0]); ++sample) {
            lv_label_set_text_static(label, font_samples[sample]);
            lv_obj_update_layout(label);
            lv_area_t area;
            lv_obj_get_coords(label, &area);
            CHECK(area.x1 >= 0 && area.x2 < 1280 && area.y1 >= 0 && area.y2 < 720);
            lv_refr_now(display);
            /* Inspect the actual logical SDL framebuffer after software drawing.
             * White ink is unique to this test label; UI text is purple/gray. */
            lv_draw_buf_t * buffer = lv_display_get_buf_active(display);
            CHECK(buffer != NULL && buffer->data != NULL);
            lv_color_format_t format = (lv_color_format_t)buffer->header.cf;
            CHECK(format == LV_COLOR_FORMAT_RGB565 || format == LV_COLOR_FORMAT_RGB888 ||
                  format == LV_COLOR_FORMAT_XRGB8888 || format == LV_COLOR_FORMAT_ARGB8888);
            uint8_t pixel_size = lv_color_format_get_size(format);
            unsigned int ink = 0;
            for(int32_t y = area.y1; y <= area.y2; ++y) {
                for(int32_t x = area.x1; x <= area.x2; ++x) {
                    size_t offset = (size_t)y * buffer->header.stride + (size_t)x * pixel_size;
                    CHECK(offset + pixel_size <= buffer->data_size);
                    lv_color_t pixel;
                    if(format == LV_COLOR_FORMAT_RGB565) {
                        lv_color16_t packed;
                        memcpy(&packed, buffer->data + offset, sizeof(packed));
                        pixel = lv_color16_to_color(packed);
                    }
                    else if(format == LV_COLOR_FORMAT_RGB888) {
                        memcpy(&pixel, buffer->data + offset, sizeof(pixel));
                    }
                    else {
                        lv_color32_t packed;
                        memcpy(&packed, buffer->data + offset, sizeof(packed));
                        pixel = lv_color_make(packed.red, packed.green, packed.blue);
                    }
                    if(pixel.red > 200 && pixel.green > 200 && pixel.blue > 200) ++ink;
                }
            }
            CHECK(ink > 0);
        }
    }
    lv_obj_delete(label);
}

int main(void)
{
    lv_init();
    CHECK(meshcore_simulator_create(0.0f) == NULL);
    lv_display_t * display = meshcore_simulator_create(1.0f);
    CHECK(display != NULL);
    test_tick = lv_tick_get();
    lv_tick_set_cb(simulated_clock);
    CHECK(lv_display_add_event_cb(display, check_invalidation, LV_EVENT_INVALIDATE_AREA, NULL) != NULL);
    lv_obj_t * navigation = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(navigation != NULL);
    SDL_Window * window = lv_sdl_window_get_window(display);
    CHECK(window != NULL);
    CHECK((SDL_GetWindowFlags(window) & SDL_WINDOW_RESIZABLE) == 0);
    const float zooms[] = {1.0f, 0.75f, 0.5f};
    for(size_t i = 0; i < sizeof(zooms) / sizeof(zooms[0]); ++i) {
        lv_sdl_window_set_zoom(display, zooms[i]);
        /* Process delayed window events as well as rendering a full frame. */
        for(unsigned int frame = 0; frame < 3; ++frame) {
            test_tick += 10;
            lv_timer_handler();
        }
        lv_refr_now(display);
        for(unsigned int tab = 0; tab < MESHCORE_TAB_COUNT; ++tab) {
            lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)tab);
            CHECK(button != NULL);
            click_button(window, button, zooms[i]);
            CHECK(lv_tabview_get_tab_active(navigation) == tab);
            lv_refr_now(display);
            if(i == 0 && tab == MESHCORE_TAB_MAP) save_preview(display, "map");
            if(i == 0 && tab == MESHCORE_TAB_SETTINGS) save_preview(display, "settings");
            meshcore_radar_snapshot_t state;
            CHECK(meshcore_radar_snapshot(meshcore_home_get_radar(meshcore_navigation_get_home(navigation)), &state));
            CHECK(state.running == (tab == MESHCORE_TAB_HOME));
        }
        int width, height;
        SDL_GetWindowSize(window, &width, &height);
        CHECK(width == (int)(1280 * zooms[i]));
        CHECK(height == (int)(720 * zooms[i]));
        CHECK(lv_display_get_horizontal_resolution(display) == 1280);
        CHECK(lv_display_get_vertical_resolution(display) == 720);
        CHECK(lv_sdl_window_get_zoom(display) == zooms[i]);
        check_french_rendering(display);
        benchmark_radar(display, navigation, zooms[i]);
        if(i == 0) save_preview(display, "home");
        check_detection_rendering(display, navigation);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    lv_deinit();
    SDL_Quit();
    puts("SDL: logical 1280x720, window zoom and rendering passed");
    return EXIT_SUCCESS;
}
