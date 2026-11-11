#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_typography.h"

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static void check_inside(lv_obj_t * object, lv_obj_t * parent)
{
    CHECK(object != NULL && parent != NULL);
    lv_area_t area, bounds;
    lv_obj_get_coords(object, &area);
    lv_obj_get_coords(parent, &bounds);
    CHECK(area.x1 >= bounds.x1 && area.x2 <= bounds.x2);
    CHECK(area.y1 >= bounds.y1 && area.y2 <= bounds.y2);
}

static void check_navigation(int32_t width, int32_t height)
{
    static const char * const names[] = {
        "01\nAccueil", "02\nMessages", "03\nContacts", "04\nRéseau", "05\nRéglages"
    };
    /* Include backward movement, repeated clicks, and return to the home tab. */
    static const unsigned int route[] = {1, 2, 3, 4, 4, 2, 0, 4, 0};
    lv_display_t * display = lv_display_create(width, height);
    CHECK(display != NULL);
    lv_obj_t * screen = lv_display_get_screen_active(display);
    CHECK(screen != NULL);
    for(unsigned int cycle = 0; cycle < 20; ++cycle) {
        uint32_t children = lv_obj_get_child_count(screen);
        lv_obj_t * navigation = meshcore_navigation_create(screen);
        CHECK(navigation != NULL);
        lv_obj_update_layout(navigation);
        CHECK(lv_tabview_get_tab_count(navigation) == 5);
        CHECK(lv_tabview_get_tab_active(navigation) == MESHCORE_TAB_HOME);
        CHECK(lv_obj_get_width(navigation) == width);
        CHECK(lv_obj_get_height(navigation) == height);
        lv_obj_t * content = lv_tabview_get_content(navigation);
        lv_obj_t * bar = lv_tabview_get_tab_bar(navigation);
        CHECK(content != NULL && bar != NULL);
        check_inside(content, navigation);
        check_inside(bar, navigation);
        for(unsigned int i = 0; i < 5; ++i) {
            lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)i);
            CHECK(button != NULL);
            lv_obj_t * label = lv_obj_get_child(button, 0);
            CHECK(label != NULL);
            CHECK(strcmp(lv_label_get_text(label), names[i]) == 0);
            CHECK(lv_obj_get_style_text_font(label, 0) == meshcore_typography_navigation(width));
            check_inside(button, bar);
            check_inside(label, button);
        }
        for(size_t step = 0; step < sizeof(route) / sizeof(route[0]); ++step) {
            unsigned int selected = route[step];
            lv_obj_t * button = lv_tabview_get_tab_button(navigation, (int32_t)selected);
            /* Exercise the same native callback as a user's click. */
            CHECK(lv_obj_send_event(button, LV_EVENT_CLICKED, NULL) == LV_RESULT_OK);
            lv_obj_update_layout(navigation);
            CHECK(lv_tabview_get_tab_active(navigation) == selected);
            for(unsigned int i = 0; i < 5; ++i) {
                CHECK(lv_obj_has_state(lv_tabview_get_tab_button(navigation, (int32_t)i),
                                      LV_STATE_CHECKED) == (i == selected));
            }
            lv_obj_t * page = lv_obj_get_child(content, (int32_t)selected);
            CHECK(page != NULL);
            check_inside(page, content);
            lv_obj_t * marker = lv_obj_get_child(page, 0);
            CHECK(marker != NULL);
            check_inside(marker, page);
            lv_area_t area, bounds;
            lv_obj_get_coords(marker, &area);
            lv_obj_get_coords(page, &bounds);
            CHECK(abs(area.x1 + area.x2 - bounds.x1 - bounds.x2) <= 1);
            int32_t offset = selected == MESHCORE_TAB_HOME ? 0 : -24;
            CHECK(abs(area.y1 + area.y2 - bounds.y1 - bounds.y2 - 2 * offset) <= 1);
            if(selected != MESHCORE_TAB_HOME) {
                CHECK(lv_label_get_text(marker)[0] == '0');
                CHECK(lv_label_get_text(marker)[1] == (char)('1' + selected));
                CHECK(lv_obj_get_style_text_font(marker, 0) == meshcore_typography_section());
                lv_obj_t * body = lv_obj_get_child(page, 1);
                CHECK(body != NULL);
                CHECK(strcmp(lv_label_get_text(body), "Espace réservé") == 0);
                CHECK(lv_obj_get_style_text_font(body, 0) == meshcore_typography_body());
                check_inside(body, page);
                lv_area_t body_area;
                lv_obj_get_coords(body, &body_area);
                CHECK(body_area.y1 > area.y2);
            }
        }
        lv_obj_delete(navigation);
        CHECK(lv_obj_get_child_count(screen) == children);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    CHECK(meshcore_navigation_create(screen) != NULL);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    CHECK(meshcore_navigation_create(NULL) == NULL);
    check_navigation(1280, 720);
    check_navigation(320, 480);
    lv_deinit();
    puts("Navigation: five tabs, click route, selection, bounds and lifecycle passed");
    return EXIT_SUCCESS;
}
