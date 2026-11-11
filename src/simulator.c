#include "simulator.h"
#include "hal/hal.h"

lv_display_t * meshcore_simulator_create(float zoom)
{
    /* Exact factors keep both window dimensions integral. Reject NaN too. */
    if(zoom != 1.0f && zoom != 0.75f && zoom != 0.5f) {
        LV_LOG_ERROR("Unsupported simulator zoom");
        return NULL;
    }
    lv_display_t * display = sdl_hal_init(MESHCORE_SIMULATOR_WIDTH, MESHCORE_SIMULATOR_HEIGHT);
    if(display == NULL) return NULL;
    lv_sdl_window_set_resizeable(display, false);
    lv_sdl_window_set_zoom(display, zoom);
    return display;
}
