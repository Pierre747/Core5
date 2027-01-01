#define _POSIX_C_SOURCE 200809L
#include "meshcore_basemap.h"
#include "meshcore_i18n.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LAYER_JSON_MAX 4096

const char *meshcore_tile_format_extension(unsigned int format)
{
    return format == MESHCORE_TILE_FORMAT_PNG ? "png" : format == MESHCORE_TILE_FORMAT_JPEG ? "jpg" : "bin";
}

/* Copies text, cut on a UTF-8 character boundary when too long. */
static void copy_text(char *out, size_t size, const char *text)
{
    size_t n = strlen(text);
    if (n >= size) {
        n = size - 1U;
        while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80)
            --n;
    }
    memcpy(out, text, n);
    out[n] = '\0';
}

/* ---- A small JSON reader for layer.json (one flat object) ------------------- */

typedef struct {
    const char *p, *end;
} json_t;

static void skip_space(json_t *j)
{
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r'))
        ++j->p;
}

static bool expect(json_t *j, char c)
{
    skip_space(j);
    if (j->p >= j->end || *j->p != c)
        return false;
    ++j->p;
    return true;
}

static int hex(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* String into out (UTF-8, truncated on a character boundary); out may be NULL. */
static bool string(json_t *j, char *out, size_t size)
{
    size_t n = 0;
    if (!expect(j, '"'))
        return false;
    while (j->p < j->end && *j->p != '"') {
        unsigned char c = (unsigned char)*j->p++;
        char buf[4];
        size_t len = 1;
        buf[0] = (char)c;
        if (c < 0x20)
            return false;
        if (c == '\\') {
            if (j->p >= j->end)
                return false;
            char e = *j->p++;
            if (e == 'u') {
                if (j->end - j->p < 4)
                    return false;
                unsigned int cp = 0;
                for (int i = 0; i < 4; ++i) {
                    int h = hex(j->p[i]);
                    if (h < 0)
                        return false;
                    cp = cp << 4 | (unsigned int)h;
                }
                j->p += 4;
                if (cp >= 0xD800 && cp <= 0xDFFF)
                    cp = 0xFFFD; /* no surrogate pairs in a layer name */
                if (cp < 0x80) {
                    buf[0] = (char)cp;
                } else if (cp < 0x800) {
                    buf[0] = (char)(0xC0 | cp >> 6);
                    buf[1] = (char)(0x80 | (cp & 0x3F));
                    len = 2;
                } else {
                    buf[0] = (char)(0xE0 | cp >> 12);
                    buf[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
                    buf[2] = (char)(0x80 | (cp & 0x3F));
                    len = 3;
                }
            } else {
                const char *from = "\"\\/bfnrt", *to = "\"\\/\b\f\n\r\t";
                const char *at = strchr(from, e);
                if (at == NULL || e == '\0')
                    return false;
                buf[0] = to[at - from];
            }
        } else if (c >= 0x80) { /* copy the whole UTF-8 sequence */
            size_t extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
            if (extra == 0 || (size_t)(j->end - j->p) < extra)
                return false;
            for (size_t i = 0; i < extra; ++i) {
                if (((unsigned char)j->p[i] & 0xC0) != 0x80)
                    return false;
                buf[1 + i] = j->p[i];
            }
            j->p += extra;
            len = 1 + extra;
        }
        if (out != NULL && n + len < size) {
            memcpy(out + n, buf, len);
            n += len;
        }
    }
    if (out != NULL && size > 0)
        out[n] = '\0';
    return expect(j, '"');
}

static bool number(json_t *j, double *out)
{
    skip_space(j);
    char text[40];
    size_t n = 0;
    while (j->p < j->end && n + 1 < sizeof(text) && strchr("+-0123456789.eE", *j->p) != NULL && *j->p != '\0')
        text[n++] = *j->p++;
    text[n] = '\0';
    char *stop = NULL;
    *out = strtod(text, &stop);
    return n > 0 && stop == text + n;
}

static bool skip_value(json_t *j, int depth)
{
    skip_space(j);
    if (j->p >= j->end || depth > 8)
        return false;
    char c = *j->p;
    if (c == '"')
        return string(j, NULL, 0);
    if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        ++j->p;
        skip_space(j);
        if (j->p < j->end && *j->p == close) {
            ++j->p;
            return true;
        }
        for (;;) {
            if (c == '{' && (!string(j, NULL, 0) || !expect(j, ':')))
                return false;
            if (!skip_value(j, depth + 1))
                return false;
            skip_space(j);
            if (j->p < j->end && *j->p == ',') {
                ++j->p;
                continue;
            }
            return expect(j, close);
        }
    }
    for (const char *word = c == 't' ? "true" : c == 'f' ? "false" : c == 'n' ? "null" : NULL; word != NULL;) {
        size_t len = strlen(word);
        if ((size_t)(j->end - j->p) < len || memcmp(j->p, word, len) != 0)
            return false;
        j->p += len;
        return true;
    }
    double ignored;
    return number(j, &ignored);
}

static bool problem(meshcore_basemap_t *b, const char *text)
{
    copy_text(b->problem, sizeof(b->problem), text);
    b->usable = false;
    return false;
}

bool meshcore_basemap_parse_layer(const char *json, size_t size, meshcore_basemap_t *b)
{
    if (json == NULL || b == NULL)
        return false;
    json_t j = {json, json + size};
    char key[24], text[128];
    bool has_format = false, has_projection = false, has_min = false, has_max = false, has_attribution = false;
    double minzoom = 0, maxzoom = 0;
    if (!expect(&j, '{'))
        return problem(b, _("layer.json unreadable"));
    skip_space(&j);
    if (j.p < j.end && *j.p == '}')
        ++j.p;
    else
        for (;;) {
            if (!string(&j, key, sizeof(key)) || !expect(&j, ':'))
                return problem(b, _("layer.json unreadable"));
            skip_space(&j);
            bool is_text = j.p < j.end && *j.p == '"';
            if (strcmp(key, "minzoom") == 0 || strcmp(key, "maxzoom") == 0) {
                double v;
                if (!number(&j, &v) || v < 0 || v > 30 || v != (double)(int)v)
                    return problem(b, _("invalid zoom"));
                if (key[1] == 'i') {
                    minzoom = v;
                    has_min = true;
                } else {
                    maxzoom = v;
                    has_max = true;
                }
            } else if (strcmp(key, "bounds") == 0) {
                double v[4];
                if (!expect(&j, '['))
                    return problem(b, _("invalid bounds"));
                for (int i = 0; i < 4; ++i)
                    if (!number(&j, &v[i]) || (i < 3 && !expect(&j, ',')))
                        return problem(b, _("invalid bounds"));
                if (!expect(&j, ']') || v[0] < -180 || v[2] > 180 || v[1] < -90 || v[3] > 90 || v[0] >= v[2] ||
                    v[1] >= v[3])
                    return problem(b, _("invalid bounds"));
                b->has_bounds = true;
                b->west = v[0];
                b->south = v[1];
                b->east = v[2];
                b->north = v[3];
            } else if (is_text) {
                if (!string(&j, text, sizeof(text)))
                    return problem(b, _("layer.json unreadable"));
                if (strcmp(key, "name") == 0 && text[0] != '\0') {
                    copy_text(b->name, sizeof(b->name), text);
                } else if (strcmp(key, "attribution") == 0) {
                    copy_text(b->attribution, sizeof(b->attribution), text);
                    has_attribution = text[0] != '\0';
                } else if (strcmp(key, "license") == 0 || strcmp(key, "licence") == 0) {
                    copy_text(b->licence, sizeof(b->licence), text);
                } else if (strcmp(key, "format") == 0) {
                    has_format = true;
                    if (strcmp(text, "png") == 0)
                        b->format = MESHCORE_TILE_FORMAT_PNG;
                    else if (strcmp(text, "jpg") == 0 || strcmp(text, "jpeg") == 0)
                        b->format = MESHCORE_TILE_FORMAT_JPEG;
                    else if (strcmp(text, "bin") == 0 || strcmp(text, "rgb565") == 0)
                        b->format = MESHCORE_TILE_FORMAT_BIN;
                    else
                        return problem(b, _("format not supported"));
                } else if (strcmp(key, "projection") == 0) {
                    has_projection = true;
                    if (strcmp(text, "EPSG:3857") != 0 && strcmp(text, "EPSG:900913") != 0)
                        return problem(b, _("projection other than EPSG:3857"));
                } else if (strcmp(key, "style") == 0) {
                    copy_text(b->style, sizeof(b->style), text);
                } else if (strcmp(key, "scheme") == 0 && strcmp(text, "xyz") != 0) {
                    return problem(b, _("scheme other than XYZ"));
                }
            } else if (!skip_value(&j, 0)) {
                return problem(b, _("layer.json unreadable"));
            }
            skip_space(&j);
            if (j.p < j.end && *j.p == ',') {
                ++j.p;
                continue;
            }
            if (!expect(&j, '}'))
                return problem(b, _("layer.json unreadable"));
            break;
        }
    skip_space(&j);
    if (j.p != j.end)
        return problem(b, _("layer.json unreadable"));
    if (!has_format)
        return problem(b, _("format missing"));
    if (!has_projection)
        return problem(b, _("projection missing"));
    if (!has_min || !has_max || minzoom > maxzoom)
        return problem(b, _("zooms missing"));
    if (!has_attribution)
        return problem(b, _("attribution missing"));
    if (minzoom > MESHCORE_BASEMAP_MAX_ZOOM)
        return problem(b, _("zooms beyond 19"));
    b->min_zoom = (unsigned int)minzoom;
    b->max_zoom = maxzoom > MESHCORE_BASEMAP_MAX_ZOOM ? MESHCORE_BASEMAP_MAX_ZOOM : (unsigned int)maxzoom;
    if (b->licence[0] == '\0')
        snprintf(b->licence, sizeof(b->licence), "%s", _("license not given"));
    b->usable = true;
    b->problem[0] = '\0';
    return true;
}

/* ---- Catalogue ------------------------------------------------------------------ */

#define GEOAPIFY_ATTRIBUTION "Powered by Geoapify • © OpenMapTiles • © OpenStreetMap contributors"

static const struct {
    meshcore_provider_t provider;
    const char *style, *name, *attribution, *licence;
} builtins[] = {
    {MESHCORE_PROVIDER_GEOAPIFY, "dark-matter", "Geoapify Dark Matter", GEOAPIFY_ATTRIBUTION, N_("Geoapify terms • ODbL")},
    {MESHCORE_PROVIDER_GEOAPIFY, "dark-matter-purple-roads", N_("Geoapify Dark Matter purple"), GEOAPIFY_ATTRIBUTION,
     N_("Geoapify terms • ODbL")},
    {MESHCORE_PROVIDER_GEOAPIFY, "dark-matter-dark-grey", N_("Geoapify Dark Matter grey"), GEOAPIFY_ATTRIBUTION,
     N_("Geoapify terms • ODbL")},
    {MESHCORE_PROVIDER_CARTO, "dark_all", "CARTO Dark Matter", "© OpenStreetMap contributors • © CARTO",
     N_("CARTO terms • ODbL")},
    /* 0.9.4: no key needed. "sombre" is the standard map turned dark on the
     * Tab5 (the OSMF serves no dark style). */
    {MESHCORE_PROVIDER_OSM, "sombre", N_("OpenStreetMap dark"), "© OpenStreetMap contributors",
     N_("OSMF tile policy • ODbL")},
    {MESHCORE_PROVIDER_OSM, "standard", N_("OpenStreetMap light"), "© OpenStreetMap contributors",
     N_("OSMF tile policy • ODbL")},
    /* 1.0.9: the light twins, for the DAY theme (meshcore_basemap_light_twin). */
    {MESHCORE_PROVIDER_GEOAPIFY, "positron", "Geoapify Positron", GEOAPIFY_ATTRIBUTION, N_("Geoapify terms • ODbL")},
    {MESHCORE_PROVIDER_CARTO, "light_all", "CARTO Positron", "© OpenStreetMap contributors • © CARTO",
     N_("CARTO terms • ODbL")},
};

static const char *provider_dir(meshcore_provider_t p)
{
    return p == MESHCORE_PROVIDER_GEOAPIFY ? "geoapify" : p == MESHCORE_PROVIDER_OSM ? "osm" : "carto";
}

static bool dir_has_zoom(const char *dir)
{
    char path[MESHCORE_BASEMAP_DIR_SIZE + 8];
    for (unsigned int z = 0; z <= MESHCORE_BASEMAP_MAX_ZOOM; ++z)
        if (snprintf(path, sizeof(path), "%s/%u", dir, z) < (int)sizeof(path) && meshcore_storage_is_dir(path))
            return true;
    return false;
}

/* snprintf that reports truncation (and keeps the compiler quiet about it). */
static bool format(char *out, size_t size, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(out, size, fmt, args);
    va_end(args);
    return n > 0 && (size_t)n < size;
}

static bool join(char *out, size_t size, const char *a, const char *b, const char *c)
{
    return format(out, size, "%s/%s%s%s", a, b, c[0] ? "/" : "", c);
}

static meshcore_basemap_t *add(meshcore_basemap_list_t *list)
{
    if (list->count >= MESHCORE_BASEMAP_MAX)
        return NULL;
    meshcore_basemap_t *b = &list->items[list->count++];
    memset(b, 0, sizeof(*b));
    b->min_zoom = 2;
    b->max_zoom = MESHCORE_BASEMAP_MAX_ZOOM;
    b->usable = true;
    return b;
}

static bool read_layer(const char *dir, meshcore_basemap_t *b)
{
    char path[MESHCORE_BASEMAP_DIR_SIZE + 16], json[LAYER_JSON_MAX];
    size_t size = 0;
    if (snprintf(path, sizeof(path), "%s/layer.json", dir) >= (int)sizeof(path))
        return problem(b, _("path too long"));
    if (!meshcore_storage_is_file(path))
        return problem(b, _("layer.json missing"));
    if (!meshcore_storage_read(path, (uint8_t *)json, sizeof(json), &size))
        return problem(b, _("layer.json too large or unreadable"));
    return meshcore_basemap_parse_layer(json, size, b);
}

/* Folders under core5/maps/<group>, sorted, at most MESHCORE_BASEMAP_MAX. */
static size_t list_dirs(const char *dir, char names[][32])
{
    size_t count = 0;
    DIR *d = opendir(dir);
    if (d == NULL)
        return 0;
    struct dirent *e;
    char path[MESHCORE_BASEMAP_DIR_SIZE + 40];
    while ((e = readdir(d)) != NULL && count < MESHCORE_BASEMAP_MAX) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= 32)
            continue;
        if (snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path) || !meshcore_storage_is_dir(path))
            continue;
        memcpy(names[count++], e->d_name, strlen(e->d_name) + 1U); /* length checked above */
    }
    closedir(d);
    for (size_t i = 1; i < count; ++i) /* insertion sort: a handful of names */
        for (size_t k = i; k > 0 && strcmp(names[k - 1], names[k]) > 0; --k) {
            char t[32];
            memcpy(t, names[k], 32);
            memcpy(names[k], names[k - 1], 32);
            memcpy(names[k - 1], t, 32);
        }
    return count;
}

