#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "simulator.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_typography.h"
#include "font_samples.h"

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s (SDL: %s)\n", __FILE__, __LINE__, #expr, SDL_GetError()); \
    exit(EXIT_FAILURE); \
} } while(0)

static void pump_events(void)
{
    /* Let both SDL's event timer and LVGL's input read timer run. */
    for(unsigned int frame = 0; frame < 5; ++frame) {
        SDL_Delay(10);
        lv_timer_handler();
    }
}

static void click_button(SDL_Window * window, lv_obj_t * button, float zoom)
{
    lv_area_t area;
    lv_obj_get_coords(button, &area);
    SDL_Event event = {0};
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
            SDL_Delay(10);
            lv_timer_handler();
        }
        lv_refr_now(display);
        for(unsigned int tab = 0; tab < MESHCORE_TAB_COUNT; ++tab) {
            lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)tab);
            CHECK(button != NULL);
            click_button(window, button, zooms[i]);
            CHECK(lv_tabview_get_tab_active(navigation) == tab);
            lv_refr_now(display);
        }
        int width, height;
        SDL_GetWindowSize(window, &width, &height);
        CHECK(width == (int)(1280 * zooms[i]));
        CHECK(height == (int)(720 * zooms[i]));
        CHECK(lv_display_get_horizontal_resolution(display) == 1280);
        CHECK(lv_display_get_vertical_resolution(display) == 720);
        CHECK(lv_sdl_window_get_zoom(display) == zooms[i]);
        check_french_rendering(display);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    lv_deinit();
    SDL_Quit();
    puts("SDL: logical 1280x720, window zoom and rendering passed");
    return EXIT_SUCCESS;
}
