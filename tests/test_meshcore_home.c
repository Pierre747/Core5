#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/meshcore_home.h"
#include "ui/meshcore_typography.h"

/* Unlike assert(), checks remain active in Release builds. */
#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static void check_layout(int32_t width, int32_t height)
{
    lv_display_t * display = lv_display_create(width, height);
    CHECK(display != NULL);
    CHECK(lv_display_get_horizontal_resolution(display) == width);
    CHECK(lv_display_get_vertical_resolution(display) == height);
    lv_obj_t * parent = lv_display_get_screen_active(display);
    CHECK(parent != NULL);
    lv_obj_remove_style_all(parent);
    lv_obj_update_layout(parent);
    uint32_t initial_children = lv_obj_get_child_count(parent);

    for(unsigned int i = 0; i < 100; ++i) {
        lv_obj_t * home = meshcore_home_create(parent);
        CHECK(home != NULL);
        lv_obj_update_layout(home);
        CHECK(lv_obj_get_width(home) == width);
        CHECK(lv_obj_get_height(home) == height);
        CHECK(lv_color_eq(lv_obj_get_style_bg_color(home, 0), lv_color_hex(0x0B0B10)));
        CHECK(lv_obj_get_style_bg_opa(home, 0) == LV_OPA_COVER);
        CHECK(!lv_obj_is_scrollable(home));
        CHECK(lv_obj_get_child_count(home) == 2);
        lv_obj_t * title = lv_obj_get_child(home, 0);
        CHECK(strcmp(lv_label_get_text(title), "MeshCore T5") == 0);
        CHECK(lv_obj_get_style_text_font(title, 0) == meshcore_typography_title());
        CHECK(lv_color_eq(lv_obj_get_style_text_color(title, 0), lv_color_hex(0xA855F7)));
        lv_area_t area;
        lv_obj_get_coords(title, &area);
        CHECK(abs(area.x1 + area.x2 + 1 - width) <= 1);
        CHECK(abs(area.y1 + area.y2 + 1 - height) <= 1);
        CHECK(area.x1 >= 0 && area.x2 < width);
        CHECK(area.y1 >= 0 && area.y2 < height);
        lv_obj_t * accent = lv_obj_get_child(home, 1);
        CHECK(accent != NULL);
        lv_area_t accent_area;
        lv_obj_get_coords(accent, &accent_area);
        CHECK(abs(accent_area.x1 + accent_area.x2 + 1 - width) <= 1);
        CHECK(accent_area.x1 >= 0 && accent_area.x2 < width);
        CHECK(accent_area.y1 > area.y2 && accent_area.y2 < height);
        CHECK(lv_color_eq(lv_obj_get_style_bg_color(accent, 0), lv_color_hex(0xA855F7)));
        lv_obj_delete(home);
        CHECK(lv_obj_get_child_count(parent) == initial_children);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    /* Parent destruction must also release all children. */
    CHECK(meshcore_home_create(parent) != NULL);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    CHECK(meshcore_home_create(NULL) == NULL);
    check_layout(320, 480);
    check_layout(1280, 720);
    lv_deinit();
    puts("MeshCore home: content, layout and lifecycle passed");
    return EXIT_SUCCESS;
}
