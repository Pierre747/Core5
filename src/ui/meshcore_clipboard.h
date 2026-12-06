#ifndef MESHCORE_CLIPBOARD_H
#define MESHCORE_CLIPBOARD_H
/* Clipboard of the text fields (meshcore_field.h).
 * - Simulator: the computer's clipboard through SDL2 (X11 and Wayland alike),
 *   installed by src/simulator_input.c.
 * - Tab5: no system clipboard; by default a small clipboard in RAM, shared
 *   by the fields of the device and lost at power off.
 * Text from sensitive fields (keys, passwords) is never copied to it: the
 * fields refuse copy and cut. Reads go into caller buffers, wiped by the
 * caller once used. LVGL thread only. */
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_CLIPBOARD_MAX 512 /* bytes kept or read, terminator included */

typedef struct {
    const char *name;
    bool (*has_text)(void *context);
    /* Copies at most size - 1 bytes and a terminator; returns the length,
     * 0 when empty or unavailable. */
    size_t (*get)(void *context, char *out, size_t size);
    bool (*set)(void *context, const char *text);
    void *context;
} meshcore_clipboard_backend_t;

/* NULL: back to the RAM clipboard. The backend is copied. */
void meshcore_clipboard_set_backend(const meshcore_clipboard_backend_t *backend);
const char *meshcore_clipboard_name(void);
bool meshcore_clipboard_has_text(void);
size_t meshcore_clipboard_get(char *out, size_t size);
bool meshcore_clipboard_set(const char *text);

#endif
