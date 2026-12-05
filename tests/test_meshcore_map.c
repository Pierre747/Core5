/* Map screen: backdrop page, offline tiles drawn from a folder, graticule
 * fallback, notes, pan, zoom, recentre, compact layout and lifetime. */
#include "ui_test_helpers.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_workspace.h"
#include "app/meshcore_tiles.h"
#include <math.h>
#include <stdint.h>
#include <sys/stat.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }
static uint16_t frame[1280 * 720];

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

static void run(uint32_t elapsed)
{
    for (uint32_t done = 0; done < elapsed; done += 20) {
        now += 20;
        lv_timer_handler();
    }
}

static void tile(const char *root, unsigned int x, unsigned int y, uint16_t colour)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/12", root);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/12/%u", root, x);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/12/%u/%u.bin", root, x, y);
    FILE *f = fopen(path, "wb");
    CHECK(f);
    static const uint8_t header[12] = {'C', '5', 'T', '1', 0x00, 0x01, 0x00, 0x01, 1, 0, 0, 0};
    CHECK(fwrite(header, 1, sizeof(header), f) == sizeof(header));
    static uint8_t row[MESHCORE_TILE_SIDE * 2];
    for (int i = 0; i < MESHCORE_TILE_SIDE; ++i) {
        row[2 * i] = (uint8_t)(colour & 0xFF);
        row[2 * i + 1] = (uint8_t)(colour >> 8);
    }
    for (int r = 0; r < MESHCORE_TILE_SIDE; ++r)
        CHECK(fwrite(row, 1, sizeof(row), f) == sizeof(row));
    fclose(f);
}

