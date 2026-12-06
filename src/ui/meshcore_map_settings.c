#include "meshcore_map_settings.h"
#include "app/meshcore_tile_job.h"
#include "meshcore_map.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include <stdio.h>
#include <string.h>

#define GEOAPIFY_TILES_PER_DAY 12000U /* 3000 free credits, 0.25 a tile */

typedef struct {
    lv_obj_t *workspace, *section, *name, *summary, *configure;
    lv_obj_t *scrim, *panel, *content, *close;
    lv_obj_t *basemaps, *row[MESHCORE_MAP_SETTINGS_ROWS];
    char ids[MESHCORE_MAP_SETTINGS_ROWS][48];
    unsigned int rows, permanent_rows;
    lv_obj_t *indicator, *strict, *keep, *cache_value, *cache_less, *cache_more, *used, *clear;
    lv_obj_t *prefetch, *prefetch_note, *radius[4], *zoom_value, *zoom_max_value, *zoom_min_less, *zoom_min_more, *zoom_max_less,
        *zoom_max_more, *estimate, *download, *download_note, *progress, *progress_note, *pause, *resume, *cancel;
    lv_obj_t *permanent;
    bool compact;
} sheet_t;

static const unsigned int radii[4] = {5, 10, 25, 50};

/* Bytes in core5/cache: walking the card takes time, so it is measured
 * when the sheet opens and after VIDER, not at every update. */
static uint64_t cache_bytes;
static bool cache_known;

static uint64_t cache_used(bool measure)
{
    if (measure || !cache_known) {
        cache_bytes = meshcore_map_cache_used();
        cache_known = true;
    }
    return cache_bytes;
}

static sheet_t *state(lv_obj_t *section) { return section ? lv_obj_get_user_data(section) : NULL; }
static const lv_font_t *small(const sheet_t *s) { return s->compact ? meshcore_typography_micro() : meshcore_typography_mono(); }

/* ---- Building blocks ------------------------------------------------------------- */

static lv_obj_t *box(lv_obj_t *parent, bool clickable)
{
    lv_obj_t *b = lv_obj_create(parent);
    if (b == NULL)
        return NULL;
    meshcore_ui_surface(b);
    lv_obj_set_clickable(b, clickable);
    return b;
}

static lv_obj_t *text(lv_obj_t *parent, const char *value, const lv_font_t *font, uint32_t color, bool wrap)
{
    lv_obj_t *l = lv_label_create(parent);
    if (l == NULL)
        return NULL;
    lv_label_set_text(l, value);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    if (wrap) {
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(l, lv_pct(100));
    }
    return l;
}

static void set_text(lv_obj_t *label, const char *value)
{
    if (label != NULL && strcmp(lv_label_get_text(label), value) != 0)
        lv_label_set_text(label, value);
}

static lv_obj_t *button(sheet_t *s, lv_obj_t *parent, const char *label, bool primary, lv_event_cb_t cb)
{
    bool c = s->compact;
    lv_obj_t *b = box(parent, true);
    lv_obj_t *l = b ? text(b, label, c ? meshcore_typography_micro() : meshcore_typography_controls(), 0xF0E8FF, false)
                    : NULL;
    if (l == NULL || lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, s) == NULL)
        return NULL;
    lv_obj_set_size(b, LV_SIZE_CONTENT, c ? 28 : 40);
    lv_obj_set_style_pad_hor(b, c ? 8 : 16, 0);
    lv_obj_set_style_radius(b, 9, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(primary ? 0xC99AFF : 0x7B5BB0), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(primary ? 0x3B2368 : 0x1B1230), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x55349A), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, lv_color_hex(0xE2CCFF), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x4A2C80), LV_STATE_CHECKED);
    lv_obj_set_style_opa(b, 100, LV_STATE_DISABLED);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_obj_center(l);
    return b;
}

