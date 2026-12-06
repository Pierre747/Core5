#include "meshcore_map.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_tile_fetch.h"
#include "app/meshcore_tile_cache.h"
#include "app/meshcore_tiles.h"
#include "app/meshcore_trace.h"
#include "meshcore_input.h"
#include "meshcore_tile_jpeg.h"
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
#define TILE_SLOTS 32U        /* more than the 24 tiles of one 1280 × 720 view */
#define DOUBLE_TAP_MS 350U
#define DEFAULT_ZOOM 12U
#define POLL_MS 40U           /* finished tiles are picked up this often */
#define CARD_TICKS 25U        /* card presence looked at every 25 polls (1 s) */
#define RETRY_TICKS 375U      /* missing tiles asked again every 15 s online */

typedef struct {
    lv_obj_t *workspace, *map, *zoom_in, *zoom_out, *recentre, *status, *note;
    lv_timer_t *timer;
    meshcore_tiles_t *tiles;           /* NULL: no memory, graticule only */
    lv_image_dsc_t images[TILE_SLOTS]; /* one descriptor per tile drawn in a frame */
    double cx, cy;                     /* centre, world pixels at zoom */
    unsigned int zoom, home_zoom;
    meshcore_geo_point_t home;
    char label[48];
    unsigned int drawn, from_cache, from_memory, from_parent, missing, pending;
    unsigned int traced[6]; /* last frame told by the diagnostics */
    uint32_t last_tap, ticks;
    int32_t wheel; /* wheel pixels short of a zoom step */
    bool compact;
} map_t;

/* Shared by the map and Options > Carte: the card, the settings, the
 * basemaps found and the one shown. */
static struct {
    char root[MESHCORE_STORAGE_PATH_SIZE]; /* card root, "" for none */
    meshcore_storage_t card;
    meshcore_map_config_t config;
    bool config_ready;
    meshcore_basemap_list_t basemaps;
    meshcore_basemap_t current;
    bool has_current;
    bool network;     /* Internet reachable */
    map_t *live;      /* the map on screen */
    meshcore_fetcher_t *fetcher; /* NULL: no network transport (tests) */
    bool transport_real;
    meshcore_quota_t quota;      /* Geoapify, 3000 credits a day */
    char pause[96];              /* provider paused, for the note */
    char problem[96];            /* last tile the provider did not give, cleared by a tile */
    bool decode_failed;          /* ... because it did not decode */
    meshcore_tile_memory_t memory; /* tiles downloaded in this session (RAM) */
    bool memory_ready;
} shared;

/* Downloaded tiles in RAM: what makes them appear, with or without a card.
 * Never destroyed (its lock outlives every user); emptied at shutdown. */
static meshcore_tile_memory_t *tile_memory(void)
{
    if (!shared.memory_ready)
        shared.memory_ready = meshcore_tile_memory_init(&shared.memory, 0);
    return shared.memory_ready ? &shared.memory : NULL;
}

static void push_keys(void);
static void resume_job(void);
static void update_online(void);

static void ensure_config(void)
{
    if (!shared.config_ready) {
        meshcore_map_config_defaults(&shared.config);
        shared.config_ready = true;
    }
}

/* Scans the card and picks the basemap of the settings (else the default). */
static void select_basemap(void)
{
    ensure_config();
    meshcore_basemap_scan(shared.root[0] && shared.card.present ? shared.root : NULL, &shared.basemaps);
    const meshcore_basemap_t *b = meshcore_basemap_find(&shared.basemaps, shared.config.basemap);
    if (b == NULL || !b->usable)
        b = meshcore_basemap_default(&shared.basemaps);
    shared.has_current = b != NULL;
    if (b != NULL)
        shared.current = *b;
}

