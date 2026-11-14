#include "ui_test_helpers.h"
#include "ui/meshcore_motion.h"
static uint32_t now;
static uint32_t clock_now(void) { return now; }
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
    lv_deinit();
    puts("Motion: repeated restart and deletion during animation passed");
    return EXIT_SUCCESS;
}
