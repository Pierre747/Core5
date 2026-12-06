#include "meshcore_map_config.h"
#include "meshcore_basemap.h"
#include "meshcore_w3w.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const unsigned int cache_steps[] = {128, 256, 512, 1024, 2048, 4096};
static const unsigned int radius_steps[] = {5, 10, 25, 50};

void meshcore_map_config_defaults(meshcore_map_config_t *c)
{
    if (c == NULL)
        return;
    memset(c, 0, sizeof(*c));
    c->auto_cache = true;
    c->cache_mib = 512;
    c->radius_km = 10;
    c->zoom_min = 8; /* zooms 8 to 14 suit large areas (docs/MAPS.md) */
    c->zoom_max = 14;
    c->gps_enabled = true;
}

static unsigned int step(const unsigned int *steps, size_t n, unsigned int value, int dir)
{
    if (value < steps[0])
        return steps[0];
    size_t at = 0; /* largest allowed value not above value */
    for (size_t i = 0; i < n; ++i)
        if (steps[i] <= value)
            at = i;
    if (dir > 0)
        return at + 1 < n ? steps[at + 1] : steps[at];
    if (dir < 0)
        return steps[at] == value && at > 0 ? steps[at - 1] : steps[at];
    return steps[at];
}

unsigned int meshcore_map_cache_step(unsigned int mib, int dir)
{
    return step(cache_steps, sizeof(cache_steps) / sizeof(cache_steps[0]), mib, dir);
}

unsigned int meshcore_map_radius_step(unsigned int km, int dir)
{
    return step(radius_steps, sizeof(radius_steps) / sizeof(radius_steps[0]), km, dir);
}

void meshcore_map_config_sanitize(meshcore_map_config_t *c)
{
    if (c == NULL)
        return;
    c->basemap[sizeof(c->basemap) - 1] = '\0';
    c->cache_mib = meshcore_map_cache_step(c->cache_mib, 0);
    c->radius_km = meshcore_map_radius_step(c->radius_km, 0);
    if (c->zoom_max > MESHCORE_BASEMAP_MAX_ZOOM)
        c->zoom_max = MESHCORE_BASEMAP_MAX_ZOOM;
    if (c->zoom_min < 2)
        c->zoom_min = 2;
    if (c->zoom_min > c->zoom_max)
        c->zoom_min = c->zoom_max;
    c->fixed_words[sizeof(c->fixed_words) - 1] = '\0';
    char words[sizeof(c->fixed_words)];
    if (!c->fixed_set || !meshcore_geo_valid(c->fixed) || fabs(c->fixed.latitude) > MESHCORE_GEO_MAX_LATITUDE) {
        c->fixed_set = false;
        c->fixed.latitude = c->fixed.longitude = 0;
        c->fixed_words[0] = '\0';
    } else if (c->fixed_words[0] != '\0') {
        bool ok = meshcore_w3w_normalize(c->fixed_words, words, sizeof(words));
        snprintf(c->fixed_words, sizeof(c->fixed_words), "%s", ok ? words : "");
    }
}

void meshcore_map_format_bytes(uint64_t bytes, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    static const char *units[] = {"o", "Kio", "Mio", "Gio", "Tio"};
    double v = (double)bytes;
    size_t u = 0;
    while (v >= 1024.0 && u + 1 < sizeof(units) / sizeof(units[0])) {
        v /= 1024.0;
        ++u;
    }
    if (u == 0 || v >= 10.0) {
        snprintf(out, size, "%.0f %s", v, units[u]);
    } else {
        unsigned int tenths = (unsigned int)(v * 10.0 + 0.5);
        if (tenths % 10 == 0)
            snprintf(out, size, "%u %s", tenths / 10, units[u]); /* "1 Gio", not "1,0 Gio" */
        else
            snprintf(out, size, "%u,%u %s", tenths / 10, tenths % 10, units[u]);
    }
}

void meshcore_map_format_count(uint64_t count, char *out, size_t size)
{
    char digits[24], text[32];
    if (out == NULL || size == 0)
        return;
    int n = snprintf(digits, sizeof(digits), "%llu", (unsigned long long)count);
    size_t k = 0;
    for (int i = 0; i < n && k + 2 < sizeof(text); ++i) {
        if (i > 0 && (n - i) % 3 == 0)
            text[k++] = ' ';
        text[k++] = digits[i];
    }
    text[k] = '\0';
    snprintf(out, size, "%s", text);
}

void meshcore_map_format_estimate(uint64_t tiles, uint64_t bytes, unsigned int per_day, char *out, size_t size)
{
    char count[32], weight[24];
    if (out == NULL || size == 0)
        return;
    meshcore_map_format_count(tiles, count, sizeof(count));
    meshcore_map_format_bytes(bytes, weight, sizeof(weight));
    if (per_day == 0) {
        snprintf(out, size, "env. %s tuiles • %s", count, weight);
    } else if (tiles <= per_day) {
        snprintf(out, size, "env. %s tuiles • %s • %llu %% du quota du jour", count, weight,
                 (unsigned long long)((tiles * 100U + per_day - 1U) / per_day));
    } else {
        unsigned long long tenths = (tiles * 10U + per_day - 1U) / per_day;
        snprintf(out, size, "env. %s tuiles • %s • %llu,%llu jours de quota", count, weight, tenths / 10, tenths % 10);
    }
}