void meshcore_map_set_storage(const char *root)
{
    if (root == NULL || !meshcore_storage_init(&shared.card, root))
        memset(&shared.card, 0, sizeof(shared.card));
    snprintf(shared.root, sizeof(shared.root), "%s", root != NULL && shared.card.root[0] ? root : "");
    select_basemap();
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

    /* Tiles of the view, centre first (asked first, read first); none is
     * read here: the worker does, and the timer redraws when it is done. */
    s->drawn = s->from_cache = s->from_memory = s->from_parent = s->missing = s->pending = 0;
    long tx0 = (long)floor(left / MESHCORE_TILE_SIDE), ty0 = (long)floor(top / MESHCORE_TILE_SIDE);
    long tx1 = (long)floor((left + w - 1) / MESHCORE_TILE_SIDE), ty1 = (long)floor((top + h - 1) / MESHCORE_TILE_SIDE);
    long n = (long)(world / MESHCORE_TILE_SIDE);
    struct {
        long tx, ty;
        double d;
    } order[TILE_SLOTS];
    unsigned int wanted = 0;
    for (long ty = ty0; ty <= ty1; ++ty)
        for (long tx = tx0; tx <= tx1 && wanted < TILE_SLOTS; ++tx) {
            if (ty < 0 || ty >= n)
                continue; /* beyond the poles: ground only */
            double dx = (tx + 0.5) * MESHCORE_TILE_SIDE - s->cx, dy = (ty + 0.5) * MESHCORE_TILE_SIDE - s->cy;
            unsigned int k = wanted++;
            while (k > 0 && order[k - 1].d > dx * dx + dy * dy) { /* insertion by distance */
                order[k] = order[k - 1];
                --k;
            }
            order[k].tx = tx;
            order[k].ty = ty;
            order[k].d = dx * dx + dy * dy;
        }
    if (s->tiles != NULL)
        meshcore_tiles_begin_frame(s->tiles);
    for (unsigned int i = 0; i < wanted; ++i) {
        long tx = order[i].tx, ty = order[i].ty, wx = ((tx % n) + n) % n; /* wraps around the antimeridian */
        meshcore_tile_info_t info = {MESHCORE_TILE_STATE_NONE, MESHCORE_TILE_SOURCE_NONE, MESHCORE_TILE_SOURCE_NONE, 0};
        const uint16_t *pixels =
            s->tiles != NULL ? meshcore_tiles_get(s->tiles, s->zoom, (uint32_t)wx, (uint32_t)ty, &info) : NULL;
        if (pixels == NULL) {
            if (info.state == MESHCORE_TILE_STATE_PENDING)
                ++s->pending;
            else
                ++s->missing;
            continue;
        }
        lv_image_dsc_t *img = &s->images[s->drawn++];
        memset(img, 0, sizeof(*img));
        img->header.magic = LV_IMAGE_HEADER_MAGIC;
        img->header.cf = LV_COLOR_FORMAT_RGB565;
        img->header.w = MESHCORE_TILE_SIDE;
        img->header.h = MESHCORE_TILE_SIDE;
        img->header.stride = MESHCORE_TILE_SIDE * 2;
        img->data_size = MESHCORE_TILE_BYTES;
        img->data = (const uint8_t *)pixels;
        if (info.source == MESHCORE_TILE_SOURCE_CACHE ||
            (info.source == MESHCORE_TILE_SOURCE_PARENT && info.parent_source == MESHCORE_TILE_SOURCE_CACHE))
            ++s->from_cache;
        if (info.source == MESHCORE_TILE_SOURCE_MEMORY ||
            (info.source == MESHCORE_TILE_SOURCE_PARENT && info.parent_source == MESHCORE_TILE_SOURCE_MEMORY))
            ++s->from_memory;
        if (info.source == MESHCORE_TILE_SOURCE_PARENT)
            ++s->from_parent;
        int32_t x = a.x1 + (int32_t)lround(tx * (double)MESHCORE_TILE_SIDE - left);
        int32_t y = a.y1 + (int32_t)lround(ty * (double)MESHCORE_TILE_SIDE - top);
        lv_area_t where = {x, y, x + MESHCORE_TILE_SIDE - 1, y + MESHCORE_TILE_SIDE - 1};
        lv_draw_image_dsc_t d;
        lv_draw_image_dsc_init(&d);
        d.src = img;
        lv_draw_image(layer, &d, &where);
    }
    if (s->tiles != NULL)
        meshcore_tiles_end_frame(s->tiles);
    /* Diagnostics: one line when what the frame shows changes. */
    unsigned int now[6] = {s->zoom, wanted, s->drawn, s->from_memory + s->from_cache, s->pending, s->missing};
    if (meshcore_trace_enabled() && memcmp(now, s->traced, sizeof(now)) != 0) {
        memcpy(s->traced, now, sizeof(now));
        meshcore_geo_point_t c = meshcore_geo_from_pixel(s->cx, s->cy, s->zoom);
        meshcore_trace("rendu",
                       "%s, centre %.4f %.4f, Z%u : %u tuiles demandées (x %ld..%ld, y %ld..%ld), %u affichées "
                       "(mémoire %u, microSD %u, agrandies %u), %u en attente, %u en quadrillage",
                       shared.has_current ? shared.current.id : "aucun fond", c.latitude, c.longitude, s->zoom, wanted,
                       ((tx0 % n) + n) % n, ((tx1 % n) + n) % n, ty0 < 0 ? 0 : ty0, ty1 >= n ? n - 1 : ty1, s->drawn,
                       s->from_memory, s->from_cache, s->from_parent, s->pending, s->missing);
    }
    /* The downloader keeps only the tiles still on screen. */
    if (shared.fetcher != NULL && shared.has_current) {
        uint64_t keys[TILE_SLOTS];
        for (unsigned int i = 0; i < wanted; ++i)
            keys[i] = meshcore_fetch_pack(s->zoom, (uint32_t)(((order[i].tx % n) + n) % n), (uint32_t)order[i].ty);
        meshcore_fetcher_want(shared.fetcher, shared.current.id, keys, wanted);
    }
    graticule(s, layer, &a, left, top);
    fade(s, layer, &a);
    reticle(s, layer, a.x1 + w / 2, a.y1 + h / 2);
    scale_bar(s, layer, a.x1 + (s->compact ? 14 : 52), a.y2 - (s->compact ? 42 : 50));
}

