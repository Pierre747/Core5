#include "meshcore_map.h"
#include "app/meshcore_tiles.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* LVGL's image cache API (src/misc/cache/instance/lv_image_cache.h), not
 * exported by lvgl.h in this version. */
void lv_image_cache_drop(const void *src);

#define PAGE_COLOR 0x080810   /* page ground: the map fades into it */
#define TILE_SLOTS 32U        /* more than the tiles of one 1280 × 720 view */
#define DOUBLE_TAP_MS 350U
#define DEFAULT_ZOOM 12U

typedef struct {
    lv_obj_t *workspace, *map, *zoom_in, *zoom_out, *recentre, *status, *note;
    meshcore_tiles_t tiles;
    bool has_tiles;
    lv_image_dsc_t images[TILE_SLOTS]; /* one descriptor per tile drawn in a frame */
    double cx, cy;                     /* centre, world pixels at zoom */
    unsigned int zoom, home_zoom;
    meshcore_geo_point_t home;
    char label[48];
    unsigned int drawn, missing, last_loads;
    uint32_t last_tap;
    bool compact;
} map_t;

static char storage_root[MESHCORE_TILES_ROOT_SIZE];

void meshcore_map_set_storage(const char *root)
{
    if (root == NULL || strlen(root) >= sizeof(storage_root))
        storage_root[0] = '\0';
    else
        memcpy(storage_root, root, strlen(root) + 1U);
}

static map_t *state(lv_obj_t *map) { return map ? lv_obj_get_user_data(map) : NULL; }

/* ---- Drawing ------------------------------------------------------------------- */

static void line(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width, uint32_t color,
                 lv_opa_t opa)
{
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = lv_color_hex(color);
    l.opa = opa;
    l.width = width;
    l.p1.x = x1;
    l.p1.y = y1;
    l.p2.x = x2;
    l.p2.y = y2;
    lv_draw_line(layer, &l);
}

static void tag(map_t *s, lv_layer_t *layer, int32_t x, int32_t y, const char *text)
{
    lv_draw_label_dsc_t l;
    lv_draw_label_dsc_init(&l);
    l.font = s->compact ? meshcore_typography_micro() : meshcore_typography_mono();
    l.color = lv_color_hex(0xA996D6);
    l.opa = 170;
    l.text = text;
    l.text_local = 1;
    lv_area_t area = {x, y, x + 120, y + 16};
    lv_draw_label(layer, &l, &area);
}

/* Graticule: lines of latitude and longitude about every 100 px or more,
 * every fifth one brighter, with their values; always drawn, over the
 * tiles too, as on a military map. */
static void graticule(map_t *s, lv_layer_t *layer, const lv_area_t *a, double left, double top)
{
    static const double steps[] = {10, 5, 2, 1, 0.5, 0.2, 0.1, 0.05, 0.02, 0.01, 0.005, 0.002, 0.001};
    double world = meshcore_geo_world_size(s->zoom), step = steps[0];
    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i)
        if (steps[i] / 360.0 * world >= (s->compact ? 60.0 : 100.0))
            step = steps[i];
    int32_t w = lv_area_get_width(a), h = lv_area_get_height(a);
    int decimals = step >= 1 ? 0 : step >= 0.1 ? 1 : step >= 0.01 ? 2 : 3;
    int32_t inset = s->compact ? 40 : 112; /* clear of the faded edge */
    meshcore_geo_point_t nw = meshcore_geo_from_pixel(left, top, s->zoom);
    meshcore_geo_point_t se = meshcore_geo_from_pixel(left + w, top + h, s->zoom);
    char text[24];
    double lon0 = floor(nw.longitude / step) * step;
    for (int k = 0; k < 64; ++k) {
        double lon = lon0 + k * step, px, py;
        if (lon > se.longitude + step || lon > 180.0)
            break;
        if (!meshcore_geo_to_pixel((meshcore_geo_point_t){0, lon}, s->zoom, &px, &py))
            continue;
        int32_t x = a->x1 + (int32_t)lround(px - left);
        bool major = labs(lround(lon / step)) % 5 == 0;
        line(layer, x, a->y1, x, a->y2, 1, 0x9A6BE8, major ? 110 : 55);
        snprintf(text, sizeof(text), "%.*f°%c", decimals, fabs(lon), lon < 0 ? 'W' : 'E');
        if (x > a->x1 + inset && x < a->x2 - inset - 60)
            tag(s, layer, x + 4, a->y2 - inset, text);
    }
    double lat0 = floor(se.latitude / step) * step;
    for (int k = 0; k < 64; ++k) {
        double lat = lat0 + k * step, px, py;
        if (lat > nw.latitude + step || lat > 85.0)
            break;
        if (lat < -85.0 || !meshcore_geo_to_pixel((meshcore_geo_point_t){lat, 0}, s->zoom, &px, &py))
            continue;
        int32_t y = a->y1 + (int32_t)lround(py - top);
        bool major = labs(lround(lat / step)) % 5 == 0;
        line(layer, a->x1, y, a->x2, y, 1, 0x9A6BE8, major ? 110 : 55);
        snprintf(text, sizeof(text), "%.*f°%c", decimals, fabs(lat), lat < 0 ? 'S' : 'N');
        if (y > a->y1 + inset * 2 && y < a->y2 - inset - 20)
            tag(s, layer, a->x1 + inset, y - 16, text);
    }
}

