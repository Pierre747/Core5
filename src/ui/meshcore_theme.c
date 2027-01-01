#define MESHCORE_THEME_IMPLEMENTATION
#include "meshcore_theme.h"

/* 1.0.7: each colour of the violet design, moved in hue (and, for day, in
 * lightness) by the palette. Hue in degrees, saturation and lightness 0..1
 * (HSL). */

static meshcore_palette_t used = MESHCORE_PALETTE_VIOLET;

/* A small direct-mapped memory of the colours already turned: the screens
 * ask for the same few dozen colours again and again. */
#define CACHE 64U
static uint32_t cache_in[CACHE], cache_out[CACHE];
static bool cache_set[CACHE];

void meshcore_theme_use(meshcore_palette_t palette)
{
    used = (unsigned int)palette < MESHCORE_PALETTE_COUNT ? palette : MESHCORE_PALETTE_VIOLET;
    for (unsigned int i = 0; i < CACHE; ++i)
        cache_set[i] = false;
}

meshcore_palette_t meshcore_theme_used(void) { return used; }

static float maxf(float a, float b) { return a > b ? a : b; }
static float minf(float a, float b) { return a < b ? a : b; }

static void to_hsl(uint32_t rgb, float *h, float *s, float *l)
{
    float r = (float)((rgb >> 16) & 0xFFU) / 255.0f, g = (float)((rgb >> 8) & 0xFFU) / 255.0f, b = (float)(rgb & 0xFFU) / 255.0f;
    float hi = maxf(r, maxf(g, b)), lo = minf(r, minf(g, b)), d = hi - lo;
    *l = (hi + lo) / 2.0f;
    if (d < 1e-6f) {
        *h = 0.0f;
        *s = 0.0f;
        return;
    }
    *s = *l > 0.5f ? d / (2.0f - hi - lo) : d / (hi + lo);
    if (hi == r)
        *h = (g - b) / d + (g < b ? 6.0f : 0.0f);
    else if (hi == g)
        *h = (b - r) / d + 2.0f;
    else
        *h = (r - g) / d + 4.0f;
    *h *= 60.0f;
}

static float channel(float p, float q, float t)
{
    if (t < 0.0f)
        t += 1.0f;
    if (t > 1.0f)
        t -= 1.0f;
    if (t < 1.0f / 6.0f)
        return p + (q - p) * 6.0f * t;
    if (t < 0.5f)
        return q;
    if (t < 2.0f / 3.0f)
        return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

static uint32_t byte(float v)
{
    v = v * 255.0f + 0.5f;
    return v <= 0.0f ? 0U : v >= 255.0f ? 255U : (uint32_t)v;
}

static uint32_t from_hsl(float h, float s, float l)
{
    if (s <= 0.0f) {
        uint32_t v = byte(l);
        return v << 16 | v << 8 | v;
    }
    float q = l < 0.5f ? l * (1.0f + s) : l + s - l * s, p = 2.0f * l - q, t = h / 360.0f;
    return byte(channel(p, q, t + 1.0f / 3.0f)) << 16 | byte(channel(p, q, t)) << 8 | byte(channel(p, q, t - 1.0f / 3.0f));
}

static bool within(float h, float from, float to) { return from <= to ? h >= from && h < to : h >= from || h < to; }

typedef struct {
    float violet;              /* where the violets (and the greys, tinted) go */
    float pink;                /* where the pinks and reds go, < 0 kept */
    float own_from, own_to, own; /* the design's colours of the new hue, moved aside, own < 0 none */
} turn_t;

static const turn_t turns[MESHCORE_PALETTE_COUNT] = {
    [MESHCORE_PALETTE_VIOLET] = {-1.0f, -1.0f, 0.0f, 0.0f, -1.0f},
    [MESHCORE_PALETTE_AMBER] = {38.0f, 6.0f, 25.0f, 60.0f, 18.0f},   /* warnings: amber to orange */
    [MESHCORE_PALETTE_GLACIER] = {198.0f, -1.0f, 170.0f, 220.0f, 158.0f}, /* cyans to mint */
    [MESHCORE_PALETTE_DAY] = {224.0f, -1.0f, 200.0f, 235.0f, 196.0f},
};

uint32_t meshcore_theme_map(meshcore_palette_t palette, uint32_t rgb)
{
    rgb &= 0xFFFFFFU;
    if ((unsigned int)palette >= MESHCORE_PALETTE_COUNT || palette == MESHCORE_PALETTE_VIOLET)
        return rgb;
    const turn_t *t = &turns[palette];
    float h, s, l;
    to_hsl(rgb, &h, &s, &l);
    /* Chroma: how coloured it looks. The violet-tinted whites and blacks of
     * the design have a high HSL saturation but almost no chroma. */
    float hi = (float)LV_MAX(LV_MAX((rgb >> 16) & 0xFFU, (rgb >> 8) & 0xFFU), rgb & 0xFFU) / 255.0f;
    float lo = (float)LV_MIN(LV_MIN((rgb >> 16) & 0xFFU, (rgb >> 8) & 0xFFU), rgb & 0xFFU) / 255.0f;
    bool grey = hi - lo < 0.10f;
    if (within(h, 230.0f, 325.0f) || grey)
        h = t->violet; /* violets, and the violet tint of the darks */
    else if (t->pink >= 0.0f && within(h, 325.0f, 12.0f))
        h = t->pink;
    else if (t->own >= 0.0f && within(h, t->own_from, t->own_to))
        h = t->own;
    if (palette == MESHCORE_PALETTE_DAY) {
        /* Light ground, dark ink: every lightness turned over. The grounds
         * (dark in the design) lose most of their tint; every ink (text,
         * lines, marks) stays at most half light, so it reads on white
         * (1.0.8: the dim labels of Home were a pale grey, issue #8), and a
         * colour keeps enough depth not to go black. */
        bool ground = l < 0.25f;
        l = 1.0f - l;
        if (ground) {
            if (l > 0.80f)
                s *= 0.35f;
        } else {
            float least = grey ? 0.0f : 0.28f;
            l = l < least ? least : l > 0.50f ? 0.50f : l;
        }
    }
    return from_hsl(h, s, l);
}

lv_color_t meshcore_theme_color(uint32_t rgb)
{
    rgb &= 0xFFFFFFU;
    if (used == MESHCORE_PALETTE_VIOLET)
        return lv_color_hex(rgb);
    unsigned int slot = (unsigned int)((rgb * 2654435761U) >> 26) % CACHE;
    if (!cache_set[slot] || cache_in[slot] != rgb) {
        cache_in[slot] = rgb;
        cache_out[slot] = meshcore_theme_map(used, rgb);
        cache_set[slot] = true;
    }
    return lv_color_hex(cache_out[slot]);
}