static void test_screen(int32_t width, int32_t height, const char *root)
{
    lv_display_t *display = lv_display_create(width, height);
    CHECK(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, frame, NULL, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush); /* keeps its refresh timer: lv_refr_now needs it */
    unsigned int timers = timer_count();
    meshcore_map_set_storage(NULL); /* first without tiles */
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(nav && meshcore_navigation_select(nav, MESHCORE_TAB_MAP));
    run(1400);
    lv_obj_t *page = lv_obj_get_child(lv_tabview_get_content(nav), MESHCORE_TAB_MAP);
    lv_obj_t *workspace = lv_obj_get_child(page, 0);
    lv_obj_t *map = lv_obj_get_child(meshcore_workspace_body(workspace), 0);
    meshcore_map_snapshot_t snap;
    CHECK(meshcore_map_snapshot(map, &snap) && !snap.storage && snap.zoom == 12);
    CHECK(fabs(snap.centre.latitude - 48.8566) < 1e-6 && fabs(snap.centre.longitude - 2.3522) < 1e-6);
    /* Backdrop: the map covers the page; the cards are hidden, the title
     * and the module state are drawn over it. */
    lv_obj_update_layout(nav);
    lv_area_t m, w;
    lv_obj_get_coords(map, &m);
    lv_obj_get_coords(workspace, &w);
    CHECK(m.x1 == w.x1 && m.y1 == w.y1 && m.x2 == w.x2 && m.y2 < w.y2);
    CHECK(lv_obj_get_index(meshcore_workspace_body(workspace)) == 0);
    CHECK(lv_obj_is_hidden(meshcore_workspace_card(workspace, 0))); /* the card slot */
    CHECK(find_text(workspace, "CARTE") && !lv_obj_is_hidden(find_text(workspace, "CARTE")));
    check_tree(map);
    lv_refr_now(display);
    run(40);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn == 0 && snap.tiles_missing > 0);
    CHECK(strcmp(snap.note, "Carte hors ligne absente • tuiles à copier dans /core5/maps de la microSD") == 0);
    CHECK(width < 640 ? strcmp(snap.status, "48.8566 N  2.3522 E  •  Z12") == 0
                      : strcmp(snap.status, "48.8566 N  2.3522 E  •  Z12  •  PARIS • POSITION PAR DÉFAUT") == 0);
    lv_obj_delete(nav);
    CHECK(timer_count() == timers);

    /* With the tile folder: tiles drawn, attribution shown. */
    meshcore_map_set_storage(root);
    nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(nav && meshcore_navigation_select(nav, MESHCORE_TAB_MAP));
    run(1400);
    page = lv_obj_get_child(lv_tabview_get_content(nav), MESHCORE_TAB_MAP);
    workspace = lv_obj_get_child(page, 0);
    map = lv_obj_get_child(meshcore_workspace_body(workspace), 0);
    lv_refr_now(display);
    run(40);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.storage && snap.tiles_drawn > 0);
    CHECK(strcmp(snap.note, "(c) OpenStreetMap • données ODbL") == 0);
    unsigned int drawn = snap.tiles_drawn;
    /* Pan east by a tile: the centre moves east; zoom; limits; recentre. */
    meshcore_map_pan(map, -256, 0);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.centre.longitude > 2.3522 + 0.08);
    meshcore_map_pan(map, 0, 1000000); /* far north: clamped to the square */
    CHECK(meshcore_map_snapshot(map, &snap) && snap.centre.latitude > 85.0);
    lv_obj_send_event(snap.recentre, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_snapshot(map, &snap) && fabs(snap.centre.latitude - 48.8566) < 1e-6 && snap.zoom == 12);
    lv_obj_send_event(snap.zoom_in, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == 13 && fabs(snap.centre.longitude - 2.3522) < 1e-6);
    lv_refr_now(display);
    run(40);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn == 0); /* no zoom 13 on the card */
    CHECK(strcmp(snap.note, "Pas de tuile ici sur la microSD • quadrillage de repli (docs/MAPS.md)") == 0);
    lv_obj_send_event(snap.zoom_out, LV_EVENT_CLICKED, NULL);
    lv_refr_now(display);
    run(40);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == 12 && snap.tiles_drawn == drawn);
    while (meshcore_map_zoom(map, -1)) {
    }
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == MESHCORE_GEO_MIN_ZOOM && lv_obj_has_state(snap.zoom_out, LV_STATE_DISABLED));
    CHECK(!meshcore_map_zoom(map, -1));
    CHECK(meshcore_map_set_view(map, (meshcore_geo_point_t){44.4985, 0.1660}, 99, "MARMANDE"));
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == MESHCORE_GEO_MAX_ZOOM && lv_obj_has_state(snap.zoom_in, LV_STATE_DISABLED));
    CHECK(!meshcore_map_set_view(map, (meshcore_geo_point_t){95, 0}, 12, NULL));
    lv_refr_now(display); /* far from the tiles: graticule only, no crash */
    lv_obj_update_layout(nav);
    check_tree(map);
    if (getenv("MESHCORE_MAP_DUMP") != NULL && width == 1280) {
        CHECK(meshcore_map_set_view(map, (meshcore_geo_point_t){48.8566, 2.3522}, 12, "PARIS"));
        lv_refr_now(display);
        FILE *f = fopen(getenv("MESHCORE_MAP_DUMP"), "wb");
        CHECK(f);
        fprintf(f, "P6\n%d %d\n255\n", 1280, 720);
        for (int i = 0; i < 1280 * 720; ++i) {
            uint16_t p = frame[i];
            uint8_t rgb[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)(((p >> 5) & 63) << 2), (uint8_t)((p & 31) << 3)};
            fwrite(rgb, 1, 3, f);
        }
        fclose(f);
    }
    lv_obj_delete(nav);
    CHECK(timer_count() == timers);
    meshcore_map_set_storage(NULL);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    char root[] = "/tmp/meshcore-map-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    /* Paris at zoom 12 is tile 2074/1409: a block of tiles around it, in
     * alternating dark tones. */
    for (unsigned int x = 2070; x <= 2078; ++x)
        for (unsigned int y = 1406; y <= 1412; ++y)
            tile(root, x, y, ((x + y) & 1) ? 0x10A6 : 0x2128);
    test_screen(1280, 720, root);
    test_screen(320, 480, root);
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_deinit();
    puts("Map: backdrop, tiles, graticule, notes, pan, zoom, recentre, compact and lifetime passed");
    return EXIT_SUCCESS;
}
