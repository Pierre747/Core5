/* Map screen: backdrop page, offline tiles drawn from a folder, graticule
 * fallback, notes, pan, zoom, recentre, compact layout and lifetime. */
#include "ui_test_helpers.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_field.h"
#include "ui/meshcore_map_settings.h"
#include "ui/meshcore_settings.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_workspace.h"
#include "app/meshcore_png.h"
#include "app/meshcore_tiles.h"
#include "tile_fixtures.h"
#include "ui/meshcore_tile_jpeg.h"
#include <math.h>
#include <time.h>
#include <unistd.h>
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
    snprintf(path, sizeof(path), "%s/core5", root);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/core5/maps", root);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/core5/maps/12", root);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/core5/maps/12/%u", root, x);
    mkdir(path, 0700);
    snprintf(path, sizeof(path), "%s/core5/maps/12/%u/%u.bin", root, x, y);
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

/* Draws until the worker has read every tile of the view (real time: it is
 * a thread), the timer has taken them, and the map is drawn again. */
static void settle(lv_display_t *display, lv_obj_t *map)
{
    meshcore_map_snapshot_t snap;
    for (int i = 0; i < 400; ++i) {
        lv_refr_now(display);
        run(40);
        CHECK(meshcore_map_snapshot(map, &snap));
        if (snap.tiles_pending == 0 && !meshcore_tiles_busy(snap.tiles))
            break;
        struct timespec ms = {0, 2000000};
        nanosleep(&ms, NULL);
    }
    lv_refr_now(display);
    run(40);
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
    settle(display, map);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn == 0 && snap.tiles_missing > 0);
    CHECK(strcmp(snap.note, "Connexion indisponible • aucune carte locale") == 0); /* never empty without a word */
    CHECK(strcmp(snap.indicator, "HORS LIGNE") == 0 && strcmp(snap.basemap, "geoapify/dark-matter") == 0);
    CHECK(width < 640 ? strcmp(snap.status, "HORS LIGNE  •  48.8566 N  2.3522 E  •  Z12") == 0
                      : strcmp(snap.status, "HORS LIGNE  •  48.8566 N  2.3522 E  •  Z12  •  PARIS • POSITION PAR DÉFAUT") == 0);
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
    settle(display, map);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.storage && snap.tiles_drawn > 0 && snap.tiles_parent == 0);
    CHECK(strcmp(snap.basemap, "legacy") == 0); /* the only map on the card */
    CHECK(strcmp(snap.note, "(c) OpenStreetMap contributors") == 0);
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
    settle(display, map);
    /* No zoom 13 on the card: zoom 12 enlarged, attribution still shown. */
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn > 0 && snap.tiles_parent == snap.tiles_drawn);
    CHECK(strcmp(snap.note, "(c) OpenStreetMap contributors") == 0);
    lv_obj_send_event(snap.zoom_out, LV_EVENT_CLICKED, NULL);
    settle(display, map);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == 12 && snap.tiles_drawn == drawn);
    while (meshcore_map_zoom(map, -1)) {
    }
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == MESHCORE_GEO_MIN_ZOOM && lv_obj_has_state(snap.zoom_out, LV_STATE_DISABLED));
    CHECK(!meshcore_map_zoom(map, -1));
    CHECK(meshcore_map_set_view(map, (meshcore_geo_point_t){44.4985, 0.1660}, 99, "MARMANDE"));
    CHECK(meshcore_map_snapshot(map, &snap) && snap.zoom == MESHCORE_GEO_MAX_ZOOM && lv_obj_has_state(snap.zoom_in, LV_STATE_DISABLED));
    CHECK(!meshcore_map_set_view(map, (meshcore_geo_point_t){95, 0}, 12, NULL));
    settle(display, map); /* far from the tiles: graticule only, no crash */
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn == 0);
    CHECK(strcmp(snap.note, "Carte CORE5 (BIN) : pas de tuile ici • quadrillage de repli") == 0);
    lv_obj_update_layout(nav);
    check_tree(map);
    if (getenv("MESHCORE_MAP_DUMP") != NULL && width == 1280) {
        CHECK(meshcore_map_set_view(map, (meshcore_geo_point_t){48.8566, 2.3522}, 12, "PARIS"));
        settle(display, map);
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

/* ---- Online: a scripted provider behind the downloader ------------------------------ */

static int online_status = 200;
static unsigned int online_calls;
static meshcore_http_outcome_t online_get(void *context, const meshcore_http_request_t *rq, meshcore_http_response_t *rs,
                                          meshcore_http_cancel_t cancel, void *user)
{
    (void)context;
    (void)cancel;
    (void)user;
    __atomic_add_fetch(&online_calls, 1U, __ATOMIC_SEQ_CST);
    CHECK(strcmp(rq->host, "maps.geoapify.com") == 0 && strstr(rq->path, "apiKey=") != NULL);
    rs->status = __atomic_load_n(&online_status, __ATOMIC_SEQ_CST);
    rs->max_age = -1;
    rs->size = 0;
    if (rs->status == 200) { /* a first-format tile is accepted like a PNG */
        CHECK(rs->capacity >= MESHCORE_TILE_BYTES);
        for (size_t i = 0; i < MESHCORE_TILE_BYTES; i += 2) {
            rs->body[i] = 0x55;
            rs->body[i + 1] = 0x22;
        }
        rs->size = MESHCORE_TILE_BYTES;
    }
    return rs->outcome = MESHCORE_HTTP_DONE;
}

/* Geoapify through the downloader: tiles fetched into the cache and drawn,
 * EN LIGNE; Internet lost: the cached tiles stay, HORS LIGNE; a refused key
 * shows in the note. */
static void test_online(const char *root)
{
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, frame, NULL, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    meshcore_map_set_storage(root);
    meshcore_http_transport_t t = {"test", false, online_get, NULL};
    CHECK(meshcore_map_set_transport(&t) && !meshcore_map_set_transport(&t)); /* once */
    CHECK(!meshcore_map_network_real());
    CHECK(meshcore_keys_save(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY, "6dc7fb95a3b246cfa0f3bcef5ce9ed9a") == MESHCORE_KEY_SAVED);
    meshcore_map_keys_changed();
    meshcore_map_config_t c = *meshcore_map_config();
    snprintf(c.basemap, sizeof(c.basemap), "geoapify/dark-matter");
    meshcore_map_set_config(&c);
    meshcore_map_set_network(true);
    CHECK(meshcore_map_online());
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(nav && meshcore_navigation_select(nav, MESHCORE_TAB_MAP));
    run(1400);
    lv_obj_t *page = lv_obj_get_child(lv_tabview_get_content(nav), MESHCORE_TAB_MAP);
    lv_obj_t *map = lv_obj_get_child(meshcore_workspace_body(lv_obj_get_child(page, 0)), 0);
    meshcore_map_snapshot_t snap;
    CHECK(meshcore_map_set_view(map, (meshcore_geo_point_t){44.4985, 0.1660}, 13, "MARMANDE"));
    for (int i = 0; i < 600; ++i) { /* fetched by worker threads: real time */
        settle(display, map);
        CHECK(meshcore_map_snapshot(map, &snap));
        if (snap.tiles_drawn > 0 && snap.tiles_parent == 0 && snap.tiles_cache + snap.tiles_memory == snap.tiles_drawn &&
            snap.tiles_missing == 0 && snap.tiles_pending == 0) /* none still being read either */
            break;
        struct timespec ms = {0, 5000000};
        nanosleep(&ms, NULL);
    }
    /* Downloaded: from RAM or the card cache, both written before the event. */
    if (!(snap.tiles_drawn >= 15 && snap.tiles_cache + snap.tiles_memory == snap.tiles_drawn))
        fprintf(stderr, "drawn %u cache %u memory %u parent %u missing %u pending %u\n", snap.tiles_drawn, snap.tiles_cache,
                snap.tiles_memory, snap.tiles_parent, snap.tiles_missing, snap.tiles_pending);
    CHECK(snap.tiles_drawn >= 15 && snap.tiles_cache + snap.tiles_memory == snap.tiles_drawn &&
          strcmp(snap.basemap, "geoapify/dark-matter") == 0);
    CHECK(strcmp(snap.indicator, "EN LIGNE") == 0);
    CHECK(strcmp(snap.note, "Powered by Geoapify • (c) OpenMapTiles • (c) OpenStreetMap contributors") == 0);
    CHECK(meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY)->status == MESHCORE_KEY_VALID); /* a real answer */
    CHECK(!meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY)->simulated);
    /* A permanent Geoapify zone around the centre, in the same two workers. */
    c = *meshcore_map_config();
    c.radius_km = 5;
    c.zoom_min = 11;
    c.zoom_max = 12;
    meshcore_map_set_config(&c);
    CHECK(meshcore_map_zone_refusal() == NULL && meshcore_map_zone_start());
    CHECK(meshcore_map_zone_refusal() != NULL); /* one at a time */
    meshcore_fetch_job_t js;
    bool done = false;
    for (int i = 0; i < 3000 && !done; ++i) {
        meshcore_map_zone_status(&js);
        done = js.active && js.state == MESHCORE_JOB_DONE;
        struct timespec ms = {0, 2000000};
        nanosleep(&ms, NULL);
    }
    CHECK(done && js.fetched + js.skipped == js.total && js.permanent);
    char layer[400];
    snprintf(layer, sizeof(layer), "%s/core5/maps/geoapify/dark-matter/layer.json", root);
    CHECK(access(layer, R_OK) == 0);
    for (int i = 0; i < 500; ++i) { /* gone once its worker has let go of it */
        meshcore_map_zone_status(&js);
        if (!js.active)
            break;
        struct timespec ms = {0, 2000000};
        nanosleep(&ms, NULL);
    }
    CHECK(!js.active);
    unsigned int calls = __atomic_load_n(&online_calls, __ATOMIC_SEQ_CST);
    /* Internet lost: the same view comes from the cache, nothing is asked. */
    meshcore_map_set_network(false);
    meshcore_map_pan(map, 1, 0);
    settle(display, map);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn >= 15 && strcmp(snap.indicator, "CACHE") == 0);
    CHECK(__atomic_load_n(&online_calls, __ATOMIC_SEQ_CST) == calls);
    /* Back online, somewhere new, with a key the provider refuses. */
    __atomic_store_n(&online_status, 401, __ATOMIC_SEQ_CST);
    meshcore_map_set_network(true);
    CHECK(meshcore_map_set_view(map, (meshcore_geo_point_t){-33.86, 151.21}, 12, "SYDNEY"));
    for (int i = 0; i < 400; ++i) {
        settle(display, map);
        if (meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY)->status == MESHCORE_KEY_INVALID)
            break;
        struct timespec ms = {0, 5000000};
        nanosleep(&ms, NULL);
    }
    settle(display, map);
    CHECK(meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY)->status == MESHCORE_KEY_INVALID);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.tiles_drawn == 0);
    CHECK(strcmp(snap.note, "Geoapify Dark Matter : clé API invalide (Options > Carte)") == 0);
    lv_obj_delete(nav);
    meshcore_map_set_network(false);
    meshcore_keys_erase(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY);
    meshcore_map_keys_changed();
    meshcore_map_set_storage(NULL);
    meshcore_map_shutdown();
    lv_display_delete(display);
}