static lv_obj_t *row_of(lv_obj_t *parent, bool compact)
{
    lv_obj_t *r = box(parent, false);
    if (r == NULL)
        return NULL;
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, compact ? 4 : 10, 0);
    lv_obj_set_style_pad_row(r, compact ? 3 : 6, 0);
    return r;
}

static lv_obj_t *heading(sheet_t *s, const char *title)
{
    lv_obj_t *h = text(s->content, title, s->compact ? meshcore_typography_micro() : meshcore_typography_controls(),
                       0xC4A1FF, false);
    if (h != NULL) {
        lv_obj_set_style_text_letter_space(h, 2, 0);
        lv_obj_set_style_pad_top(h, s->compact ? 6 : 12, 0);
    }
    return h;
}

static lv_obj_t *toggle(sheet_t *s, lv_obj_t *parent, const char *label, lv_event_cb_t cb)
{
    lv_obj_t *r = row_of(parent, s->compact);
    lv_obj_t *sw = r ? lv_switch_create(r) : NULL;
    lv_obj_t *l = sw ? text(r, label, small(s), 0xE6DCF7, false) : NULL;
    if (l == NULL || lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, s) == NULL)
        return NULL;
    lv_obj_set_size(sw, s->compact ? 34 : 50, s->compact ? 18 : 26);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x2A1F3D), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x9A5DFF), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0xF0E8FF), LV_PART_KNOB);
    lv_obj_set_style_opa(sw, 100, LV_STATE_DISABLED);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(l, 0);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    return sw;
}

/* ---- Settings changes ------------------------------------------------------------- */

static void refresh(sheet_t *s);

static void change(sheet_t *s, void (*edit)(meshcore_map_config_t *, sheet_t *, lv_obj_t *), lv_obj_t *target)
{
    meshcore_map_config_t c = *meshcore_map_config();
    edit(&c, s, target);
    meshcore_map_set_config(&c);
    refresh(s);
}

static void edit_switches(meshcore_map_config_t *c, sheet_t *s, lv_obj_t *t)
{
    bool on = lv_obj_has_state(t, LV_STATE_CHECKED);
    if (t == s->strict)
        c->offline_only = on;
    else if (t == s->keep)
        c->auto_cache = on;
    else if (t == s->prefetch)
        c->prefetch = on;
}

static void edit_steps(meshcore_map_config_t *c, sheet_t *s, lv_obj_t *t)
{
    if (t == s->cache_less || t == s->cache_more)
        c->cache_mib = meshcore_map_cache_step(c->cache_mib, t == s->cache_more ? 1 : -1);
    else if (t == s->zoom_min_less && c->zoom_min > 2)
        --c->zoom_min;
    else if (t == s->zoom_min_more && c->zoom_min < c->zoom_max)
        ++c->zoom_min;
    else if (t == s->zoom_max_less && c->zoom_max > c->zoom_min)
        --c->zoom_max;
    else if (t == s->zoom_max_more && c->zoom_max < MESHCORE_BASEMAP_MAX_ZOOM)
        ++c->zoom_max;
    for (size_t i = 0; i < 4; ++i)
        if (t == s->radius[i])
            c->radius_km = radii[i];
}

static void edit_basemap(meshcore_map_config_t *c, sheet_t *s, lv_obj_t *t)
{
    for (unsigned int i = 0; i < s->rows; ++i)
        if (t == s->row[i])
            snprintf(c->basemap, sizeof(c->basemap), "%s", s->ids[i]);
}

static void switch_changed(lv_event_t *e) { change(lv_event_get_user_data(e), edit_switches, lv_event_get_current_target(e)); }
static void step_clicked(lv_event_t *e) { change(lv_event_get_user_data(e), edit_steps, lv_event_get_current_target(e)); }
static void basemap_clicked(lv_event_t *e) { change(lv_event_get_user_data(e), edit_basemap, lv_event_get_current_target(e)); }