/* ---- Texts and view ------------------------------------------------------------- */

/* Where the tiles come from, in one word. */
static const char *indicator(const map_t *s)
{
    ensure_config();
    if (shared.config.offline_only)
        return "HORS LIGNE STRICT";
    if (shared.network && shared.current.online && shared.fetcher != NULL)
        return "EN LIGNE";
    return s != NULL && s->from_cache + s->from_memory > 0 ? "CACHE" : "HORS LIGNE";
}

static void refresh(map_t *s)
{
    meshcore_geo_point_t c = meshcore_geo_from_pixel(s->cx, s->cy, s->zoom);
    char where[MESHCORE_GEO_TEXT_SIZE], text[128];
    meshcore_geo_format(c, where);
    if (s->label[0] != '\0' && !s->compact) /* compact: the coordinates only */
        snprintf(text, sizeof(text), "%s  •  %s  •  Z%u  •  %s", indicator(s), where, s->zoom, s->label);
    else
        snprintf(text, sizeof(text), "%s  •  %s  •  Z%u", indicator(s), where, s->zoom);
    if (strcmp(lv_label_get_text(s->status), text) != 0)
        lv_label_set_text(s->status, text);
    lv_obj_set_state(s->zoom_in, LV_STATE_DISABLED, s->zoom >= MESHCORE_GEO_MAX_ZOOM);
    lv_obj_set_state(s->zoom_out, LV_STATE_DISABLED, s->zoom <= MESHCORE_GEO_MIN_ZOOM);
    lv_obj_invalidate(s->map);
}

/* "©" is not in the interface fonts yet: "(c)" stands in. */
static void plain_copyright(const char *in, char *out, size_t size)
{
    size_t n = 0;
    while (*in != '\0' && n + 4 < size) {
        if ((unsigned char)in[0] == 0xC2 && (unsigned char)in[1] == 0xA9) {
            memcpy(out + n, "(c)", 3);
            n += 3;
            in += 2;
        } else {
            out[n++] = *in++;
        }
    }
    out[n] = '\0';
}

/* The attribution of the basemap while its tiles are shown (its terms
 * require it), otherwise why there is nothing yet: never an empty map
 * without a word. */
