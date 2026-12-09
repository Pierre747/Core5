#include "ui_test_helpers.h"
#include "ui/meshcore_motion.h"
static uint32_t now;
static uint32_t clock_now(void) { return now; }
static uint64_t flushed;
static uint32_t frame_max, frame;
static bool finger;
static void flush(lv_display_t * d, const lv_area_t * area, uint8_t * px)
{
    (void)px;
    flushed += (uint64_t)lv_area_get_size(area);
    frame += (uint32_t)lv_area_get_size(area);
    lv_display_flush_ready(d);
}
static void touch(lv_indev_t * indev, lv_indev_data_t * data)
{
    (void)indev;
    data->point.x = 640;
    data->point.y = 360;
    data->state = finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
/* Runs ms of time in 33 ms frames; the largest frame in frame_max. */
static void run(uint32_t ms)
{
    frame_max = 0;
    for(uint32_t t = 0; t < ms; t += 33) {
        frame = 0;
        now += 33;
        lv_timer_handler();
        if(frame > frame_max) frame_max = frame;
    }
}

/* Still field (the Tab5): drawn once, then only the touch rings, locally. */
static void check_still(void)
{
    const uint32_t screen = 1280 * 720;
    lv_display_t * display = lv_display_create(1280, 720);
    static uint8_t a[1280 * 72 * 2], b[1280 * 72 * 2];
    CHECK(display != NULL);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, a, b, sizeof(a), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t * indev = lv_indev_create();
    CHECK(indev != NULL);
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch);
    lv_indev_set_display(indev, display);
    lv_obj_t * field = lv_obj_create(lv_display_get_screen_active(display));
    CHECK(field != NULL);
    lv_obj_set_size(field, 1280, 720);
    lv_obj_set_clickable(field, true);

    meshcore_motion_set_animated(true);
    CHECK(meshcore_motion_animated() && meshcore_motion_attach(field));
    run(500);
    flushed = 0;
    run(1000);
    CHECK(flushed >= (uint64_t)screen * 10); /* moving: the whole field, again and again */

    meshcore_motion_set_animated(false);
    CHECK(!meshcore_motion_animated());
    run(500);
    flushed = 0;
    run(2000);
    CHECK(flushed == 0); /* still: nothing to redraw */

    finger = true;
    run(100);
    finger = false;
    flushed = 0;
    run(1000);
    CHECK(flushed > 0 && frame_max < screen / 4); /* the ring, in its own area */
    run(1000);
    flushed = 0;
    run(1000);
    CHECK(flushed == 0); /* faded and erased: quiet again */

    meshcore_motion_set_animated(true);
    lv_obj_delete(field);
    lv_indev_delete(indev);
    lv_display_delete(display);
}
int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    CHECK(!meshcore_motion_attach(NULL));
    lv_display_t * display = lv_display_create(1280, 720);
    CHECK(display != NULL);
    lv_display_delete_refr_timer(display);
    lv_obj_t * screen = lv_display_get_screen_active(display);
    unsigned int timers = timer_count();
    for(unsigned int i = 0; i < 100; ++i) {
        lv_obj_t * page = lv_obj_create(screen);
        CHECK(page != NULL && meshcore_motion_attach(page));
        CHECK(timer_count() == timers + 1);
        meshcore_motion_enter(page);
        now += 200; lv_timer_handler();
        CHECK(lv_obj_get_style_opa_layered(page, 0) > 0);
        meshcore_motion_enter(page);
        now += 600; lv_timer_handler();
        CHECK(lv_obj_get_style_opa_layered(page, 0) == 255);
        meshcore_motion_enter(page);
        lv_obj_delete(page);
        CHECK(timer_count() == timers);
        now += 1000; lv_timer_handler();
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    lv_display_delete(display);
    check_still();
    lv_deinit();
    puts("Motion: repeated restart and deletion during animation, still field passed");
    return EXIT_SUCCESS;
}
