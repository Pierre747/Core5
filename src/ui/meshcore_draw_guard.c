#include "meshcore_draw_guard.h"

#include "lvgl/lvgl.h"
#include <stdio.h>
#include <string.h>

/* Copies up to this size stay on the draw thread's stack (24 KB on the
 * Tab5); longer texts are copied to the heap. */
#define ON_STACK 192U
#define SHOWN 40U

void __real_lv_draw_label_iterate_characters(lv_layer_t *layer, const lv_area_t *clip_area,
                                             const lv_draw_label_dsc_t *dsc, const lv_area_t *coords,
                                             lv_draw_glyph_cb_t cb, void *user_data);
void __wrap_lv_draw_label_iterate_characters(lv_layer_t *layer, const lv_area_t *clip_area,
                                             const lv_draw_label_dsc_t *dsc, const lv_area_t *coords,
                                             lv_draw_glyph_cb_t cb, void *user_data);

static volatile uint32_t changed;
static char before_text[SHOWN + 1], after_text[SHOWN + 1];

/* Printable, short, never past the end of a text that may still be moving. */
static void shown(char *out, const char *text, size_t max)
{
    size_t i = 0;
    for (; i < SHOWN && i < max && text[i] != '\0'; ++i)
        out[i] = (unsigned char)text[i] < 0x20 ? '?' : text[i];
    out[i] = '\0';
}

void __wrap_lv_draw_label_iterate_characters(lv_layer_t *layer, const lv_area_t *clip_area,
                                             const lv_draw_label_dsc_t *dsc, const lv_area_t *coords,
                                             lv_draw_glyph_cb_t cb, void *user_data)
{
    if (dsc == NULL || dsc->text == NULL) /* nothing to draw (LVGL itself would stop on it) */
        return;
    size_t n = 0;
    while (n < dsc->text_length && dsc->text[n] != '\0')
        ++n;
    char local[ON_STACK];
    char *copy = n < sizeof(local) ? local : lv_malloc(n + 1);
    if (copy == NULL) { /* no memory: drawn as before */
        __real_lv_draw_label_iterate_characters(layer, clip_area, dsc, coords, cb, user_data);
        return;
    }
    memcpy(copy, dsc->text, n);
    copy[n] = '\0';
    lv_draw_label_dsc_t own = *dsc;
    own.text = copy;
    __real_lv_draw_label_iterate_characters(layer, clip_area, &own, coords, cb, user_data);
    /* Changed: other letters, shorter, or longer within the length drawn. */
    if (strncmp(dsc->text, copy, n) != 0 || (n < dsc->text_length && dsc->text[n] != '\0')) {
        shown(before_text, copy, n);
        shown(after_text, dsc->text, n + 1);
        changed = changed + 1U;
    }
    if (copy != local)
        lv_free(copy);
}

uint32_t meshcore_draw_guard_changed(void)
{
    return changed;
}

size_t meshcore_draw_guard_last(char *out, size_t size)
{
    if (out == NULL || size == 0)
        return 0;
    out[0] = '\0';
    if (changed == 0)
        return 0;
    int n = snprintf(out, size, "\xC2\xAB%s\xC2\xBB \xE2\x86\x92 \xC2\xAB%s\xC2\xBB", before_text, after_text);
    return n < 0 ? 0 : (size_t)n < size ? (size_t)n : size - 1;
}
