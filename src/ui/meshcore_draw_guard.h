/* Labels drawn from a copy of their text (0.9.34).
 *
 * LVGL's draw threads read a label's text while the rest of the screen is
 * still being laid out. If that text changes meanwhile (shortened, or its
 * memory reused), LVGL's letter loop can stop on the new end of the text
 * without ever moving on: the start-up freeze with large text (14/12 logs:
 * 15 million look-ups of U+0000 in 20 s). Each label is now drawn from its
 * own copy, taken when its drawing starts, which nothing else writes. A text
 * found changed afterwards is counted and kept for the log, to find who
 * changed it.
 *
 * Built in with the linker option -Wl,--wrap=lv_draw_label_iterate_characters
 * (CMakeLists.txt, firmware/main/CMakeLists.txt). */
#ifndef MESHCORE_DRAW_GUARD_H
#define MESHCORE_DRAW_GUARD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Texts found changed after being drawn, since the start. */
uint32_t meshcore_draw_guard_changed(void);

/* The last change found, as "«before» → «after»" (short), in out; 0 if there
 * was none. Written by the draw threads: a torn line only spoils a log. */
size_t meshcore_draw_guard_last(char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