static void clear_clicked(lv_event_t *e)
{
    sheet_t *s = lv_event_get_user_data(e);
    if (!meshcore_map_clear_cache())
        LV_LOG_WARN("Map cache: could not remove everything");
    cache_used(true);
    refresh(s);
}

static void nothing_clicked(lv_event_t *e) { (void)e; /* phase 2: the download controls */ }

static void close_sheet(sheet_t *s) { lv_obj_set_hidden(s->scrim, true); }
static void close_clicked(lv_event_t *e) { close_sheet(lv_event_get_user_data(e)); }

static void scrim_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        close_sheet(lv_event_get_user_data(e));
}

/* ---- Lists (made again each time the sheet opens) ---------------------------------- */

static void basemap_tag(const meshcore_basemap_t *b, char *out, size_t size)
{
    if (!b->usable)
        snprintf(out, size, "invalide : %s", b->problem);
    else if (b->provider == MESHCORE_PROVIDER_CARTO)
        snprintf(out, size, "en ligne, clé personnelle • cache 30 jours au plus • pas de préchargement");
    else if (b->online)
        snprintf(out, size, "%s • en ligne, clé personnelle • zones permanentes autorisées",
                 b->local ? "tuiles sur la microSD" : "rien sur la microSD");
    else
        snprintf(out, size, "microSD • zooms %u–%u • %s", b->min_zoom, b->max_zoom,
                 b->format == MESHCORE_TILE_FORMAT_PNG ? "PNG" : b->format == MESHCORE_TILE_FORMAT_JPEG ? "JPEG" : "BIN");
}

