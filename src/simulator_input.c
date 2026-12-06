#include "simulator_input.h"
#include "ui/meshcore_input.h"
#include "ui/meshcore_overlay.h"
#include <math.h>

/* Written by the filter, read by the timer: both run on the LVGL thread
 * (SDL_PollEvent inside LVGL's SDL timer, or SDL_PushEvent from the same
 * thread in tests). */
static lv_display_t *bound;
static lv_timer_t *timer;
static int pointer_x, pointer_y; /* window coordinates */
static float wheel_x, wheel_y;  /* notches not applied yet */
static bool escape;

static void tick(lv_timer_t *t)
{
    (void)t;
    meshcore_simulator_input_service();
}

int meshcore_simulator_input_filter(void *user, SDL_Event *event)
{
    (void)user;
    if (event == NULL)
        return 1;
    switch (event->type) {
    case SDL_MOUSEMOTION:
        pointer_x = event->motion.x;
        pointer_y = event->motion.y;
        return 1;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        pointer_x = event->button.x;
        pointer_y = event->button.y;
        return 1;
    case SDL_MOUSEWHEEL: {
#if SDL_VERSION_ATLEAST(2, 0, 18)
        float x = event->wheel.preciseX, y = event->wheel.preciseY;
#else
        float x = (float)event->wheel.x, y = (float)event->wheel.y;
#endif
        /* The desktop's direction ("natural scrolling") is kept as SDL gives
         * it. Shift turns the wheel sideways. */
        if ((SDL_GetModState() & KMOD_SHIFT) != 0 && x == 0.0f) {
            x = -y;
            y = 0.0f;
        }
        if (isfinite(x) && isfinite(y)) {
            wheel_x += x;
            wheel_y += y;
        }
        return 0;
    }
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        if (event->key.keysym.sym == SDLK_ESCAPE) {
            if (event->type == SDL_KEYDOWN && event->key.repeat == 0)
                escape = true;
            return 0;
        }
        /* Tab would walk the focus through every page, hidden ones too. */
        return event->key.keysym.sym == SDLK_TAB ? 0 : 1;
    case SDL_TEXTINPUT:
        return event->text.text[0] == '\t' ? 0 : 1;
    default:
        return 1;
    }
}

void meshcore_simulator_input_service(void)
{
    if (bound == NULL)
        return;
    if (escape) {
        escape = false;
        meshcore_overlay_escape();
    }
    int32_t dx = (int32_t)(-wheel_x * MESHCORE_INPUT_WHEEL_STEP);
    int32_t dy = (int32_t)(wheel_y * MESHCORE_INPUT_WHEEL_STEP);
    if (dx == 0 && dy == 0)
        return;
    /* Keep the fraction a touchpad has not completed yet. */
    wheel_x += (float)dx / MESHCORE_INPUT_WHEEL_STEP;
    wheel_y -= (float)dy / MESHCORE_INPUT_WHEEL_STEP;
    float zoom = lv_sdl_window_get_zoom(bound);
    if (!(zoom > 0.0f))
        zoom = 1.0f;
    lv_point_t point = {(int32_t)((float)pointer_x / zoom), (int32_t)((float)pointer_y / zoom)};
    meshcore_input_wheel(bound, point, dx, dy);
}

bool meshcore_simulator_input_attach(lv_display_t *display)
{
    if (display == NULL)
        return false;
    if (timer == NULL)
        timer = lv_timer_create(tick, 10, NULL);
    if (timer == NULL)
        return false;
    bound = display;
    wheel_x = wheel_y = 0.0f;
    escape = false;
    SDL_SetEventFilter(meshcore_simulator_input_filter, NULL);
    return true;
}

void meshcore_simulator_input_detach(void)
{
    SDL_SetEventFilter(NULL, NULL);
    if (timer != NULL)
        lv_timer_delete(timer);
    timer = NULL;
    bound = NULL;
}