/* ---- Position, reticle and what3words ------------------------------------------------ */

static unsigned int w3w_calls;
static meshcore_http_outcome_t w3w_get(void *context, const meshcore_http_request_t *rq, meshcore_http_response_t *rs,
                                       meshcore_http_cancel_t cancel, void *user)
{
    (void)context;
    (void)cancel;
    (void)user;
    rs->max_age = -1;
    rs->size = 0;
    if (strcmp(rq->host, MESHCORE_W3W_HOST) != 0) { /* no tile here */
        rs->status = 404;
        return rs->outcome = MESHCORE_HTTP_DONE;
    }
    __atomic_add_fetch(&w3w_calls, 1U, __ATOMIC_SEQ_CST);
    char body[512];
    if (strstr(rq->path, "key=BADKEY88") != NULL) {
        rs->status = 401;
        snprintf(body, sizeof(body), "{\"error\":{\"code\":\"InvalidKey\"}}");
    } else if (strstr(rq->path, "convert-to-3wa") != NULL) {
        double lat = 0, lng = 0;
        CHECK(sscanf(strstr(rq->path, "coordinates=") + 12, "%lf%%2C%lf", &lat, &lng) == 2);
        rs->status = 200;
        snprintf(body, sizeof(body),
                 "{\"country\":\"FR\",\"nearestPlace\":\"Paris\",\"coordinates\":{\"lng\":%.6f,\"lat\":%.6f},"
                 "\"words\":\"index.home.raft\"}",
                 lng, lat);
    } else if (strstr(rq->path, "words=lampe.forme.ville&") != NULL) {
        rs->status = 200;
        snprintf(body, sizeof(body), "{\"country\":\"FR\",\"nearestPlace\":\"Marmande\",\"coordinates\":{\"lng\":0.166,"
                                     "\"lat\":44.4985},\"words\":\"lampe.forme.ville\"}");
    } else {
        rs->status = 400;
        snprintf(body, sizeof(body), "{\"error\":{\"code\":\"BadWords\"}}");
    }
    rs->size = strlen(body);
    CHECK(rs->size < rs->capacity);
    memcpy(rs->body, body, rs->size);
    return rs->outcome = MESHCORE_HTTP_DONE;
}

