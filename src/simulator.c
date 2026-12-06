#include "simulator.h"
#include "simulator_input.h"
#include "hal/hal.h"

lv_display_t * meshcore_simulator_create_sized(int32_t width, int32_t height, float zoom)
{
    /* Exact factors keep both window dimensions integral. Reject NaN too. */
    if(zoom != 1.0f && zoom != 0.75f && zoom != 0.5f) {
        LV_LOG_ERROR("Unsupported simulator zoom");
        return NULL;
    }
    if(width < 160 || height < 160 || width > 4096 || height > 4096 || width % 4 != 0 || height % 4 != 0) {
        LV_LOG_ERROR("Unsupported simulator size");
        return NULL;
    }
    lv_display_t * display = sdl_hal_init(width, height);
    if(display == NULL) return NULL;
    lv_sdl_window_set_resizeable(display, false);
    lv_sdl_window_set_zoom(display, zoom);
    /* Wheel under the pointer, Escape, no Tab walk (simulator_input.h). */
    if(!meshcore_simulator_input_attach(display)) {
        LV_LOG_ERROR("Cannot attach the simulator input");
        return NULL;
    }
    return display;
}

lv_display_t * meshcore_simulator_create(float zoom)
{
    return meshcore_simulator_create_sized(MESHCORE_SIMULATOR_WIDTH, MESHCORE_SIMULATOR_HEIGHT, zoom);
}

bool meshcore_simulator_parse_size(const char * text, int32_t * width, int32_t * height)
{
    if(text == NULL || width == NULL || height == NULL) return false;
    long w = 0, h = 0;
    const char * p = text;
    while(*p >= '0' && *p <= '9' && w < 100000) w = w * 10 + (*p++ - '0');
    if(p == text || (*p != 'x' && *p != 'X')) return false;
    const char * q = ++p;
    while(*p >= '0' && *p <= '9' && h < 100000) h = h * 10 + (*p++ - '0');
    if(p == q || *p != '\0') return false;
    *width = (int32_t)w;
    *height = (int32_t)h;
    return true;
}

bool meshcore_simulator_parse_zoom(const char * text, float * zoom)
{
    if(text == NULL || zoom == NULL) return false;
    if(strcmp(text, "1") == 0 || strcmp(text, "1.0") == 0) *zoom = 1.0f;
    else if(strcmp(text, "0.75") == 0) *zoom = 0.75f;
    else if(strcmp(text, "0.5") == 0) *zoom = 0.5f;
    else return false;
    return true;
}
