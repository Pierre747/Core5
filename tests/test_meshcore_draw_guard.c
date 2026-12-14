/* Labels drawn from a copy of their text (0.9.34): the start-up freeze with
 * large text, reproduced in one thread. The letter callback shortens the
 * label's text in the middle of its drawing, as another thread would. LVGL
 * alone then never leaves its letter loop (checked in a child process that
 * an alarm stops); through CORE5's copy the drawing ends, every letter of
 * the text as it was is drawn once, and the change is counted for the log. */
#define _DEFAULT_SOURCE
#include "ui_test_helpers.h"
#include "lvgl/lvgl.h"
#include "ui/meshcore_draw_guard.h"
#include "ui/meshcore_typography.h"
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

void __real_lv_draw_label_iterate_characters(lv_layer_t *layer, const lv_area_t *clip_area,
                                             const lv_draw_label_dsc_t *dsc, const lv_area_t *coords,
                                             lv_draw_glyph_cb_t cb, void *user_data);

static char text[64];
static unsigned int letters;
static bool cut = true;

static void cut_while_drawn(lv_layer_t *layer, const lv_area_t *clip_area, lv_draw_glyph_dsc_t *dsc,
                            lv_draw_fill_dsc_t *fill_dsc, const lv_area_t *fill_area, void *user_data)
{
    (void)user_data;
    (void)layer;
    (void)clip_area;
    (void)fill_dsc;
    (void)fill_area;
    if (dsc == NULL)
        return;
    ++letters;
    if (cut && letters == 2)
        text[4] = '\0'; /* "sur la microSD" becomes "sur " while it is drawn */
}

static void label(lv_draw_label_dsc_t *d)
{
    lv_draw_label_dsc_init(d);
    snprintf(text, sizeof(text), "%s", "sur la microSD");
    d->text = text;
    d->font = meshcore_typography_terminal();
    d->align = LV_TEXT_ALIGN_RIGHT;
}

int main(void)
{
    meshcore_typography_set_large(true);
    lv_init();
    static uint8_t pixels[400 * 40 * 2];
    lv_display_t *display = lv_display_create(400, 40);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, pixels, NULL, sizeof(pixels), LV_DISPLAY_RENDER_MODE_PARTIAL);

    static uint8_t canvas_pixels[400 * 40 * 2];
    lv_obj_t *canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas, canvas_pixels, 400, 40, LV_COLOR_FORMAT_RGB565);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_area_t area = {0, 0, 399, 39};
    lv_draw_label_dsc_t d;

    /* LVGL alone: stuck on the new end of the text. */
    fflush(NULL);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        alarm(3);
        label(&d);
        __real_lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
        fprintf(stderr, "child: %u letters, text now '%s'\n", letters, text);
        _exit(0); /* came out: LVGL changed, this test is to be looked at again */
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    bool stuck = WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM;
    printf("LVGL alone, text shortened while drawn: %s\n", stuck ? "stuck (as on the Tab5)" : "came out");

    /* Through the copy: it ends. */
    alarm(10);
    CHECK(meshcore_draw_guard_changed() == 0);
    char line[160];
    CHECK(meshcore_draw_guard_last(line, sizeof(line)) == 0 && line[0] == '\0');
    letters = 0;
    label(&d);
    lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
    alarm(0);
    /* every letter of "sur la microSD" (spaces may or may not reach the callback) */
    CHECK(letters >= strlen("sur la microSD") - 2 && letters <= strlen("sur la microSD"));
    CHECK(meshcore_draw_guard_changed() == 1);
    CHECK(meshcore_draw_guard_last(line, sizeof(line)) > 0);
    CHECK(strstr(line, "sur la microSD") != NULL && strstr(line, "\xC2\xAB" "sur \xC2\xBB") != NULL);
    printf("through the copy: %u letters, change logged as %s\n", letters, line);

    /* An unchanged text is not counted; an empty or missing one draws nothing. */
    letters = 0;
    cut = false;
    label(&d);
    lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
    CHECK(letters >= 12);
    CHECK(meshcore_draw_guard_changed() == 1);
    d.text = "";
    lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
    d.text = NULL;
    lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
    CHECK(meshcore_draw_guard_changed() == 1);

    /* A long text (copied to the heap) and a length shorter than the text. */
    static char long_text[600];
    memset(long_text, 'a', sizeof(long_text) - 1);
    label(&d);
    d.text = long_text;
    letters = 0;
    lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
    CHECK(letters > 0);
    d.text_length = 3;
    letters = 0;
    lv_draw_label_iterate_characters(&layer, &area, &d, &area, cut_while_drawn, NULL);
    CHECK(letters <= 3);
    CHECK(meshcore_draw_guard_changed() == 1);

    lv_canvas_finish_layer(canvas, &layer);
    lv_display_delete(display);
    lv_deinit();
    if (!stuck)
        printf("note: LVGL no longer gets stuck by itself; the copy is still kept\n");
    puts("draw guard: ok");
    return 0;
}