static void note_for(const map_t *s, char *out, size_t size)
{
    ensure_config();
    meshcore_key_id_t key = shared.current.provider == MESHCORE_PROVIDER_CARTO ? MESHCORE_KEY_CARTO : MESHCORE_KEY_GEOAPIFY;
    const meshcore_key_info_t *ki = meshcore_keys_info(meshcore_map_keys(), key);
    bool online_map = shared.has_current && shared.current.online;
    bool reachable = online_map && shared.fetcher != NULL && shared.network && !shared.config.offline_only;
    bool card = shared.root[0] != '\0' && shared.card.present;
    if (!shared.has_current)
        snprintf(out, size, "Aucun fond de carte");
    else if (s->drawn > 0)
        plain_copyright(shared.current.attribution, out, size);
    else if (shared.pause[0] != '\0' && online_map)
        snprintf(out, size, "%s", shared.pause); /* quota reached, provider unavailable for a while */
    else if (online_map && shared.fetcher != NULL && ki != NULL &&
             (ki->status == MESHCORE_KEY_ABSENT || ki->status == MESHCORE_KEY_INVALID ||
              ki->status == MESHCORE_KEY_RESTRICTED || ki->status == MESHCORE_KEY_QUOTA))
        snprintf(out, size, "%s : %s (Options > Carte)", shared.current.name,
                 ki->status == MESHCORE_KEY_ABSENT    ? "clé API absente"
                 : ki->status == MESHCORE_KEY_QUOTA   ? "quota atteint"
                 : ki->status == MESHCORE_KEY_RESTRICTED ? "clé restreinte à des sites web"
                                                       : "clé API invalide");
    else if (online_map && shared.config.offline_only)
        snprintf(out, size, "Hors ligne strict • %s", card ? "rien sur la microSD ici" : "aucune carte locale");
    else if (s->pending > 0 && !reachable)
        snprintf(out, size, "Chargement de la carte…");
    else if (reachable && (s->pending > 0 || meshcore_fetcher_busy(shared.fetcher)))
        snprintf(out, size, "%s • téléchargement des tuiles…", shared.current.name);
    else if (reachable && shared.problem[0] != '\0')
        snprintf(out, size, "%s : %s", shared.current.name,
                 shared.decode_failed ? "erreur de décodage des tuiles" : shared.problem);
    else if (online_map && !reachable)
        snprintf(out, size, "Connexion indisponible • %s", card ? "rien sur la microSD ici" : "aucune carte locale");
    else if (!card && !online_map)
        snprintf(out, size, "microSD absente • aucune carte locale");
    else
        snprintf(out, size, "%s : pas de tuile ici • quadrillage de repli", shared.current.name);
}

static void update_note(void *user_data)
{
    map_t *s = user_data;
    char note[192];
    note_for(s, note, sizeof(note));
    if (strcmp(lv_label_get_text(s->note), note) != 0)
        lv_label_set_text(s->note, note);
    refresh(s); /* the indicator follows the tiles drawn */
}

/* After a frame: the texts follow, but not from inside the rendering. */
static void draw_done(lv_event_t *e)
{
    map_t *s = lv_event_get_user_data(e);
    char note[192];
    note_for(s, note, sizeof(note));
    if (strcmp(lv_label_get_text(s->note), note) != 0 || strstr(lv_label_get_text(s->status), indicator(s)) == NULL) {
        lv_async_call_cancel(update_note, s);
        lv_async_call(update_note, s);
    }
}

/* Basemap of the settings onto the tile store. */
static void apply_basemap(map_t *s)
{
    if (shared.has_current)
        meshcore_trace("carte", "fond : %s (%s, style %s), %s, cache microSD %s, carte permanente %s",
                       shared.current.name, shared.current.id, shared.current.style[0] ? shared.current.style : "—",
                       shared.current.online ? "en ligne" : "local", shared.current.cache[0] ? "oui" : "non (pas de carte)",
                       shared.current.local ? "oui" : "non");
    else
        meshcore_trace("carte", "aucun fond de carte");
    if (s->tiles != NULL)
        meshcore_tiles_set_basemap(s->tiles, shared.has_current ? &shared.current : NULL);
    lv_obj_invalidate(s->map);
}

/* Tile reader thread: a tile is neither on the card nor in the cache. */
static void tile_missing(void *user, const meshcore_basemap_t *base, unsigned int z, uint32_t x, uint32_t y)
{
    (void)user;
    meshcore_fetcher_request(shared.fetcher, base, z, x, y); /* NULL-safe, thread-safe */
}