/* Edges: four bands from the page colour to transparent, so the map
 * dissolves into the page. */
static void fade(map_t *s, lv_layer_t *layer, const lv_area_t *a)
{
    int32_t band = s->compact ? 36 : 96;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0].color = lv_color_hex(PAGE_COLOR);
    d.bg_grad.stops[1].color = lv_color_hex(PAGE_COLOR);
    d.bg_grad.stops[0].frac = 0;
    d.bg_grad.stops[1].frac = 255;
    const struct {
        lv_grad_dir_t dir;
        bool reverse;
        lv_area_t area;
    } bands[] = {
        {LV_GRAD_DIR_VER, false, {a->x1, a->y1, a->x2, a->y1 + band * 2}}, /* deeper at the top: titles */
        {LV_GRAD_DIR_VER, true, {a->x1, a->y2 - band, a->x2, a->y2}},
        {LV_GRAD_DIR_HOR, false, {a->x1, a->y1, a->x1 + band, a->y2}},
        {LV_GRAD_DIR_HOR, true, {a->x2 - band, a->y1, a->x2, a->y2}},
    };
    for (size_t i = 0; i < sizeof(bands) / sizeof(bands[0]); ++i) {
        d.bg_grad.dir = bands[i].dir;
        d.bg_grad.stops[0].opa = bands[i].reverse ? LV_OPA_TRANSP : LV_OPA_COVER;
        d.bg_grad.stops[1].opa = bands[i].reverse ? LV_OPA_COVER : LV_OPA_TRANSP;
        lv_draw_rect(layer, &d, &bands[i].area);
    }
}

static void reticle(map_t *s, lv_layer_t *layer, int32_t x, int32_t y)
{
    int32_t r = s->compact ? 7 : 11, t = s->compact ? 5 : 8;
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.color = lv_color_hex(0xC99AFF);
    arc.width = 2;
    arc.center.x = x;
    arc.center.y = y;
    arc.radius = (uint16_t)r;
    arc.start_angle = 0;
    arc.end_angle = 360;
    lv_draw_arc(layer, &arc);
    line(layer, x - r - t, y, x - r - 2, y, 2, 0xC99AFF, LV_OPA_COVER);
    line(layer, x + r + 2, y, x + r + t, y, 2, 0xC99AFF, LV_OPA_COVER);
    line(layer, x, y - r - t, x, y - r - 2, 2, 0xC99AFF, LV_OPA_COVER);
    line(layer, x, y + r + 2, x, y + r + t, 2, 0xC99AFF, LV_OPA_COVER);
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = lv_color_hex(0xE2CCFF);
    dot.radius = LV_RADIUS_CIRCLE;
    lv_area_t c = {x - 2, y - 2, x + 2, y + 2};
    lv_draw_rect(layer, &dot, &c);
}

