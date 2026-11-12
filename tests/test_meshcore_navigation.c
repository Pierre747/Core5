#include "ui_test_helpers.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_home.h"
#include "ui/meshcore_radar.h"
#include "ui/meshcore_typography.h"

static uint32_t now;
static uint32_t clock_now(void) { return now; }
static void advance(uint32_t elapsed) { now += elapsed; lv_timer_handler(); }

static void check_navigation(int32_t width, int32_t height)
{
    static const char * const names[] = {"01\nAccueil", "02\nMessages", "03\nContacts", "04\nCarte", "05\nRéglages"};
    static const unsigned int route[] = {1, 2, 3, 4, 4, 2, 0, 4, 0};
    lv_display_t * display = lv_display_create(width, height);
    CHECK(display != NULL);
    /* No render buffer in this test: exercise timing without a display refresh. */
    lv_display_delete_refr_timer(display);
    lv_obj_t * screen = lv_display_get_screen_active(display);
    unsigned int timers = timer_count();
    for(unsigned int cycle = 0; cycle < 20; ++cycle) {
        lv_obj_t * navigation = meshcore_navigation_create(screen);
        CHECK(navigation != NULL);
        lv_obj_update_layout(navigation);
        CHECK(lv_tabview_get_tab_count(navigation) == 5);
        CHECK(lv_tabview_get_tab_active(navigation) == MESHCORE_TAB_HOME);
        CHECK(timer_count() == timers + 1);
        CHECK(!meshcore_navigation_select(navigation, MESHCORE_TAB_COUNT));
        CHECK(lv_tabview_get_tab_active(navigation) == MESHCORE_TAB_HOME);
        lv_obj_t * content = lv_tabview_get_content(navigation);
        lv_obj_t * bar = lv_tabview_get_tab_bar(navigation);
        check_inside(content, navigation);
        check_inside(bar, navigation);
        CHECK(find_text(bar, "04\nRéseau") == NULL);
        for(unsigned int i = 0; i < 5; ++i) {
            lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)i);
            CHECK(button != NULL);
            lv_obj_t * label = lv_obj_get_child(button, 0);
            CHECK(label != NULL && strcmp(lv_label_get_text(label), names[i]) == 0);
            CHECK(lv_obj_get_style_text_font(label, 0) == meshcore_typography_navigation(width));
            check_inside(button, bar); check_inside(label, button);
        }
        lv_obj_t * home = meshcore_navigation_get_home(navigation);
        lv_obj_t * radar = meshcore_home_get_radar(home);
        CHECK(radar != NULL);
        meshcore_radar_snapshot_t before, after;
        CHECK(meshcore_radar_snapshot(radar, &before) && before.running);
        advance(MESHCORE_RADAR_PERIOD_MS);
        CHECK(meshcore_radar_snapshot(radar, &after) && after.updates > before.updates);
        for(size_t step = 0; step < sizeof(route) / sizeof(route[0]); ++step) {
            unsigned int selected = route[step];
            lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)selected);
            CHECK(lv_obj_send_event(button, LV_EVENT_CLICKED, NULL) == LV_RESULT_OK);
            lv_obj_update_layout(navigation);
            CHECK(lv_tabview_get_tab_active(navigation) == selected);
            CHECK(meshcore_radar_snapshot(radar, &before));
            CHECK(before.running == (selected == MESHCORE_TAB_HOME));
            advance(MESHCORE_RADAR_PERIOD_MS * 3);
            CHECK(meshcore_radar_snapshot(radar, &after));
            CHECK((after.updates > before.updates) == (selected == MESHCORE_TAB_HOME));
            for(unsigned int i = 0; i < 5; ++i) CHECK(lv_obj_has_state(lv_tabview_get_tab_button(navigation, (int32_t)i), LV_STATE_CHECKED) == (i == selected));
            lv_obj_t * page = lv_obj_get_child(content, (int32_t)selected);
            check_inside(page, content); check_tree(page);
            if(selected == MESHCORE_TAB_MAP) {
                CHECK(find_text(page, "CARTE") != NULL);
                CHECK(find_text(page, "Cartographie hors ligne\nÀ venir") != NULL);
            }
            if(selected == MESHCORE_TAB_SETTINGS) {
                CHECK(find_text(page, "Réseau") != NULL);
                CHECK(find_text(page, "Connexion au module radio") != NULL);
                CHECK(find_text(page, "Configuration MeshCore") != NULL);
                CHECK(find_text(page, "Paramètres LoRa") != NULL);
                CHECK(find_text(page, "Informations de connexion") != NULL);
            }
        }
        /* Native programmatic API and very fast changes also pause synchronously. */
        for(unsigned int i = 0; i < 100; ++i) {
            lv_tabview_set_active(navigation, i % MESHCORE_TAB_COUNT, LV_ANIM_OFF);
            CHECK(meshcore_radar_snapshot(radar, &after));
            CHECK(after.running == (i % MESHCORE_TAB_COUNT == MESHCORE_TAB_HOME));
        }
        /* Scroll-driven selection (the same content events as a swipe). */
        lv_obj_scroll_to_x(content, width * MESHCORE_TAB_MAP, LV_ANIM_OFF);
        CHECK(lv_tabview_get_tab_active(navigation) == MESHCORE_TAB_MAP);
        CHECK(meshcore_radar_snapshot(radar, &after) && !after.running);
        lv_obj_scroll_to_x(content, 0, LV_ANIM_OFF);
        CHECK(lv_tabview_get_tab_active(navigation) == MESHCORE_TAB_HOME);
        CHECK(meshcore_radar_snapshot(radar, &after) && after.running);
        lv_tabview_set_active(navigation, MESHCORE_TAB_MAP, LV_ANIM_ON);
        CHECK(meshcore_radar_snapshot(radar, &after) && !after.running);
        advance(2000);
        lv_tabview_set_active(navigation, MESHCORE_TAB_HOME, LV_ANIM_ON);
        CHECK(meshcore_radar_snapshot(radar, &after) && !after.running);
        advance(2000);
        CHECK(meshcore_radar_snapshot(radar, &after) && after.running);
        if(cycle % 2 == 0) {
            /* Delete during an unfinished page transition. */
            lv_tabview_set_active(navigation, MESHCORE_TAB_MAP, LV_ANIM_ON);
            advance(40);
        }
        lv_obj_delete(navigation);
        CHECK(timer_count() == timers);
        advance(1000); /* A freed radar must never be called again. */
        CHECK(lv_obj_get_child_count(screen) == 0);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    lv_obj_t * navigation = meshcore_navigation_create(screen);
    CHECK(navigation != NULL);
    /* Individual child deletion must clear borrowed pointers as well. */
    lv_obj_t * home = meshcore_navigation_get_home(navigation);
    lv_obj_delete(meshcore_home_get_radar(home));
    CHECK(meshcore_home_get_radar(home) == NULL);
    CHECK(meshcore_navigation_select(navigation, MESHCORE_TAB_MAP));
    CHECK(meshcore_navigation_select(navigation, MESHCORE_TAB_HOME));
    lv_obj_delete(home);
    CHECK(meshcore_navigation_get_home(navigation) == NULL);
    CHECK(meshcore_navigation_select(navigation, MESHCORE_TAB_SETTINGS));
    lv_display_delete(display);
    advance(1000);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    CHECK(meshcore_navigation_create(NULL) == NULL);
    CHECK(!meshcore_navigation_select(NULL, 0));
    unsigned int timers = timer_count();
    check_navigation(1280, 720);
    check_navigation(320, 480);
    CHECK(timer_count() == timers);
    lv_deinit();
    puts("Navigation: map/settings, bounds, rapid changes, pause/resume and timer lifetime passed");
    return EXIT_SUCCESS;
}
