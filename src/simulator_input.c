#include "simulator_input.h"
#include "ui/meshcore_clipboard.h"
#include "ui/meshcore_field.h"
#include "ui/meshcore_input.h"
#include "ui/meshcore_overlay.h"
#include <math.h>
#include <string.h>

/* Written by the filter, read by the timer: both run on the LVGL thread
 * (SDL_PollEvent inside LVGL's SDL timer, or SDL_PushEvent from the same
 * thread in tests). */
static lv_display_t *bound;
static lv_timer_t *timer;
static int pointer_x, pointer_y; /* window coordinates */
static float wheel_x, wheel_y;  /* notches not applied yet */
static bool escape;
static bool clipboard_changed;
/* Editing commands for the focused field, in order. */
static struct {
    meshcore_field_command_t command;
    bool extend;
} commands[16];
static unsigned int command_count;
static SDL_Keycode shortcut; /* Ctrl held on this key: its text input is dropped */
static meshcore_simulator_input_stats_t stats;

void meshcore_simulator_input_stats(meshcore_simulator_input_stats_t *out)
{
    if (out != NULL)
        *out = stats;
}

static void queue(meshcore_field_command_t command, bool extend)
{
    ++stats.commands_queued;
    if (command_count < sizeof(commands) / sizeof(commands[0])) {
        commands[command_count].command = command;
        commands[command_count].extend = extend;
        ++command_count;
    }
}

/* ---- The computer's clipboard (X11 and Wayland through SDL2) ---- */

static void wipe(char *buffer, size_t size)
{
    volatile char *p = buffer;
    while (size-- > 0)
        *p++ = 0;
}

static bool sdl_has(void *context)
{
    (void)context;
    return SDL_HasClipboardText() == SDL_TRUE;
}

static size_t sdl_get(void *context, char *out, size_t size)
{
    (void)context;
    char *text = SDL_GetClipboardText();
    if (text == NULL)
        return 0;
    size_t n = strlen(text);
    size_t copied = 0;
    if (n > 0 && n < size) { /* too long: nothing rather than a cut key */
        memcpy(out, text, n + 1);
        copied = n;
    }
    wipe(text, n); /* it may be a key: not left in freed memory */
    SDL_free(text);
    return copied;
}

static bool sdl_set(void *context, const char *text)
{
    (void)context;
    return SDL_SetClipboardText(text) == 0;
}

static const meshcore_clipboard_backend_t sdl_clipboard = {"presse-papiers du système", sdl_has, sdl_get, sdl_set,
                                                           NULL};

static int editing_key(const SDL_Event *event)
{
    SDL_Keycode sym = event->key.keysym.sym;
    Uint16 mod = event->key.keysym.mod;
    bool ctrl = (mod & (KMOD_CTRL | KMOD_GUI)) != 0, shift = (mod & KMOD_SHIFT) != 0;
    bool down = event->type == SDL_KEYDOWN;
    if (ctrl && (sym == SDLK_a || sym == SDLK_c || sym == SDLK_x || sym == SDLK_v)) {
        if (down) {
            shortcut = sym;
            ++stats.shortcuts_seen;
            if (event->key.repeat != 0 && sym != SDLK_v)
                ++stats.shortcuts_repeated;
            if (event->key.repeat == 0 || sym == SDLK_v)
                queue(sym == SDLK_a   ? MESHCORE_FIELD_SELECT_ALL
                      : sym == SDLK_c ? MESHCORE_FIELD_COPY
                      : sym == SDLK_x ? MESHCORE_FIELD_CUT
                                      : MESHCORE_FIELD_PASTE,
                      false);
        } else if (shortcut == sym) {
            shortcut = 0;
        }
        return 0;
    }
    /* Ctrl+Insert, Shift+Insert, Shift+Delete: the older shortcuts. */
    if (sym == SDLK_INSERT && (ctrl || shift)) {
        if (down)
            queue(ctrl ? MESHCORE_FIELD_COPY : MESHCORE_FIELD_PASTE, false);
        return 0;
    }
    if (sym == SDLK_DELETE && shift && !ctrl) {
        if (down)
            queue(MESHCORE_FIELD_CUT, false);
        return 0;
    }
    /* Cursor keys in a field: moves, and selection with Shift. */
    if ((sym == SDLK_LEFT || sym == SDLK_RIGHT || sym == SDLK_HOME || sym == SDLK_END) &&
        meshcore_field_focused() != NULL) {
        if (down)
            queue(sym == SDLK_LEFT    ? MESHCORE_FIELD_LEFT
                  : sym == SDLK_RIGHT ? MESHCORE_FIELD_RIGHT
                  : sym == SDLK_HOME  ? MESHCORE_FIELD_HOME
                                      : MESHCORE_FIELD_END,
                  shift);
        return 0;
    }
    return 1;
}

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
        if (event->type == SDL_KEYDOWN) {
            ++stats.keys_seen;
            stats.last_sym = event->key.keysym.sym;
            stats.last_scancode = event->key.keysym.scancode;
            stats.last_mod = event->key.keysym.mod;
            stats.last_repeat = event->key.repeat;
        }
        if (event->key.keysym.sym == SDLK_ESCAPE) {
            if (event->type == SDL_KEYDOWN && event->key.repeat == 0)
                escape = true;
            return 0;
        }
        /* Tab would walk the focus through every page, hidden ones too. */
        if (event->key.keysym.sym == SDLK_TAB)
            return 0;
        return editing_key(event);
    case SDL_TEXTINPUT:
        /* Tab, and the letter of a Ctrl shortcut on systems that send it. */
        return event->text.text[0] == '\t' || shortcut != 0 ? 0 : 1;
    case SDL_CLIPBOARDUPDATE:
        clipboard_changed = true;
        return 1;
    case SDL_WINDOWEVENT:
        if (event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
            clipboard_changed = true; /* copied in another application meanwhile */
        return 1;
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
    for (unsigned int i = 0; i < command_count; ++i) {
        lv_obj_t *field = meshcore_field_focused();
        if (field != NULL)
            meshcore_field_command(field, commands[i].command, commands[i].extend);
        ++*(field != NULL ? &stats.commands_applied : &stats.commands_unfocused);
    }
    command_count = 0;
    if (clipboard_changed) {
        clipboard_changed = false;
        meshcore_field_clipboard_changed();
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
    command_count = 0;
    shortcut = 0;
    meshcore_clipboard_set_backend(&sdl_clipboard);
    SDL_SetEventFilter(meshcore_simulator_input_filter, NULL);
    return true;
}

void meshcore_simulator_input_detach(void)
{
    SDL_SetEventFilter(NULL, NULL);
    meshcore_clipboard_set_backend(NULL);
    if (timer != NULL)
        lv_timer_delete(timer);
    timer = NULL;
    bound = NULL;
}