/* Scale bar: a round length (1, 2 or 5 × 10^n m) of 60 to 150 px. */
static void scale_bar(map_t *s, lv_layer_t *layer, int32_t x, int32_t y)
{
    meshcore_geo_point_t c = meshcore_geo_from_pixel(s->cx, s->cy, s->zoom);
    double mpp = meshcore_geo_metres_per_pixel(c.latitude, s->zoom), metres = 1;
    double target = mpp * (s->compact ? 70 : 120);
    while (metres * 10 <= target)
        metres *= 10;
    if (metres * 5 <= target)
        metres *= 5;
    else if (metres * 2 <= target)
        metres *= 2;
    int32_t len = (int32_t)lround(metres / mpp);
    line(layer, x, y, x + len, y, 2, 0xD9C4FF, LV_OPA_COVER);
    line(layer, x, y - 5, x, y + 1, 2, 0xD9C4FF, LV_OPA_COVER);
    line(layer, x + len, y - 5, x + len, y + 1, 2, 0xD9C4FF, LV_OPA_COVER);
    char text[24];
    if (metres >= 1000)
        snprintf(text, sizeof(text), "%g km", metres / 1000);
    else
        snprintf(text, sizeof(text), "%g m", metres);
    lv_draw_label_dsc_t l;
    lv_draw_label_dsc_init(&l);
    l.font = s->compact ? meshcore_typography_micro() : meshcore_typography_mono();
    l.color = lv_color_hex(0xD9C4FF);
    l.text = text;
    l.text_local = 1;
    lv_area_t area = {x, y - 22, x + 160, y - 6};
    lv_draw_label(layer, &l, &area);
}

static void draw_map(lv_event_t *e)
{
    map_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (s == NULL || layer == NULL)
        return;
    lv_area_t a;
    lv_obj_get_coords(s->map, &a);
    int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    double left = s->cx - w / 2.0, top = s->cy - h / 2.0;
    double world = meshcore_geo_world_size(s->zoom);
    lv_draw_rect_dsc_t ground;
    lv_draw_rect_dsc_init(&ground);
    ground.bg_color = lv_color_hex(0x06060B);
    lv_draw_rect(layer, &ground, &a);

    /* Tiles of the view; the cache keeps them all for this frame. */
    s->drawn = s->missing = 0;
    long tx0 = (long)floor(left / MESHCORE_TILE_SIDE), ty0 = (long)floor(top / MESHCORE_TILE_SIDE);
    long tx1 = (long)floor((left + w - 1) / MESHCORE_TILE_SIDE), ty1 = (long)floor((top + h - 1) / MESHCORE_TILE_SIDE);
    long n = (long)(world / MESHCORE_TILE_SIDE);
    const uint16_t *found[TILE_SLOTS];
    lv_area_t where[TILE_SLOTS];
    unsigned int count = 0;
    for (long ty = ty0; ty <= ty1; ++ty)
        for (long tx = tx0; tx <= tx1; ++tx) {
            if (ty < 0 || ty >= n) {
                continue; /* beyond the poles: ground only */
            }
            long wx = ((tx % n) + n) % n; /* wraps around the antimeridian */
            const uint16_t *pixels =
                s->has_tiles && count < TILE_SLOTS ? meshcore_tiles_get(&s->tiles, s->zoom, (uint32_t)wx, (uint32_t)ty)
                                                   : NULL;
            if (pixels == NULL) {
                ++s->missing;
                continue;
            }
            found[count] = pixels;
            int32_t x = a.x1 + (int32_t)lround(tx * (double)MESHCORE_TILE_SIDE - left);
            int32_t y = a.y1 + (int32_t)lround(ty * (double)MESHCORE_TILE_SIDE - top);
            where[count] = (lv_area_t){x, y, x + MESHCORE_TILE_SIDE - 1, y + MESHCORE_TILE_SIDE - 1};
            ++count;
        }
    /* A slot refilled since the last frame holds new pixels at the same
     * address: drop LVGL's cached copies before drawing. */
    if (s->has_tiles && s->tiles.loads != s->last_loads) {
        lv_image_cache_drop(NULL);
        s->last_loads = s->tiles.loads;
    }
    for (unsigned int i = 0; i < count; ++i) {
        lv_image_dsc_t *img = &s->images[i];
        memset(img, 0, sizeof(*img));
        img->header.magic = LV_IMAGE_HEADER_MAGIC;
        img->header.cf = LV_COLOR_FORMAT_RGB565;
        img->header.w = MESHCORE_TILE_SIDE;
        img->header.h = MESHCORE_TILE_SIDE;
        img->header.stride = MESHCORE_TILE_SIDE * 2;
        img->data_size = MESHCORE_TILE_BYTES;
        img->data = (const uint8_t *)found[i];
        lv_draw_image_dsc_t d;
        lv_draw_image_dsc_init(&d);
        d.src = img;
        lv_draw_image(layer, &d, &where[i]);
        ++s->drawn;
    }
    graticule(s, layer, &a, left, top);
    fade(s, layer, &a);
    reticle(s, layer, a.x1 + w / 2, a.y1 + h / 2);
    scale_bar(s, layer, a.x1 + (s->compact ? 14 : 52), a.y2 - (s->compact ? 42 : 50));
}