size_t meshcore_basemap_scan_internal(const char *internal_root, meshcore_basemap_list_t *list)
{
    if (list == NULL)
        return 0;
    memset(list, 0, sizeof(*list));
    /* The built-ins as without a card, then each given its cache folder. */
    size_t n = meshcore_basemap_scan(NULL, list);
    if (internal_root == NULL || internal_root[0] == '\0' || !meshcore_storage_is_dir(internal_root))
        return n;
    for (size_t i = 0; i < list->count; ++i) {
        meshcore_basemap_t *b = &list->items[i];
        char cache_root[40];
        snprintf(cache_root, sizeof(cache_root), "core5/cache/%s", provider_dir(b->provider));
        if (!join(b->cache, sizeof(b->cache), internal_root, cache_root, b->style))
            b->cache[0] = '\0';
        b->permanent[0] = '\0';
        b->permanent_allowed = false;
        b->prefetch_allowed = false;
        b->small_cache = b->cache[0] != '\0';
    }
    return n;
}

size_t meshcore_basemap_scan(const char *root, meshcore_basemap_list_t *list)
{
    if (list == NULL)
        return 0;
    memset(list, 0, sizeof(*list));
    bool card = root != NULL && root[0] != '\0' && meshcore_storage_is_dir(root);
    char maps[MESHCORE_BASEMAP_DIR_SIZE], group[MESHCORE_BASEMAP_DIR_SIZE];
    if (card && !join(maps, sizeof(maps), root, "core5/maps", ""))
        card = false;
    for (size_t i = 0; i < sizeof(builtins) / sizeof(builtins[0]); ++i) {
        meshcore_basemap_t *b = add(list);
        bool geoapify = builtins[i].provider == MESHCORE_PROVIDER_GEOAPIFY;
        bool osm = builtins[i].provider == MESHCORE_PROVIDER_OSM;
        b->provider = builtins[i].provider;
        snprintf(b->id, sizeof(b->id), "%s/%s", provider_dir(b->provider), builtins[i].style);
        copy_text(b->style, sizeof(b->style), builtins[i].style);
        copy_text(b->name, sizeof(b->name), _(builtins[i].name));
        copy_text(b->attribution, sizeof(b->attribution), builtins[i].attribution);
        copy_text(b->licence, sizeof(b->licence), _(builtins[i].licence));
        b->format = MESHCORE_TILE_FORMAT_PNG;
        b->online = true;
        b->permanent_allowed = geoapify;
        b->prefetch_allowed = geoapify;
        b->cache_days = 30;
        b->cache_strict = !geoapify && !osm; /* CARTO: 30 days at most, proven by the clock */
        b->keyless = osm;
        b->darken = osm && strcmp(builtins[i].style, "sombre") == 0;
        b->dark = b->darken || strncmp(builtins[i].style, "dark", 4) == 0; /* 1.0.11 */
        if (card) {
            const char *style = builtins[i].style;
            char cache_root[40];
            snprintf(cache_root, sizeof(cache_root), "core5/cache/%s", provider_dir(b->provider));
            if (geoapify)
                join(b->permanent, sizeof(b->permanent), root, "core5/maps/geoapify", style);
            join(b->cache, sizeof(b->cache), root, cache_root, style);
            if (geoapify && meshcore_storage_is_dir(b->permanent)) {
                /* A layer.json made with the tiles describes them better. */
                meshcore_basemap_t parsed = *b;
                char path[MESHCORE_BASEMAP_DIR_SIZE + 16];
                snprintf(path, sizeof(path), "%s/layer.json", b->permanent);
                if (meshcore_storage_is_file(path) && read_layer(b->permanent, &parsed)) {
                    b->min_zoom = parsed.min_zoom;
                    b->max_zoom = parsed.max_zoom;
                    b->has_bounds = parsed.has_bounds;
                    b->west = parsed.west;
                    b->south = parsed.south;
                    b->east = parsed.east;
                    b->north = parsed.north;
                }
                b->local = dir_has_zoom(b->permanent);
            }
        }
    }
    if (!card)
        return list->count;
    /* Permanent Geoapify styles that are not built in, then custom maps. */
    static const struct {
        const char *group;
        meshcore_provider_t provider;
    } groups[] = {{"geoapify", MESHCORE_PROVIDER_GEOAPIFY}, {"custom", MESHCORE_PROVIDER_CUSTOM}};
    for (size_t g = 0; g < 2; ++g) {
        char names[MESHCORE_BASEMAP_MAX][32];
        if (!join(group, sizeof(group), maps, groups[g].group, ""))
            continue;
        size_t count = list_dirs(group, names);
        for (size_t i = 0; i < count; ++i) {
            char id[48];
            if (!format(id, sizeof(id), "%s/%s", groups[g].group, names[i]))
                continue;
            if (meshcore_basemap_find(list, id) != NULL)
                continue; /* built-in style, done above */
            meshcore_basemap_t *b = add(list);
            if (b == NULL)
                break;
            b->provider = groups[g].provider;
            copy_text(b->id, sizeof(b->id), id);
            copy_text(b->name, sizeof(b->name), names[i]);
            join(b->permanent, sizeof(b->permanent), group, names[i], "");
            b->permanent_allowed = true;
            if (groups[g].provider == MESHCORE_PROVIDER_GEOAPIFY)
                copy_text(b->style, sizeof(b->style), names[i]);
            read_layer(b->permanent, b);
            b->local = b->usable && dir_has_zoom(b->permanent);
        }
    }
    /* First format: <z> folders straight under core5/maps. */
    if (dir_has_zoom(maps)) {
        meshcore_basemap_t *b = add(list);
        if (b != NULL) {
            b->provider = MESHCORE_PROVIDER_LEGACY;
            snprintf(b->id, sizeof(b->id), "legacy");
            snprintf(b->name, sizeof(b->name), "%s", _("CORE5 map (BIN)"));
            snprintf(b->attribution, sizeof(b->attribution), "© OpenStreetMap contributors");
            snprintf(b->licence, sizeof(b->licence), "ODbL");
            copy_text(b->permanent, sizeof(b->permanent), maps);
            b->format = MESHCORE_TILE_FORMAT_BIN;
            b->permanent_allowed = true;
            b->local = true;
        }
    }
    return list->count;
}