static bool wait_w3w(uint32_t serial, meshcore_w3w_result_t *r)
{
    for (int i = 0; i < 400; ++i) {
        if (meshcore_map_w3w_answer(serial, r))
            return true;
        run(20);
        struct timespec ms = {0, 2000000};
        nanosleep(&ms, NULL);
    }
    return false;
}

static bool near(meshcore_geo_point_t a, meshcore_geo_point_t b, double eps)
{
    return fabs(a.latitude - b.latitude) < eps && fabs(a.longitude - b.longitude) < eps;
}

/* No reticle before a position; pointed, fixed and GPS positions with their
 * priorities, the glide to each, the reticle locking; what3words through
 * the map's transport: refusals, words of a point, point of words, unknown
 * words, key check and refused key; Options > Carte > POSITION: GPS switch,
 * fixed position typed as coordinates and as a what3words address. */
static void test_position(void)
{
    lv_display_t *display = lv_display_create(1280, 720);
    CHECK(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, frame, NULL, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    meshcore_map_set_storage(NULL);
    meshcore_http_transport_t t = {"test", false, w3w_get, NULL};
    CHECK(meshcore_map_set_transport(&t));
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(nav && meshcore_navigation_select(nav, MESHCORE_TAB_MAP));
    run(1400);
    lv_obj_t *map = meshcore_navigation_get_map(nav);
    meshcore_map_snapshot_t snap;
    meshcore_map_position_t pos;
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_NONE && meshcore_map_snapshot(map, &snap) && snap.position == 0);
    CHECK(strstr(snap.status, "POSITION PAR DÉFAUT") != NULL);

    /* Pointed: the reticle locks, the map glides there. */
    meshcore_geo_point_t bordeaux = {44.8378, -0.5792}, marmande = {44.4985, 0.1660}, paris = {48.8566, 2.3522};
    CHECK(meshcore_map_point_at(bordeaux, NULL) && !meshcore_map_point_at((meshcore_geo_point_t){89.5, 0}, NULL));
    run(60);
    CHECK(meshcore_map_snapshot(map, &snap) && snap.position == MESHCORE_MAP_POSITION_POINTED && snap.reticle_locking);
    run(1500);
    CHECK(meshcore_map_snapshot(map, &snap) && near(snap.centre, bordeaux, 1e-4) && !snap.reticle_locking);
    CHECK(strstr(snap.status, "POSITION POINTÉE") != NULL);
    lv_refr_now(display); /* drawn without trouble, pulse included */
    run(2600);
    lv_refr_now(display);

    /* Fixed (Options): newer than the pointed one, so it wins; glide and zoom. */
    meshcore_map_config_t c = *meshcore_map_config();
    c.fixed_set = true;
    c.fixed = marmande;
    snprintf(c.fixed_words, sizeof(c.fixed_words), "///Lampe.Forme.Ville"); /* normalised on the way */
    meshcore_map_set_config(&c);
    CHECK(strcmp(meshcore_map_config()->fixed_words, "lampe.forme.ville") == 0);
    run(700);
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_FIXED && strcmp(pos.words, "lampe.forme.ville") == 0);
    CHECK(meshcore_map_snapshot(map, &snap) && near(snap.centre, marmande, 1e-4) && snap.zoom >= 14);
    /* GPS: wins while on; off gives the fixed one back; lost likewise. */
    meshcore_map_set_position(paris, true);
    run(700);
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_GPS && pos.gps_fix && near(pos.point, paris, 1e-9));
    CHECK(meshcore_map_snapshot(map, &snap) && near(snap.centre, paris, 1e-4)); /* the first fix */
    meshcore_map_set_position(bordeaux, true); /* later fixes move the reticle, not the view */
    run(700);
    CHECK(meshcore_map_snapshot(map, &snap) && near(snap.centre, paris, 1e-4) && near(snap.position_point, bordeaux, 1e-9));
    c = *meshcore_map_config();
    c.gps_enabled = false;
    meshcore_map_set_config(&c);
    run(700);
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_FIXED && meshcore_map_snapshot(map, &snap) && near(snap.centre, marmande, 1e-4));
    c.gps_enabled = true;
    meshcore_map_set_config(&c);
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_GPS);
    meshcore_map_gps_lost();
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_FIXED && !pos.gps_fix);
    /* A newer pointed position wins over the fixed one. */
    CHECK(meshcore_map_point_at(paris, "index.home.raft"));
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_POINTED && strcmp(pos.words, "index.home.raft") == 0);

    /* what3words refusals, then requests. */
    meshcore_map_set_network(false);
    CHECK(meshcore_map_w3w_refusal() != NULL && meshcore_map_w3w_name(paris) == 0);
    meshcore_map_set_network(true);
    CHECK(strstr(meshcore_map_w3w_refusal(), "clé what3words absente") != NULL);
    CHECK(meshcore_keys_save(meshcore_map_keys(), MESHCORE_KEY_W3W, "TESTKEY8") == MESHCORE_KEY_SAVED);
    meshcore_map_keys_changed();
    CHECK(meshcore_map_w3w_refusal() == NULL);
    meshcore_w3w_result_t r;
    uint32_t serial = meshcore_map_w3w_name(paris);
    CHECK(serial != 0 && wait_w3w(serial, &r) && r.status == MESHCORE_W3W_OK && strcmp(r.words, "index.home.raft") == 0);
    CHECK(!meshcore_map_w3w_answer(serial, &r)); /* once */
    serial = meshcore_map_w3w_locate("lampe.forme.ville");
    CHECK(serial != 0 && wait_w3w(serial, &r) && r.status == MESHCORE_W3W_OK && near(r.point, marmande, 1e-6));
    CHECK(strcmp(r.nearest, "Marmande") == 0);
    serial = meshcore_map_w3w_locate("fake.fake.fake");
    CHECK(serial != 0 && wait_w3w(serial, &r) && r.status == MESHCORE_W3W_UNKNOWN);
    CHECK(meshcore_map_w3w_locate("not three") == 0);
    CHECK(meshcore_map_check_key(MESHCORE_KEY_W3W));
    for (int i = 0; i < 400 && meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_W3W)->status == MESHCORE_KEY_CHECKING; ++i) {
        run(20);
        struct timespec ms = {0, 2000000};
        nanosleep(&ms, NULL);
    }
    CHECK(meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_W3W)->status == MESHCORE_KEY_VALID);
    CHECK(!meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_W3W)->simulated);
    CHECK(meshcore_keys_save(meshcore_map_keys(), MESHCORE_KEY_W3W, "BADKEY88") == MESHCORE_KEY_SAVED);
    meshcore_map_keys_changed();
    serial = meshcore_map_w3w_name(paris);
    CHECK(serial != 0 && wait_w3w(serial, &r) && r.status == MESHCORE_W3W_KEY_REFUSED);
    CHECK(meshcore_keys_info(meshcore_map_keys(), MESHCORE_KEY_W3W)->status == MESHCORE_KEY_INVALID); /* told by the answer */
    c = *meshcore_map_config();
    c.offline_only = true;
    meshcore_map_set_config(&c);
    CHECK(strstr(meshcore_map_w3w_refusal(), "hors ligne strict") != NULL && meshcore_map_check_key(MESHCORE_KEY_W3W) == false);
    c.offline_only = false;
    meshcore_map_set_config(&c);
    CHECK(meshcore_keys_save(meshcore_map_keys(), MESHCORE_KEY_W3W, "TESTKEY8") == MESHCORE_KEY_SAVED);
    meshcore_map_keys_changed();

    /* Options > Carte > POSITION (on the Options page: leaving it closes the sheet). */
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS));
    run(200);
    lv_obj_t *section = meshcore_settings_map(meshcore_navigation_get_settings(nav));
    meshcore_map_settings_snapshot_t ms;
    CHECK(section && meshcore_map_settings_open(section) && meshcore_map_settings_snapshot(section, &ms));
    CHECK(ms.gps && lv_obj_has_state(ms.gps, LV_STATE_CHECKED) && strstr(ms.gps_note, "GPS actif") != NULL);
    CHECK(strstr(ms.fixed_text, "///lampe.forme.ville") != NULL);
    lv_obj_remove_state(ms.gps, LV_STATE_CHECKED);
    lv_obj_send_event(ms.gps, LV_EVENT_VALUE_CHANGED, NULL);
    CHECK(!meshcore_map_config()->gps_enabled && meshcore_map_settings_snapshot(section, &ms));
    CHECK(strstr(ms.gps_note, "GPS désactivé") != NULL);
    /* Coordinates: no request, set at once. */
    unsigned int calls = __atomic_load_n(&w3w_calls, __ATOMIC_SEQ_CST);
    lv_obj_send_event(ms.fixed_edit, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open && ms.editing_position);
    CHECK(strcmp(ms.editor_title, "POSITION FIXE") == 0 && !meshcore_field_is_sensitive(ms.field));
    CHECK(strcmp(lv_textarea_get_text(ms.field), "///lampe.forme.ville") == 0); /* the current one to start from */
    lv_textarea_set_text(ms.field, "nimporte quoi 12");
    lv_obj_send_event(ms.editor_save, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open && strstr(ms.editor_status, "Format") != NULL);
    lv_textarea_set_text(ms.field, "44,8378; -0,5792");
    lv_obj_send_event(ms.editor_save, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.editor_open);
    CHECK(meshcore_map_config()->fixed_set && near(meshcore_map_config()->fixed, bordeaux, 1e-9) &&
          meshcore_map_config()->fixed_words[0] == '\0');
    CHECK(__atomic_load_n(&w3w_calls, __ATOMIC_SEQ_CST) == calls);
    meshcore_map_position(&pos);
    CHECK(pos.source == MESHCORE_MAP_POSITION_FIXED && near(pos.point, bordeaux, 1e-9));
    /* A what3words address: resolved online, then set. Unknown: said, kept open. */
    lv_obj_send_event(ms.fixed_edit, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open && meshcore_field_is_sensitive(ms.field) == false);
    lv_textarea_set_text(ms.field, "fake.fake.fake");
    lv_obj_send_event(ms.editor_save, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 200 && meshcore_map_settings_snapshot(section, &ms) && ms.locating; ++i) {
        run(20);
        struct timespec ms_ = {0, 2000000};
        nanosleep(&ms_, NULL);
    }
    run(400);
    CHECK(meshcore_map_settings_snapshot(section, &ms));
    CHECK(ms.editor_open && strstr(ms.editor_status, "inconnue") != NULL);
    lv_textarea_set_text(ms.field, "///lampe.forme.ville");
    lv_obj_send_event(ms.editor_save, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 200 && meshcore_map_settings_snapshot(section, &ms) && ms.editor_open; ++i) {
        run(20);
        struct timespec ms_ = {0, 2000000};
        nanosleep(&ms_, NULL);
    }
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.editor_open);
    CHECK(strcmp(meshcore_map_config()->fixed_words, "lampe.forme.ville") == 0 &&
          near(meshcore_map_config()->fixed, marmande, 1e-6));
    CHECK(strstr(ms.fixed_text, "///lampe.forme.ville") != NULL);
    /* The key editor is sensitive again afterwards. */
    lv_obj_send_event(ms.key_edit[MESHCORE_KEY_W3W], LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.editor_open && !ms.editing_position);
    CHECK(meshcore_field_is_sensitive(ms.field) && ms.editor_reveal != NULL && strcmp(ms.editor_title, "CLÉ WHAT3WORDS") == 0);
    meshcore_map_settings_dismiss(section);
    /* EFFACER: no fixed position; the GPS back on. */
    meshcore_map_settings_open(section);
    CHECK(meshcore_map_settings_snapshot(section, &ms));
    lv_obj_send_event(ms.fixed_clear, LV_EVENT_CLICKED, NULL);
    CHECK(!meshcore_map_config()->fixed_set);
    meshcore_map_settings_dismiss(section);
    c = *meshcore_map_config();
    c.gps_enabled = true;
    meshcore_map_set_config(&c);

    lv_obj_delete(nav);
    meshcore_map_set_network(false);
    meshcore_keys_erase(meshcore_map_keys(), MESHCORE_KEY_W3W);
    meshcore_map_keys_changed();
    meshcore_map_shutdown();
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
    /* JPEG tiles through TJpgDec: colours kept, damaged files refused. */
    static uint16_t px[MESHCORE_TILE_PIXELS];
    CHECK(meshcore_tile_jpeg_decode(tile_jpeg, sizeof(tile_jpeg), px));
    unsigned int r = px[64 * 256 + 40] >> 11, g = (px[64 * 256 + 40] >> 5) & 63, b = px[64 * 256 + 40] & 31;
    CHECK(abs((int)r - 200 / 8) <= 1 && abs((int)g - 40 / 4) <= 2 && abs((int)b - 120 / 8) <= 1);
    g = (px[64 * 256 + 200] >> 5) & 63;
    CHECK(abs((int)g - 180 / 4) <= 2);
    CHECK(!meshcore_tile_jpeg_decode(tile_jpeg, 100, px) && !meshcore_tile_jpeg_decode(NULL, 0, px));
    static uint16_t through[MESHCORE_TILE_PIXELS];
    static uint8_t work[MESHCORE_PNG_WORK_SIZE(256, 256)];
    CHECK(meshcore_tiles_decode_any(tile_jpeg, sizeof(tile_jpeg), through, work, sizeof(work), meshcore_tile_jpeg_decode));
    CHECK(memcmp(px, through, sizeof(px)) == 0);
    test_screen(1280, 720, root);
    test_screen(320, 480, root);
    test_online(root);
    test_position();
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_deinit();
    puts("Map: backdrop, tiles, graticule, notes, pan, zoom, recentre, compact, lifetime, positions, reticle and what3words passed");
    return EXIT_SUCCESS;
}