/* ---- Texts and view ------------------------------------------------------------- */

static void refresh(map_t *s)
{
    meshcore_geo_point_t c = meshcore_geo_from_pixel(s->cx, s->cy, s->zoom);
    char where[MESHCORE_GEO_TEXT_SIZE], text[96];
    meshcore_geo_format(c, where);
    if (s->label[0] != '\0' && !s->compact) /* compact: the coordinates only */
        snprintf(text, sizeof(text), "%s  •  Z%u  •  %s", where, s->zoom, s->label);
    else
        snprintf(text, sizeof(text), "%s  •  Z%u", where, s->zoom);
    lv_label_set_text(s->status, text);
    lv_obj_set_state(s->zoom_in, LV_STATE_DISABLED, s->zoom >= MESHCORE_GEO_MAX_ZOOM);
    lv_obj_set_state(s->zoom_out, LV_STATE_DISABLED, s->zoom <= MESHCORE_GEO_MIN_ZOOM);
    lv_obj_invalidate(s->map);
}

/* Attribution with tiles, otherwise where they go. */
static const char *note_for(const map_t *s)
{
    return s->drawn > 0              ? "(c) OpenStreetMap • données ODbL"
           : storage_root[0] == '\0' ? "Carte hors ligne absente • tuiles à copier dans /core5/maps de la microSD"
                                     : "Pas de tuile ici sur la microSD • quadrillage de repli (docs/MAPS.md)";
}

static void update_note(void *user_data)
{
    map_t *s = user_data;
    const char *note = note_for(s);
    if (strcmp(lv_label_get_text(s->note), note) != 0)
        lv_label_set_text(s->note, note);
}

/* After a frame: the note follows, but not from inside the rendering. */
static void draw_done(lv_event_t *e)
{
    map_t *s = lv_event_get_user_data(e);
    if (strcmp(lv_label_get_text(s->note), note_for(s)) != 0) {
        lv_async_call_cancel(update_note, s);
        lv_async_call(update_note, s);
    }
}

static void zoom_at(map_t *s, int delta, double fx, double fy)
{
    int z = (int)s->zoom + delta;
    if (z < MESHCORE_GEO_MIN_ZOOM)
        z = MESHCORE_GEO_MIN_ZOOM;
    if (z > MESHCORE_GEO_MAX_ZOOM)
        z = MESHCORE_GEO_MAX_ZOOM;
    if ((unsigned int)z == s->zoom)
        return;
    /* The focal point (world pixels) stays under the finger. */
    double k = ldexp(1.0, z - (int)s->zoom);
    s->cx = fx * k + (s->cx - fx);
    s->cy = fy * k + (s->cy - fy);
    s->zoom = (unsigned int)z;
    refresh(s);
}

void meshcore_map_pan(lv_obj_t *map, int32_t dx, int32_t dy)
{
    map_t *s = state(map);
    if (s == NULL || (dx == 0 && dy == 0))
        return;
    double world = meshcore_geo_world_size(s->zoom);
    s->cx = fmod(s->cx - dx, world);
    if (s->cx < 0)
        s->cx += world;
    s->cy -= dy;
    if (s->cy < 0)
        s->cy = 0;
    if (s->cy > world)
        s->cy = world;
    refresh(s);
}

bool meshcore_map_zoom(lv_obj_t *map, int delta)
{
    map_t *s = state(map);
    if (s == NULL)
        return false;
    unsigned int before = s->zoom;
    zoom_at(s, delta, s->cx, s->cy);
    return s->zoom != before;
}