const meshcore_basemap_t *meshcore_basemap_find(const meshcore_basemap_list_t *list, const char *id)
{
    for (size_t i = 0; list != NULL && id != NULL && i < list->count; ++i)
        if (strcmp(list->items[i].id, id) == 0)
            return &list->items[i];
    return NULL;
}

const char *meshcore_basemap_light_twin(const char *id)
{
    static const struct {
        const char *dark, *light;
    } twins[] = {
        {"osm/sombre", "osm/standard"},
        {"carto/dark_all", "carto/light_all"},
        {"geoapify/dark-matter", "geoapify/positron"},
        {"geoapify/dark-matter-purple-roads", "geoapify/positron"},
        {"geoapify/dark-matter-dark-grey", "geoapify/positron"},
    };
    for (size_t i = 0; id != NULL && i < sizeof(twins) / sizeof(twins[0]); ++i)
        if (strcmp(id, twins[i].dark) == 0)
            return twins[i].light;
    return NULL;
}

const meshcore_basemap_t *meshcore_basemap_default(const meshcore_basemap_list_t *list)
{
    for (size_t i = 0; list != NULL && i < list->count; ++i)
        if (list->items[i].local && list->items[i].usable)
            return &list->items[i];
    return meshcore_basemap_find(list, "geoapify/dark-matter");
}