/* Finished tiles in, card watched. */
static void poll_timer(lv_timer_t *timer)
{
    map_t *s = lv_timer_get_user_data(timer);
    if (++s->ticks % CARD_TICKS == 0 && shared.root[0] != '\0' && meshcore_storage_poll(&shared.card)) {
        select_basemap(); /* card removed or inserted: everything read again */
        if (s->tiles != NULL)
            meshcore_tiles_forget(s->tiles);
        apply_basemap(s);
    }
    meshcore_fetch_event_t e;
    bool notes = false;
    while (shared.fetcher != NULL && meshcore_fetcher_poll(shared.fetcher, &e)) {
        if (e.type == MESHCORE_FETCH_EVENT_TILE && s->tiles != NULL && strcmp(e.basemap, shared.current.id) == 0) {
            meshcore_tiles_invalidate(s->tiles, e.z, e.x, e.y); /* now in RAM (and the cache): read it */
            meshcore_trace("rendu", "%s %u/%lu/%lu reçue : redessin demandé", e.basemap, e.z, (unsigned long)e.x,
                           (unsigned long)e.y);
            if (shared.problem[0] != '\0') {
                shared.problem[0] = '\0';
                shared.decode_failed = false;
                notes = true;
            }
        } else if (e.type == MESHCORE_FETCH_EVENT_NO_TILE && strcmp(e.basemap, shared.current.id) == 0) {
            meshcore_trace("rendu", "%s %u/%lu/%lu : pas de tuile (%s)", e.basemap, e.z, (unsigned long)e.x,
                           (unsigned long)e.y, e.detail);
            snprintf(shared.problem, sizeof(shared.problem), "%s", e.detail);
            shared.decode_failed = strcmp(e.detail, "Tuile illisible") == 0;
            notes = true;
        } else if (e.type == MESHCORE_FETCH_EVENT_KEY) {
            meshcore_keys_answer(meshcore_map_keys(), e.key, e.answer, false); /* a real answer */
            notes = true;
        } else if (e.type == MESHCORE_FETCH_EVENT_PAUSE || e.type == MESHCORE_FETCH_EVENT_QUOTA_LOCAL) {
            if (e.type == MESHCORE_FETCH_EVENT_PAUSE) {
                snprintf(shared.pause, sizeof(shared.pause), "%s en pause %u s : %s", meshcore_keys_name(e.key),
                         e.seconds, e.detail);
                snprintf(shared.problem, sizeof(shared.problem), "%s", e.detail); /* told after the pause too */
                shared.decode_failed = false;
            } else {
                snprintf(shared.pause, sizeof(shared.pause), "Geoapify : quota du jour atteint, reprise demain");
            }
            meshcore_trace("réseau", "%s", shared.pause);
            notes = true;
        }
    }
    if (shared.fetcher != NULL && shared.pause[0] != '\0' && shared.has_current &&
        meshcore_fetcher_paused(shared.fetcher, shared.current.provider) == 0 &&
        strncmp(shared.pause, "Geoapify : quota", 16) != 0) {
        shared.pause[0] = '\0';
        notes = true;
        if (s->tiles != NULL)
            meshcore_tiles_forget_missing(s->tiles); /* the pause is over: asked again now */
        meshcore_trace("réseau", "fin de la pause du fournisseur : tuiles manquantes redemandées");
    }
    if (s->tiles != NULL && shared.fetcher != NULL && shared.network && s->ticks % RETRY_TICKS == 0)
        meshcore_tiles_forget_missing(s->tiles); /* failed downloads get another go */
    if (notes)
        update_note(s);
    if (s->tiles != NULL && meshcore_tiles_poll(s->tiles)) {
        /* Slots refilled hold new pixels at the same addresses. */
        lv_image_cache_drop(NULL);
        lv_obj_invalidate(s->map);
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

/* Wheel or touchpad over the map: one zoom step per notch, around the
 * pointer (the fraction of a touchpad swipe waits for the next one). */
static void map_wheel(lv_obj_t *map, int32_t dy, lv_point_t p)
{
    map_t *s = state(map);
    if (s == NULL)
        return;
    s->wheel += dy;
    int delta = (int)(s->wheel / MESHCORE_INPUT_WHEEL_STEP);
    if (delta == 0)
        return;
    s->wheel -= delta * MESHCORE_INPUT_WHEEL_STEP;
    lv_area_t a;
    lv_obj_get_coords(s->map, &a);
    double fx = s->cx + (p.x - (a.x1 + lv_area_get_width(&a) / 2.0));
    double fy = s->cy + (p.y - (a.y1 + lv_area_get_height(&a) / 2.0));
    zoom_at(s, delta, fx, fy);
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
        if (s->timer != NULL)
            lv_timer_delete(s->timer);
        meshcore_tiles_destroy(s->tiles); /* joins the worker */
        lv_image_cache_drop(NULL);        /* no cached copy of freed pixels */
        if (shared.live == s)
            shared.live = NULL;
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
    if (!shared.has_current)
        select_basemap(); /* no card given: the built-in basemaps */
    s->tiles = meshcore_tiles_create(TILE_SLOTS, true);
    if (s->tiles == NULL)
        LV_LOG_WARN("Map tiles: no memory for the cache, graticule only");
    meshcore_tiles_set_decoder(s->tiles, meshcore_tile_jpeg_decode);
    meshcore_tiles_set_miss_hook(s->tiles, tile_missing, NULL);
    meshcore_tiles_set_memory(s->tiles, tile_memory());
    s->timer = lv_timer_create(poll_timer, POLL_MS, s);
    if (s->timer == NULL)
        goto fail;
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
    meshcore_input_set_wheel_object(s->map, map_wheel);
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
    lv_label_set_long_mode(s->note, LV_LABEL_LONG_MODE_WRAP); /* the attribution is never cut */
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
    shared.live = s;
    apply_basemap(s);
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
    out->storage = shared.root[0] != '\0' && shared.card.present;
    out->tiles_drawn = s->drawn;
    out->tiles_missing = s->missing;
    out->tiles_pending = s->pending;
    out->tiles_cache = s->from_cache;
    out->tiles_memory = s->from_memory;
    out->tiles_parent = s->from_parent;
    snprintf(out->basemap, sizeof(out->basemap), "%s", shared.has_current ? shared.current.id : "");
    snprintf(out->indicator, sizeof(out->indicator), "%s", indicator(s));
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(s->status));
    snprintf(out->note, sizeof(out->note), "%s", lv_label_get_text(s->note));
    out->tiles = s->tiles;
    out->zoom_in = s->zoom_in;
    out->zoom_out = s->zoom_out;
    out->recentre = s->recentre;
    return true;
}

/* ---- Settings shared with Options > Carte --------------------------------------------- */

const meshcore_map_config_t *meshcore_map_config(void)
{
    ensure_config();
    return &shared.config;
}

void meshcore_map_set_config(const meshcore_map_config_t *config)
{
    if (config == NULL)
        return;
    ensure_config();
    bool basemap_changed = strcmp(config->basemap, shared.config.basemap) != 0;
    shared.config = *config;
    meshcore_map_config_sanitize(&shared.config);
    update_online();
    meshcore_fetcher_set_cache_budget(shared.fetcher, (uint64_t)shared.config.cache_mib << 20);
    if (basemap_changed)
        select_basemap();
    if (shared.live != NULL) {
        if (basemap_changed)
            apply_basemap(shared.live);
        update_note(shared.live);
    }
}

const meshcore_basemap_list_t *meshcore_map_basemaps(void)
{
    char before[sizeof(shared.current.id)];
    snprintf(before, sizeof(before), "%s", shared.has_current ? shared.current.id : "");
    select_basemap(); /* the card may have changed */
    if (shared.live != NULL && strcmp(before, shared.has_current ? shared.current.id : "") != 0)
        apply_basemap(shared.live);
    return &shared.basemaps;
}

const meshcore_basemap_t *meshcore_map_current_basemap(void)
{
    if (!shared.has_current)
        select_basemap();
    return shared.has_current ? &shared.current : NULL;
}

bool meshcore_map_card_present(void)
{
    return shared.root[0] != '\0' && meshcore_storage_is_dir(shared.root);
}

static bool cache_dir(char *out, size_t size)
{
    int n = snprintf(out, size, "%s/core5/cache", shared.root);
    return shared.root[0] != '\0' && n > 0 && (size_t)n < size;
}

uint64_t meshcore_map_cache_used(void)
{
    char dir[MESHCORE_STORAGE_PATH_SIZE + 16];
    return cache_dir(dir, sizeof(dir)) ? meshcore_tile_cache_bytes(dir) : 0;
}

bool meshcore_map_clear_cache(void)
{
    char dir[MESHCORE_STORAGE_PATH_SIZE + 32];
    bool ok = shared.root[0] != '\0';
    /* Only the provider folders: core5/maps (permanent) is never touched. */
    static const char *providers[] = {"carto", "geoapify"};
    for (size_t i = 0; ok && i < 2; ++i) {
        int n = snprintf(dir, sizeof(dir), "%s/core5/cache/%s", shared.root, providers[i]);
        ok = n > 0 && (size_t)n < sizeof(dir) && meshcore_storage_remove_tree(dir);
    }
    if (shared.live != NULL && shared.live->tiles != NULL) {
        meshcore_tiles_forget(shared.live->tiles);
        lv_obj_invalidate(shared.live->map);
    }
    return ok;
}

meshcore_geo_point_t meshcore_map_centre(void)
{
    if (shared.live != NULL)
        return meshcore_geo_from_pixel(shared.live->cx, shared.live->cy, shared.live->zoom);
    const char *city = NULL;
    return meshcore_geo_capital("fr", &city);
}

void meshcore_map_set_network(bool online)
{
    shared.network = online;
    update_online();
    if (shared.live != NULL)
        update_note(shared.live);
}

/* ---- API keys ----------------------------------------------------------------------------- */

static meshcore_keys_t *keys_store;

void meshcore_map_set_keys(meshcore_keys_t *keys)
{
    keys_store = keys;
    push_keys();
}

meshcore_keys_t *meshcore_map_keys(void)
{
    /* Without a platform store: RAM only, checks answered by test doubles
     * (simulator, tests). */
    static meshcore_keys_memory_t memory;
    static meshcore_keys_t fallback;
    static bool ready;
    if (keys_store != NULL)
        return keys_store;
    if (!ready) {
        meshcore_key_backend_t ram = meshcore_keys_memory_backend(&memory);
        meshcore_keys_init(&fallback, &ram, true);
        ready = true;
    }
    return &fallback;
}

/* ---- Network ------------------------------------------------------------------------------- */

static void update_online(void)
{
    ensure_config();
    bool online = shared.network && !shared.config.offline_only;
    static int told = -1;
    if (shared.fetcher != NULL && told != (int)online) {
        told = online;
        meshcore_trace("réseau", "téléchargement %s (accès Internet %s%s, transport %s)",
                       online ? "possible" : "arrêté", shared.network ? "vérifié" : "absent",
                       shared.config.offline_only ? ", hors ligne strict" : "",
                       shared.transport_real ? "HTTPS réel (OpenSSL)" : "de test");
    }
    meshcore_fetcher_set_online(shared.fetcher, online);
}

/* The downloader holds its own copy of each key (wiped when replaced). */
static void push_keys(void)
{
    if (shared.fetcher == NULL)
        return;
    meshcore_keys_t *keys = meshcore_map_keys();
    for (unsigned int i = 0; i < MESHCORE_KEY_COUNT; ++i) {
        char key[MESHCORE_KEY_MAX + 1];
        bool has = meshcore_keys_copy(keys, (meshcore_key_id_t)i, key, sizeof(key));
        meshcore_fetcher_set_key(shared.fetcher, (meshcore_key_id_t)i, has ? key : NULL);
        meshcore_keys_wipe(key, sizeof(key));
        /* Presence only: never a character of the key. */
        meshcore_trace("carte", "clé %s transmise au téléchargeur : %s", meshcore_keys_name((meshcore_key_id_t)i),
                       has ? "oui" : "non (absente)");
    }
}

void meshcore_map_keys_changed(void) { push_keys(); }

bool meshcore_map_set_transport(const meshcore_http_transport_t *transport)
{
    if (shared.fetcher != NULL || transport == NULL)
        return false; /* once, before the screens */
    shared.fetcher = meshcore_fetcher_create(transport, true);
    if (shared.fetcher == NULL)
        return false;
    shared.transport_real = transport->real;
    ensure_config();
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    snprintf(path, sizeof(path), "%s/core5/cache/geoapify/quota.txt", shared.root);
    meshcore_quota_init(&shared.quota, shared.root[0] ? path : NULL, 3000.0, 0.25);
    meshcore_fetcher_set_quota(shared.fetcher, &shared.quota);
    meshcore_fetcher_set_memory(shared.fetcher, tile_memory());
    meshcore_fetcher_set_cache_budget(shared.fetcher, (uint64_t)shared.config.cache_mib << 20);
    push_keys();
    update_online();
    resume_job();
    return true;
}

bool meshcore_map_network_real(void) { return shared.fetcher != NULL && shared.transport_real; }
bool meshcore_map_online(void) { ensure_config(); return shared.network && !shared.config.offline_only; }

bool meshcore_map_check_key(meshcore_key_id_t id)
{
    if (shared.fetcher == NULL || !meshcore_map_online())
        return false;
    const meshcore_basemap_t *b = NULL;
    if (shared.has_current && ((id == MESHCORE_KEY_CARTO) == (shared.current.provider == MESHCORE_PROVIDER_CARTO)) &&
        shared.current.online)
        b = &shared.current;
    if (b == NULL)
        b = meshcore_basemap_find(&shared.basemaps, id == MESHCORE_KEY_CARTO ? "carto/dark_all" : "geoapify/dark-matter");
    if (b == NULL || !meshcore_fetcher_check(shared.fetcher, b))
        return false;
    meshcore_keys_checking(meshcore_map_keys(), id);
    return true;
}

void meshcore_map_shutdown(void)
{
    meshcore_fetcher_destroy(shared.fetcher); /* joins the download threads */
    shared.fetcher = NULL;
    shared.transport_real = false;
    meshcore_tile_memory_clear(tile_memory()); /* its lock stays for a map still alive */
}

/* ---- Area downloads (Geoapify zones, GPS prefetch) ----------------------------------- */

static bool job_path(bool permanent, char *out, size_t size)
{
    int n = snprintf(out, size, permanent ? "%s/core5/maps/.download" : "%s/core5/cache/geoapify/.prefetch", shared.root);
    return shared.root[0] != '\0' && n > 0 && (size_t)n < size;
}

static meshcore_tile_area_t zone_area(meshcore_geo_point_t centre)
{
    meshcore_tile_area_t a = {centre.latitude, centre.longitude, (double)shared.config.radius_km,
                              shared.config.zoom_min, shared.config.zoom_max};
    return a;
}

const char *meshcore_map_zone_refusal(void)
{
    ensure_config();
    if (!shared.has_current || !shared.current.online || !shared.current.permanent_allowed)
        return shared.has_current && shared.current.provider == MESHCORE_PROVIDER_CARTO
                   ? "CARTO n’autorise ni le stockage permanent ni le téléchargement massif."
                   : "Carte locale : à préparer sur un ordinateur (docs/MAPS.md).";
    if (shared.config.offline_only)
        return "Hors ligne strict : aucun téléchargement.";
    if (shared.fetcher == NULL || !shared.network)
        return "Pas d’accès Internet : connecte le Wi-Fi.";
    if (!meshcore_keys_has(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY))
        return "Clé Geoapify absente (Clés API ci-dessus).";
    if (shared.root[0] == '\0' || !shared.card.present)
        return "microSD absente.";
    meshcore_fetch_job_t js;
    meshcore_fetcher_job_status(shared.fetcher, &js);
    if (js.active)
        return "Un téléchargement est déjà en cours.";
    meshcore_tile_area_t a = zone_area(meshcore_map_centre());
    uint64_t need = meshcore_tile_area_count(&a) * MESHCORE_TILE_AVERAGE_BYTES + MESHCORE_CACHE_RESERVE_BYTES;
    if (meshcore_storage_free_bytes(shared.root) < need)
        return "Place insuffisante sur la microSD pour cette zone.";
    return NULL;
}

bool meshcore_map_zone_start(void)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    if (meshcore_map_zone_refusal() != NULL || !job_path(true, path, sizeof(path)))
        return false;
    meshcore_tile_area_t a = zone_area(meshcore_map_centre());
    return meshcore_fetcher_job_start(shared.fetcher, &shared.current, &a, true, path);
}