bool meshcore_map_set_view(lv_obj_t *map, meshcore_geo_point_t centre, unsigned int zoom, const char *label)
{
    map_t *s = state(map);
    if (s == NULL || !meshcore_geo_valid(centre))
        return false;
    if (zoom < MESHCORE_GEO_MIN_ZOOM)
        zoom = MESHCORE_GEO_MIN_ZOOM;
    if (zoom > MESHCORE_GEO_MAX_ZOOM)
        zoom = MESHCORE_GEO_MAX_ZOOM;
    s->zoom = zoom;
    meshcore_geo_to_pixel(centre, zoom, &s->cx, &s->cy);
    s->home = centre;
    s->home_zoom = zoom;
    snprintf(s->label, sizeof(s->label), "%s", label ? label : "");
    refresh(s);
    return true;
}

/* ---- Input ------------------------------------------------------------------------ */

static void map_event(lv_event_t *e)
{
    map_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (code == LV_EVENT_PRESSING && indev != NULL) {
        lv_point_t v;
        lv_indev_get_vect(indev, &v);
        meshcore_map_pan(s->map, v.x, v.y);
    } else if (code == LV_EVENT_SHORT_CLICKED && indev != NULL) {
        uint32_t now = lv_tick_get();
        if (s->last_tap != 0 && lv_tick_diff(now, s->last_tap) <= DOUBLE_TAP_MS) {
            lv_point_t p;
            lv_area_t a;
            lv_indev_get_point(indev, &p);
            lv_obj_get_coords(s->map, &a);
            double fx = s->cx + (p.x - (a.x1 + lv_area_get_width(&a) / 2.0));
            double fy = s->cy + (p.y - (a.y1 + lv_area_get_height(&a) / 2.0));
            zoom_at(s, 1, fx, fy);
            s->last_tap = 0;
        } else {
            s->last_tap = now;
        }
    }
}

static void zoom_in_clicked(lv_event_t *e) { meshcore_map_zoom(((map_t *)lv_event_get_user_data(e))->map, 1); }
static void zoom_out_clicked(lv_event_t *e) { meshcore_map_zoom(((map_t *)lv_event_get_user_data(e))->map, -1); }

static void recentre_clicked(lv_event_t *e)
{
    map_t *s = lv_event_get_user_data(e);
    s->zoom = s->home_zoom;
    meshcore_geo_to_pixel(s->home, s->zoom, &s->cx, &s->cy);
    refresh(s);
}

static void map_deleted(lv_event_t *e)
{
    lv_obj_t *map = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != map)
        return;
    map_t *s = lv_obj_get_user_data(map);
    lv_obj_set_user_data(map, NULL);
    if (s != NULL) {
        lv_async_call_cancel(update_note, s);
        meshcore_tiles_free(&s->tiles);
        lv_image_cache_drop(NULL); /* no cached copy of freed pixels */
        lv_free(s);
    }
}

/* ---- Construction ------------------------------------------------------------------ */

static lv_obj_t *control(map_t *s, const char *symbol, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_obj_create(s->map);
    lv_obj_t *l = b ? lv_label_create(b) : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_clickable(b, true);
    lv_obj_set_size(b, s->compact ? 34 : 48, s->compact ? 34 : 48);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0x7B5BB0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(b, 225, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
    lv_obj_set_style_opa(b, 110, LV_STATE_DISABLED);
    lv_label_set_text(l, symbol);
    lv_obj_set_style_text_font(l, meshcore_typography_controls(), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xE2CCFF), 0);
    lv_obj_center(l);
    return b;
}

