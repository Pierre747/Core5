#ifndef MESHCORE_SIMULATOR_INPUT_H
#define MESHCORE_SIMULATOR_INPUT_H
/* Mouse and keyboard of the SDL simulator, made to behave like the Tab5's
 * touch screen (src/ui/meshcore_input.h):
 * - the wheel (or a two-finger touchpad swipe) scrolls the container under
 *   the pointer; LVGL's own wheel encoder, which moved the keyboard focus
 *   through the navigation instead, is not created (src/hal/hal.c);
 * - Escape closes the topmost sheet, menu or editor (meshcore_overlay.h),
 *   asking first when typed text would be lost;
 * - Tab no longer walks the keyboard focus through every page;
 * - in a text field: Ctrl+A, Ctrl+C, Ctrl+X, Ctrl+V (also Ctrl+Insert,
 *   Shift+Insert, Shift+Delete), arrows, Home, End, Shift to select
 *   (meshcore_field.h); the computer's clipboard, X11 or Wayland, through
 *   SDL2 (meshcore_clipboard.h). Copy and cut are refused in sensitive
 *   fields. Paste icons follow clipboard changes (SDL_CLIPBOARDUPDATE, or
 *   the window getting the focus back).
 * Left-button drags are LVGL's (touch-like scrolling); keys typed in a field
 * still reach it.
 * An SDL event filter records wheel steps and keys; an LVGL timer applies
 * them on the LVGL thread. One display per process. */
#include <stdbool.h>
#include <SDL.h>
#include "lvgl/lvgl.h"

/* Installs the filter and the timer for display; false on failure. */
bool meshcore_simulator_input_attach(lv_display_t *display);
void meshcore_simulator_input_detach(void);
/* Applies pending wheel steps and Escape now (the timer does it too). */
void meshcore_simulator_input_service(void);
/* The filter itself: records the event and returns 0 when it is consumed
 * (wheel, Escape, Tab, editing keys), 1 to let LVGL see it. */
int meshcore_simulator_input_filter(void *user, SDL_Event *event);

/* What the filter saw and did, for diagnostics (tests, bug reports). */
typedef struct {
    unsigned int keys_seen;           /* SDL_KEYDOWN reaching the filter */
    SDL_Keycode last_sym;             /* of the last one */
    SDL_Scancode last_scancode;
    Uint16 last_mod;
    Uint8 last_repeat;                /* its repeat flag */
    unsigned int shortcuts_seen;      /* key presses taken as Ctrl+A/C/X/V */
    unsigned int shortcuts_repeated;  /* of those, ignored as key repeats */
    unsigned int commands_queued;     /* editing commands (Ctrl+A...) */
    unsigned int commands_applied;    /* given to a focused field */
    unsigned int commands_unfocused;  /* dropped: no field focused */
} meshcore_simulator_input_stats_t;
void meshcore_simulator_input_stats(meshcore_simulator_input_stats_t *out);

#endif