void meshcore_map_zone_pause(void) { meshcore_fetcher_job_pause(shared.fetcher); }
bool meshcore_map_zone_continue(void) { return meshcore_fetcher_job_continue(shared.fetcher); }
void meshcore_map_zone_cancel(void) { meshcore_fetcher_job_cancel(shared.fetcher); }

void meshcore_map_zone_status(meshcore_fetch_job_t *status)
{
    if (status == NULL)
        return;
    memset(status, 0, sizeof(*status));
    bool was = false;
    meshcore_fetcher_job_status(shared.fetcher, status);
    was = status->active && (status->state == MESHCORE_JOB_DONE) && status->permanent;
    if (was) {
        select_basemap(); /* the permanent folder now holds tiles */
        if (shared.live != NULL)
            update_note(shared.live);
    }
}

/* A download interrupted by a reboot comes back paused. */
static void resume_job(void)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    for (int permanent = 1; permanent >= 0; --permanent) {
        if (!job_path(permanent != 0, path, sizeof(path)) || !meshcore_storage_is_file(path))
            continue;
        for (size_t i = 0; i < shared.basemaps.count; ++i)
            if (meshcore_fetcher_job_resume(shared.fetcher, &shared.basemaps.items[i], path))
                return;
    }
}

void meshcore_map_set_position(meshcore_geo_point_t position, bool from_gps)
{
    static meshcore_geo_point_t last;
    static bool has_last;
    ensure_config();
    if (!from_gps || !shared.config.prefetch || !meshcore_geo_valid(position) || shared.fetcher == NULL ||
        !shared.has_current || !shared.current.prefetch_allowed || meshcore_map_zone_refusal() != NULL)
        return;
    /* Again only after moving half the radius: no repeated downloads. */
    if (has_last) {
        double dlat = (position.latitude - last.latitude) * 111.0;
        double dlon = (position.longitude - last.longitude) * 111.0 * cos(position.latitude * 3.14159265358979 / 180.0);
        if (sqrt(dlat * dlat + dlon * dlon) < shared.config.radius_km / 2.0)
            return;
    }
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    meshcore_tile_area_t a = zone_area(position);
    if (job_path(false, path, sizeof(path)) && meshcore_fetcher_job_start(shared.fetcher, &shared.current, &a, false, path)) {
        last = position;
        has_last = true;
    }
}