lv_obj_t *meshcore_map_create(lv_obj_t *workspace)
{
    lv_obj_t *body = meshcore_workspace_body(workspace);
    map_t *s = body ? lv_zalloc(sizeof(*s)) : NULL;
    if (s == NULL)
        return NULL;
    s->workspace = workspace;
    s->compact = meshcore_ui_compact(workspace);
    s->map = lv_obj_create(body);
    if (s->map == NULL) {
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(s->map, s);
    if (lv_obj_add_event_cb(s->map, map_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(s->map, NULL);
        lv_free(s);
        lv_obj_delete(s->map);
        return NULL;
    }
    meshcore_ui_surface(s->map);
    lv_obj_set_size(s->map, lv_pct(100), lv_pct(100));
    lv_obj_set_clickable(s->map, true);
    /* A drag moves the map, never the tabs. */
    lv_obj_set_scroll_chain_hor(s->map, false);
    lv_obj_set_scroll_chain_ver(s->map, false);
    if (storage_root[0] != '\0')
        s->has_tiles = meshcore_tiles_init(&s->tiles, storage_root, TILE_SLOTS);
    if (storage_root[0] != '\0' && !s->has_tiles)
        LV_LOG_WARN("Map tiles: no memory for the cache, graticule only");
    s->zoom_in = control(s, LV_SYMBOL_PLUS, zoom_in_clicked);
    s->zoom_out = s->zoom_in ? control(s, LV_SYMBOL_MINUS, zoom_out_clicked) : NULL;
    s->recentre = s->zoom_out ? control(s, LV_SYMBOL_GPS, recentre_clicked) : NULL;
    const lv_font_t *small = s->compact ? meshcore_typography_micro() : meshcore_typography_mono();
    s->status = s->recentre ? lv_label_create(s->map) : NULL;
    s->note = s->status ? lv_label_create(s->map) : NULL;
    if (s->note == NULL || lv_obj_add_event_cb(s->map, draw_map, LV_EVENT_DRAW_MAIN, s) == NULL ||
        lv_obj_add_event_cb(s->map, draw_done, LV_EVENT_DRAW_POST_END, s) == NULL ||
        lv_obj_add_event_cb(s->map, map_event, LV_EVENT_ALL, s) == NULL)
        goto fail;
    /* Controls on the right, half-way down the free area under the cards'
     * line; status and attribution on the bottom edge. */
    int32_t gap = s->compact ? 6 : 10, side = s->compact ? 34 : 48;
    lv_obj_align(s->zoom_in, LV_ALIGN_RIGHT_MID, s->compact ? -12 : -52, -(side + gap));
    lv_obj_align(s->zoom_out, LV_ALIGN_RIGHT_MID, s->compact ? -12 : -52, 0);
    lv_obj_align(s->recentre, LV_ALIGN_RIGHT_MID, s->compact ? -12 : -52, side + gap);
    lv_obj_set_style_text_font(s->status, small, 0);
    lv_obj_set_style_text_color(s->status, lv_color_hex(0xCBB8EA), 0);
    lv_obj_set_style_text_letter_space(s->status, 1, 0);
    lv_obj_align(s->status, LV_ALIGN_BOTTOM_LEFT, s->compact ? 14 : 52, s->compact ? -8 : -14);
    lv_obj_set_style_text_font(s->note, small, 0);
    lv_obj_set_style_text_color(s->note, lv_color_hex(0x8A7FA3), 0);
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_DOTS);
    if (s->compact) { /* stacked over the coordinates */
        lv_obj_set_width(s->note, lv_pct(90));
        lv_obj_align(s->note, LV_ALIGN_BOTTOM_LEFT, 14, -22);
    } else {
        lv_obj_set_width(s->note, lv_pct(46));
        lv_obj_set_style_text_align(s->note, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(s->note, LV_ALIGN_BOTTOM_RIGHT, -52, -14);
    }
    meshcore_workspace_set_backdrop(workspace, true);
    const char *city = NULL;
    meshcore_geo_point_t home = meshcore_geo_capital("fr", &city); /* interface in French */
    char label[48];
    snprintf(label, sizeof(label), "%s • POSITION PAR DÉFAUT", city);
    for (char *p = label; *p; ++p) /* ASCII capitals; accents left as they are */
        if (*p >= 'a' && *p <= 'z')
            *p = (char)(*p - 'a' + 'A');
    meshcore_map_set_view(s->map, home, DEFAULT_ZOOM, label);
    update_note(s); /* until the first frame */
    return s->map;
fail:
    LV_LOG_ERROR("Cannot assemble the map");
    lv_obj_delete(s->map); /* frees s */
    return NULL;
}

bool meshcore_map_snapshot(lv_obj_t *map, meshcore_map_snapshot_t *out)
{
    map_t *s = state(map);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->centre = meshcore_geo_from_pixel(s->cx, s->cy, s->zoom);
    out->zoom = s->zoom;
    out->storage = s->has_tiles;
    out->tiles_drawn = s->drawn;
    out->tiles_missing = s->missing;
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(s->status));
    snprintf(out->note, sizeof(out->note), "%s", lv_label_get_text(s->note));
    out->zoom_in = s->zoom_in;
    out->zoom_out = s->zoom_out;
    out->recentre = s->recentre;
    return true;
}