static void build_lists(sheet_t *s)
{
    const meshcore_basemap_list_t *list = meshcore_map_basemaps();
    lv_obj_clean(s->basemaps);
    lv_obj_clean(s->permanent);
    s->rows = s->permanent_rows = 0;
    memset(s->row, 0, sizeof(s->row));
    for (size_t i = 0; i < list->count && s->rows < MESHCORE_MAP_SETTINGS_ROWS; ++i) {
        const meshcore_basemap_t *b = &list->items[i];
        char tag[160];
        lv_obj_t *r = box(s->basemaps, true);
        lv_obj_t *name = r ? text(r, b->name, s->compact ? meshcore_typography_mono() : meshcore_typography_controls(),
                                  0xF0E8FF, true)
                           : NULL;
        basemap_tag(b, tag, sizeof(tag));
        lv_obj_t *t = name ? text(r, tag, small(s), b->usable ? 0x9D8CBD : 0xFF8FB5, true) : NULL;
        if (t == NULL || lv_obj_add_event_cb(r, basemap_clicked, LV_EVENT_CLICKED, s) == NULL)
            return;
        lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_all(r, s->compact ? 5 : 10, 0);
        lv_obj_set_style_radius(r, 10, 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_border_color(r, lv_color_hex(0x3A2A55), 0);
        lv_obj_set_style_border_color(r, lv_color_hex(0xC99AFF), LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(r, lv_color_hex(0x160F24), 0);
        lv_obj_set_style_bg_color(r, lv_color_hex(0x2C1B4C), LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
        lv_obj_set_style_opa(r, 120, LV_STATE_DISABLED);
        lv_obj_set_state(r, LV_STATE_DISABLED, !b->usable);
        s->row[s->rows] = r;
        snprintf(s->ids[s->rows], sizeof(s->ids[0]), "%s", b->id);
        ++s->rows;
        if (b->local && b->usable) {
            char line[200];
            snprintf(line, sizeof(line), "%s — zooms %u–%u • %s", b->name, b->min_zoom, b->max_zoom, b->licence);
            if (text(s->permanent, line, small(s), 0xCBB8EA, true) != NULL)
                ++s->permanent_rows;
        }
    }
    if (s->permanent_rows == 0)
        text(s->permanent,
             meshcore_map_card_present() ? "Aucune carte permanente sur la microSD (dossier core5/maps)."
                                         : "microSD absente.",
             small(s), 0x81758E, true);
}

/* ---- Refresh -------------------------------------------------------------------------- */

static const char *indicator_word(void)
{
    const meshcore_map_config_t *c = meshcore_map_config();
    return c->offline_only ? "HORS LIGNE STRICT" : "HORS LIGNE";
}

static void summary_text(char *out, size_t size)
{
    const meshcore_basemap_t *b = meshcore_map_current_basemap();
    char used[24], max[24];
    meshcore_map_format_bytes(cache_used(false), used, sizeof(used));
    meshcore_map_format_bytes((uint64_t)meshcore_map_config()->cache_mib << 20, max, sizeof(max));
    snprintf(out, size, "%s • %s • cache %s / %s", b ? b->name : "Aucun fond", indicator_word(), used, max);
}

static void refresh(sheet_t *s)
{
    const meshcore_map_config_t *c = meshcore_map_config();
    const meshcore_basemap_t *b = meshcore_map_current_basemap();
    char line[256], a[32], z[32];
    meshcore_map_settings_update(s->section);
    for (unsigned int i = 0; i < s->rows; ++i)
        lv_obj_set_state(s->row[i], LV_STATE_CHECKED, b != NULL && strcmp(s->ids[i], b->id) == 0);
    snprintf(line, sizeof(line), "%s • Wi-Fi, clés et téléchargements arrivent en phase 2 ; la microSD suffit hors ligne.",
             indicator_word());
    set_text(s->indicator, line);
    lv_obj_set_state(s->strict, LV_STATE_CHECKED, c->offline_only);
    lv_obj_set_state(s->keep, LV_STATE_CHECKED, c->auto_cache);
    lv_obj_set_state(s->keep, LV_STATE_DISABLED, c->offline_only);
    meshcore_map_format_bytes((uint64_t)c->cache_mib << 20, a, sizeof(a));
    set_text(s->cache_value, a);
    lv_obj_set_state(s->cache_less, LV_STATE_DISABLED, meshcore_map_cache_step(c->cache_mib, -1) == c->cache_mib);
    lv_obj_set_state(s->cache_more, LV_STATE_DISABLED, meshcore_map_cache_step(c->cache_mib, 1) == c->cache_mib);
    meshcore_map_format_bytes(cache_used(false), a, sizeof(a));
    snprintf(line, sizeof(line), "Utilisé : %s. Les cartes permanentes (core5/maps) ne sont jamais effacées seules.", a);
    set_text(s->used, line);

    bool prefetch_ok = b != NULL && b->prefetch_allowed;
    lv_obj_set_state(s->prefetch, LV_STATE_CHECKED, c->prefetch && prefetch_ok);
    lv_obj_set_state(s->prefetch, LV_STATE_DISABLED, !prefetch_ok || c->offline_only);
    if (b == NULL || !b->online)
        snprintf(line, sizeof(line), "Carte locale : rien à précharger.");
    else if (!prefetch_ok)
        snprintf(line, sizeof(line), "%s n’autorise pas le préchargement.", b->provider == MESHCORE_PROVIDER_CARTO ? "CARTO" : b->name);
    else if (c->offline_only)
        snprintf(line, sizeof(line), "Hors ligne strict : aucun préchargement.");
    else
        snprintf(line, sizeof(line), "Seulement les tuiles manquantes, dans le quota, avec le Wi-Fi et le GPS (phase 2).");
    set_text(s->prefetch_note, line);
    for (size_t i = 0; i < 4; ++i)
        lv_obj_set_state(s->radius[i], LV_STATE_CHECKED, c->radius_km == radii[i]);
    snprintf(z, sizeof(z), "%u", c->zoom_min);
    set_text(s->zoom_value, z);
    snprintf(z, sizeof(z), "%u", c->zoom_max);
    set_text(s->zoom_max_value, z);
    lv_obj_set_state(s->zoom_min_less, LV_STATE_DISABLED, c->zoom_min <= 2);
    lv_obj_set_state(s->zoom_min_more, LV_STATE_DISABLED, c->zoom_min >= c->zoom_max);
    lv_obj_set_state(s->zoom_max_less, LV_STATE_DISABLED, c->zoom_max <= c->zoom_min);
    lv_obj_set_state(s->zoom_max_more, LV_STATE_DISABLED, c->zoom_max >= MESHCORE_BASEMAP_MAX_ZOOM);

    meshcore_geo_point_t centre = meshcore_map_centre();
    meshcore_tile_area_t area = {centre.latitude, centre.longitude, (double)c->radius_km, c->zoom_min, c->zoom_max};
    uint64_t tiles = meshcore_tile_area_count(&area);
    char estimate[160];
    meshcore_map_format_estimate(tiles, tiles * MESHCORE_TILE_AVERAGE_BYTES,
                                 b != NULL && b->provider == MESHCORE_PROVIDER_GEOAPIFY ? GEOAPIFY_TILES_PER_DAY : 0,
                                 estimate, sizeof(estimate));
    char where[MESHCORE_GEO_TEXT_SIZE];
    meshcore_geo_format(centre, where);
    snprintf(line, sizeof(line), "Autour du centre de la carte (%s), %u km : %s", where, c->radius_km, estimate);
    set_text(s->estimate, line);
    if (b == NULL || !b->online || !b->permanent_allowed)
        snprintf(line, sizeof(line), "%s",
                 b != NULL && b->provider == MESHCORE_PROVIDER_CARTO
                     ? "CARTO n’autorise ni le stockage permanent ni le téléchargement massif."
                     : "Carte locale : à préparer sur un ordinateur (docs/MAPS.md).");
    else if (c->offline_only)
        snprintf(line, sizeof(line), "Hors ligne strict : aucun téléchargement.");
    else
        snprintf(line, sizeof(line), "Wi-Fi et clé Geoapify requis (phase 2).");
    set_text(s->download_note, line);
    lv_obj_set_state(s->download, LV_STATE_DISABLED, true); /* phase 2 */
}

/* ---- Construction ----------------------------------------------------------------------- */

static bool stepper(sheet_t *s, lv_obj_t *parent, lv_obj_t **less, lv_obj_t **value, lv_obj_t **more)
{
    *less = button(s, parent, LV_SYMBOL_MINUS, false, step_clicked);
    *value = *less ? text(parent, "", s->compact ? meshcore_typography_mono() : meshcore_typography_controls(),
                          0xF0E8FF, false)
                   : NULL;
    *more = *value ? button(s, parent, LV_SYMBOL_PLUS, false, step_clicked) : NULL;
    return *more != NULL;
}

static bool build_sheet(sheet_t *s)
{
    bool c = s->compact;
    s->scrim = box(s->workspace, true);
    s->panel = s->scrim ? box(s->scrim, false) : NULL;
    lv_obj_t *head = s->panel ? row_of(s->panel, c) : NULL;
    lv_obj_t *title = head ? text(head, "CARTE", meshcore_typography_controls(), 0xE2CCFF, false) : NULL;
    s->close = title ? button(s, head, c ? LV_SYMBOL_CLOSE : "FERMER", false, close_clicked) : NULL;
    s->content = s->close ? box(s->panel, false) : NULL;
    if (s->content == NULL || lv_obj_add_event_cb(s->scrim, scrim_clicked, LV_EVENT_CLICKED, s) == NULL)
        return false;
    lv_obj_set_floating(s->scrim, true);
    lv_obj_set_size(s->scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s->scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s->scrim, 190, 0);
    lv_obj_set_size(s->panel, c ? lv_pct(96) : 760, lv_pct(c ? 92 : 90));
    lv_obj_center(s->panel);
    lv_obj_set_flex_flow(s->panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s->panel, c ? 8 : 18, 0);
    lv_obj_set_style_pad_row(s->panel, c ? 4 : 8, 0);
    lv_obj_set_style_radius(s->panel, 16, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(s->panel, 40, 0);
    lv_obj_set_style_shadow_color(s->panel, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->panel, 70, 0);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_text_letter_space(title, 3, 0);
    lv_obj_set_width(s->content, lv_pct(100));
    lv_obj_set_flex_grow(s->content, 1);
    lv_obj_set_flex_flow(s->content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->content, c ? 3 : 6, 0);
    lv_obj_set_style_pad_right(s->content, c ? 6 : 12, 0);
    if (!meshcore_ui_scroller(s->content))
        return false;

    /* FOND DE CARTE */
    if (heading(s, "FOND DE CARTE") == NULL || (s->basemaps = box(s->content, false)) == NULL)
        return false;
    lv_obj_set_size(s->basemaps, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->basemaps, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->basemaps, c ? 3 : 6, 0);

    /* CONNEXION */
    if (heading(s, "CONNEXION") == NULL || (s->indicator = text(s->content, "", small(s), 0xCBB8EA, true)) == NULL ||
        (s->strict = toggle(s, s->content, "Hors ligne strict : aucune requête Internet", switch_changed)) == NULL)
        return false;

    /* CLÉS API */
    if (heading(s, "CLÉS API") == NULL)
        return false;
    static const char *keys[] = {"CARTO : non renseignée", "Geoapify : non renseignée"};
    for (size_t i = 0; i < 2; ++i) {
        lv_obj_t *r = row_of(s->content, c);
        lv_obj_t *l = r ? text(r, keys[i], small(s), 0xE6DCF7, false) : NULL;
        lv_obj_t *b = l ? button(s, r, "SAISIR", false, nothing_clicked) : NULL;
        if (b == NULL)
            return false;
        lv_obj_set_state(b, LV_STATE_DISABLED, true);
    }
    if (text(s->content,
             "Ta clé personnelle se saisit avec le Wi-Fi (phase 2) et reste chiffrée dans la Tab5 : jamais sur la "
             "microSD, jamais dans les journaux. Hors ligne, aucune clé n’est nécessaire.",
             small(s), 0x81758E, true) == NULL)
        return false;

    /* CACHE TEMPORAIRE */
    lv_obj_t *size_row;
    if (heading(s, "CACHE TEMPORAIRE") == NULL ||
        (s->keep = toggle(s, s->content, "Garder les tuiles vues en ligne", switch_changed)) == NULL ||
        (size_row = row_of(s->content, c)) == NULL || text(size_row, "Taille maximale", small(s), 0xE6DCF7, false) == NULL ||
        !stepper(s, size_row, &s->cache_less, &s->cache_value, &s->cache_more) ||
        (s->used = text(s->content, "", small(s), 0x9D8CBD, true)) == NULL ||
        (s->clear = button(s, s->content, "VIDER LE CACHE", false, clear_clicked)) == NULL)
        return false;

    /* PRÉCHARGEMENT ET ZONES */
    lv_obj_t *radius_row, *zoom_row, *job_row;
    if (heading(s, "PRÉCHARGEMENT ET ZONES") == NULL ||
        (s->prefetch = toggle(s, s->content, "Préchargement autour de la position GPS", switch_changed)) == NULL ||
        (s->prefetch_note = text(s->content, "", small(s), 0x81758E, true)) == NULL ||
        (radius_row = row_of(s->content, c)) == NULL || text(radius_row, "Rayon", small(s), 0xE6DCF7, false) == NULL)
        return false;
    for (size_t i = 0; i < 4; ++i) {
        static const char *labels[4] = {"5 km", "10 km", "25 km", "50 km"};
        if ((s->radius[i] = button(s, radius_row, labels[i], false, step_clicked)) == NULL)
            return false;
    }
    lv_obj_t *zoom_max_row;
    if ((zoom_row = row_of(s->content, c)) == NULL || text(zoom_row, "Zoom de", small(s), 0xE6DCF7, false) == NULL ||
        !stepper(s, zoom_row, &s->zoom_min_less, &s->zoom_value, &s->zoom_min_more) ||
        (zoom_max_row = c ? row_of(s->content, c) : zoom_row) == NULL ||
        text(zoom_max_row, "à", small(s), 0xE6DCF7, false) == NULL ||
        !stepper(s, zoom_max_row, &s->zoom_max_less, &s->zoom_max_value, &s->zoom_max_more) ||
        (s->estimate = text(s->content, "", small(s), 0xCBB8EA, true)) == NULL ||
        (s->download = button(s, s->content, "TÉLÉCHARGER LA ZONE", true, nothing_clicked)) == NULL ||
        (s->download_note = text(s->content, "", small(s), 0x81758E, true)) == NULL ||
        (s->progress = lv_bar_create(s->content)) == NULL ||
        (s->progress_note = text(s->content, "Aucun téléchargement en cours.", small(s), 0x81758E, true)) == NULL ||
        (job_row = row_of(s->content, c)) == NULL ||
        (s->pause = button(s, job_row, "PAUSE", false, nothing_clicked)) == NULL ||
        (s->resume = button(s, job_row, "REPRENDRE", false, nothing_clicked)) == NULL ||
        (s->cancel = button(s, job_row, "ANNULER", false, nothing_clicked)) == NULL)
        return false;
    lv_obj_set_size(s->progress, lv_pct(100), c ? 6 : 10);
    lv_bar_set_range(s->progress, 0, 1000);
    lv_bar_set_value(s->progress, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s->progress, lv_color_hex(0x2A1F3D), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s->progress, lv_color_hex(0x9A5DFF), LV_PART_INDICATOR);
    lv_obj_set_state(s->pause, LV_STATE_DISABLED, true);
    lv_obj_set_state(s->resume, LV_STATE_DISABLED, true);
    lv_obj_set_state(s->cancel, LV_STATE_DISABLED, true);

    /* CARTES PERMANENTES */
    if (heading(s, "CARTES PERMANENTES") == NULL || (s->permanent = box(s->content, false)) == NULL)
        return false;
    lv_obj_set_size(s->permanent, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s->permanent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->permanent, c ? 2 : 4, 0);
    lv_obj_set_hidden(s->scrim, true);
    return true;
}

static void configure_clicked(lv_event_t *e) { meshcore_map_settings_open(((sheet_t *)lv_event_get_user_data(e))->section); }

static void workspace_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != lv_event_get_current_target(e))
        return;
    sheet_t *s = lv_event_get_user_data(e);
    if (s->section != NULL)
        lv_obj_set_user_data(s->section, NULL);
    lv_free(s);
}

lv_obj_t *meshcore_map_settings_create(lv_obj_t *column, lv_obj_t *workspace)
{
    sheet_t *s = column && workspace ? lv_zalloc(sizeof(*s)) : NULL;
    if (s == NULL)
        return NULL;
    if (lv_obj_add_event_cb(workspace, workspace_deleted, LV_EVENT_DELETE, s) == NULL) {
        lv_free(s);
        return NULL;
    }
    s->workspace = workspace;
    s->compact = meshcore_ui_compact(workspace);
    bool c = s->compact;
    s->section = meshcore_ui_panel(column);
    if (s->section == NULL)
        return NULL; /* s is freed with the workspace */
    lv_obj_set_user_data(s->section, s);
    lv_obj_set_size(s->section, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(s->section, c ? 4 : 10, 0);
    lv_obj_set_style_pad_row(s->section, c ? 1 : 4, 0);
    lv_obj_set_style_border_width(s->section, 1, 0);
    lv_obj_set_style_border_color(s->section, lv_color_hex(0x352344), 0);
    lv_obj_set_flex_flow(s->section, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *head = meshcore_ui_label(s->section, "Carte", meshcore_typography_brand(), 0xC4A1FF);
    lv_obj_t *row = head ? box(s->section, false) : NULL;
    s->name = row ? text(row, "", meshcore_typography_navigation(c ? 320 : 1280), 0xF0E8FF, false) : NULL;
    s->configure = s->name ? button(s, row, c ? LV_SYMBOL_SETTINGS : "RÉGLER", true, configure_clicked) : NULL;
    s->summary = s->configure ? text(s->section, "", small(s), 0x81758E, true) : NULL;
    if (s->summary == NULL || !build_sheet(s)) {
        LV_LOG_ERROR("Cannot assemble Options > Carte");
        if (s->scrim != NULL)
            lv_obj_delete(s->scrim);
        s->scrim = NULL;
        lv_obj_set_user_data(s->section, NULL);
        lv_obj_delete(s->section);
        s->section = NULL;
        return NULL;
    }
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, c ? 6 : 14, 0);
    lv_obj_set_width(s->name, 0);
    lv_obj_set_flex_grow(s->name, 1);
    lv_label_set_long_mode(s->name, LV_LABEL_LONG_MODE_DOTS);
    meshcore_map_settings_update(s->section);
    return s->section;
}

void meshcore_map_settings_update(lv_obj_t *section)
{
    sheet_t *s = state(section);
    if (s == NULL)
        return;
    const meshcore_basemap_t *b = meshcore_map_current_basemap();
    char line[160];
    set_text(s->name, b != NULL ? b->name : "—");
    summary_text(line, sizeof(line));
    set_text(s->summary, line);
}

bool meshcore_map_settings_open(lv_obj_t *section)
{
    sheet_t *s = state(section);
    if (s == NULL)
        return false;
    build_lists(s);
    cache_used(true);
    refresh(s);
    lv_obj_set_hidden(s->scrim, false);
    lv_obj_move_foreground(s->scrim);
    lv_obj_scroll_to_y(s->content, 0, LV_ANIM_OFF);
    return true;
}

void meshcore_map_settings_dismiss(lv_obj_t *section)
{
    sheet_t *s = state(section);
    if (s != NULL)
        close_sheet(s);
}

bool meshcore_map_settings_snapshot(lv_obj_t *section, meshcore_map_settings_snapshot_t *out)
{
    sheet_t *s = state(section);
    if (s == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    const meshcore_basemap_t *b = meshcore_map_current_basemap();
    out->open = !lv_obj_is_hidden(s->scrim);
    snprintf(out->basemap, sizeof(out->basemap), "%s", b ? b->id : "");
    snprintf(out->summary, sizeof(out->summary), "%s", lv_label_get_text(s->summary));
    snprintf(out->estimate, sizeof(out->estimate), "%s", lv_label_get_text(s->estimate));
    snprintf(out->download_reason, sizeof(out->download_reason), "%s", lv_label_get_text(s->download_note));
    snprintf(out->prefetch_reason, sizeof(out->prefetch_reason), "%s", lv_label_get_text(s->prefetch_note));
    snprintf(out->used, sizeof(out->used), "%s", lv_label_get_text(s->used));
    out->rows = s->rows;
    out->permanent_rows = s->permanent_rows;
    out->configure = s->configure;
    out->close = s->close;
    out->strict = s->strict;
    out->keep = s->keep;
    out->prefetch = s->prefetch;
    out->cache_less = s->cache_less;
    out->cache_more = s->cache_more;
    out->clear = s->clear;
    out->download = s->download;
    out->pause = s->pause;
    out->resume = s->resume;
    out->cancel = s->cancel;
    out->zoom_min_less = s->zoom_min_less;
    out->zoom_min_more = s->zoom_min_more;
    out->zoom_max_less = s->zoom_max_less;
    out->zoom_max_more = s->zoom_max_more;
    out->progress = s->progress;
    memcpy(out->radius, s->radius, sizeof(out->radius));
    memcpy(out->row, s->row, sizeof(out->row));
    out->sheet = s->panel;
    out->content = s->content;
    return true;
}
