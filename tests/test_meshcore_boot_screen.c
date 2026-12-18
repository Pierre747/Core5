/* Start-up screen (0.9.19): steps added and set, colours by state, everything
 * on screen at 1280 x 720 and 320 x 480, refusals, lifetime. */
#include "ui_test_helpers.h"
#include "ui/meshcore_boot_screen.h"
#include <string.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }

static uint8_t band[1280 * 40 * 2];
static unsigned int flushes;
static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    ++flushes;
    lv_display_flush_ready(display);
}

static bool inside(lv_obj_t *obj, int32_t w, int32_t h)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    return a.x1 >= 0 && a.y1 >= 0 && a.x2 < w && a.y2 < h && a.x2 > a.x1 && a.y2 > a.y1;
}

static void run(int32_t w, int32_t h, bool compact)
{
    lv_display_t *display = lv_display_create(w, h);
    CHECK(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, band, NULL, sizeof(band), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_t *top = lv_display_get_layer_top(display);
    lv_obj_t *boot = meshcore_boot_screen_create(top, compact, "0.9.19");
    CHECK(boot && lv_obj_get_parent(boot) == top);
    static const char *names[] = {"Screen", "Storage", "Speaker", "Keys", "Wi-Fi module",
                                  "Screens", "Message history", "GPS", "LoRa radio (Unit C6L)"};
    int steps[9];
    for (int i = 0; i < 9; ++i)
        CHECK((steps[i] = meshcore_boot_screen_add(boot, names[i])) == i);
    CHECK(meshcore_boot_screen_add(boot, "Tenth") == 9);
    CHECK(meshcore_boot_screen_add(boot, "Eleventh") == -1); /* full */
    CHECK(meshcore_boot_screen_add(boot, NULL) == -1);
    CHECK(meshcore_boot_screen_set(boot, steps[0], MESHCORE_BOOT_DONE, "ST7121"));
    CHECK(meshcore_boot_screen_set(boot, steps[1], MESHCORE_BOOT_WARNING, "no microSD: settings in the Tab5"));
    CHECK(meshcore_boot_screen_set(boot, steps[2], MESHCORE_BOOT_RUNNING, NULL));
    /* A long detail is cut on its line, never wider than the screen. */
    CHECK(meshcore_boot_screen_set(boot, steps[8], MESHCORE_BOOT_RUNNING,
                                   "searching on the Grove port, then on the other wiring, a very long detail indeed"));
    CHECK(!meshcore_boot_screen_set(boot, 10, MESHCORE_BOOT_DONE, NULL));
    CHECK(!meshcore_boot_screen_set(boot, -1, MESHCORE_BOOT_DONE, NULL));
    CHECK(!meshcore_boot_screen_set(boot, 0, MESHCORE_BOOT_STATE_COUNT, NULL));
    CHECK(!meshcore_boot_screen_set(NULL, 0, MESHCORE_BOOT_DONE, NULL));

    meshcore_boot_screen_snapshot_t s;
    CHECK(meshcore_boot_screen_snapshot(boot, &s) && s.steps == 10 && strcmp(s.version, "version 0.9.19") == 0);
    CHECK(s.state[0] == MESHCORE_BOOT_DONE && strcmp(s.detail[0], "ST7121") == 0 && strcmp(s.name[0], "Screen") == 0);
    CHECK(s.state[1] == MESHCORE_BOOT_WARNING && s.state[2] == MESHCORE_BOOT_RUNNING && s.detail[2][0] == '\0');
    CHECK(s.state[3] == MESHCORE_BOOT_WAITING);
    lv_obj_update_layout(boot);
    CHECK(inside(s.mark, w, h) && inside(s.list, w, h));
    for (unsigned int i = 0; i < s.steps; ++i)
        CHECK(inside(s.row[i], w, h));
    /* A long detail stays on one line: every row has the same height. */
    for (unsigned int i = 1; i < s.steps; ++i)
        CHECK(lv_obj_get_height(s.row[i]) == lv_obj_get_height(s.row[0]));
    /* The steps keep to their column, the mark to its side. */
    lv_area_t mark, list;
    lv_obj_get_coords(s.mark, &mark);
    lv_obj_get_coords(s.list, &list);
    CHECK(compact ? mark.y2 < list.y1 : mark.x2 < list.x1);
    /* Drawn once without trouble (the mark is a draw callback). */
    flushes = 0;
    lv_refr_now(display);
    CHECK(flushes > 0);
    /* Setting the same thing again changes nothing. */
    CHECK(meshcore_boot_screen_set(boot, steps[0], MESHCORE_BOOT_DONE, "ST7121"));
    /* 0.9.42: the ring around the mark: 2 of 10 steps finished (done or gone
     * on without); a running one does not count; all finished: full. */
    CHECK(meshcore_boot_screen_progress(boot) == 200);
    for (int i = 0; i < 10; ++i)
        CHECK(meshcore_boot_screen_set(boot, i, i == 4 ? MESHCORE_BOOT_WARNING : MESHCORE_BOOT_DONE, NULL));
    CHECK(meshcore_boot_screen_progress(boot) == 1000 && meshcore_boot_screen_progress(NULL) == 0);
    flushes = 0;
    lv_refr_now(display);
    CHECK(flushes > 0);
    lv_obj_delete(boot);
    /* 0.9.42: the closing screen: the mark, its ring full, the line; no steps. */
    lv_obj_t *bye = meshcore_boot_screen_farewell(top, compact, "CORE5 restarts…");
    CHECK(bye != NULL && meshcore_boot_screen_progress(bye) == 1000);
    CHECK(meshcore_boot_screen_snapshot(bye, &s) && s.steps == 0 && strcmp(s.version, "CORE5 restarts…") == 0);
    CHECK(lv_obj_is_hidden(s.list) && !lv_obj_is_hidden(s.mark));
    lv_obj_update_layout(bye);
    CHECK(inside(s.mark, w, h));
    flushes = 0;
    lv_refr_now(display);
    CHECK(flushes > 0);
    lv_obj_delete(bye);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    CHECK(meshcore_boot_screen_create(NULL, false, "x") == NULL);
    run(1280, 720, false);
    run(320, 480, true);
    lv_deinit();
    return 0;
}
