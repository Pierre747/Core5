/* 1.0.7: the palettes of Options (violet, amber, glacier, day): every
 * colour of the violet design turned, readable on its ground in each. */
#include "ui/meshcore_theme.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static double channel(unsigned int v)
{
    double c = v / 255.0;
    return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(uint32_t rgb)
{
    return 0.2126 * channel(rgb >> 16 & 0xFF) + 0.7152 * channel(rgb >> 8 & 0xFF) + 0.0722 * channel(rgb & 0xFF);
}

/* WCAG contrast ratio, 1 to 21. */
static double contrast(uint32_t a, uint32_t b)
{
    double x = luminance(a), y = luminance(b);
    return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

static double hue(uint32_t rgb)
{
    double r = (rgb >> 16 & 0xFF) / 255.0, g = (rgb >> 8 & 0xFF) / 255.0, b = (rgb & 0xFF) / 255.0;
    double hi = fmax(r, fmax(g, b)), lo = fmin(r, fmin(g, b)), d = hi - lo, h;
    if (d < 1e-9)
        return -1.0;
    if (hi == r)
        h = fmod((g - b) / d + 6.0, 6.0);
    else if (hi == g)
        h = (b - r) / d + 2.0;
    else
        h = (r - g) / d + 4.0;
    return h * 60.0;
}

static bool near(double h, double target, double span) { return h >= 0 && fabs(h - target) <= span; }

int main(void)
{
    /* Violet: the design itself, nothing changed; out of range, violet. */
    const uint32_t design[] = {0x000000, 0xFFFFFF, 0x120C1E, 0xF0E8FF, 0xC99AFF, 0x7B4FD0, 0xFF5A6E, 0x7FE0B0, 0xF2B04C};
    for (unsigned int i = 0; i < sizeof(design) / sizeof(design[0]); ++i) {
        CHECK(meshcore_theme_map(MESHCORE_PALETTE_VIOLET, design[i]) == design[i]);
        CHECK(meshcore_theme_map(MESHCORE_PALETTE_COUNT, design[i]) == design[i]);
    }
    CHECK(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0xFF123456U) == meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0x123456U));

    /* Amber: the violets amber, the pinks red, the design's ambers orange;
     * greens and black stay. */
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0xC99AFF)), 38, 4));
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0x7B4FD0)), 38, 4));
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0xE0457B)), 6, 4));
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0xF2B04C)), 18, 4));
    CHECK(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0x7FE0B0) == 0x7FE0B0 || near(hue(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0x7FE0B0)), hue(0x7FE0B0), 2));
    CHECK(meshcore_theme_map(MESHCORE_PALETTE_AMBER, 0x000000) == 0x000000);

    /* Glacier: the violets icy blue, the design's cyans mint. */
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_GLACIER, 0xC99AFF)), 198, 4));
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_GLACIER, 0x4FD1E8)), 158, 4));

    /* Day: light ground, dark text, deep blue accents. */
    uint32_t ground = meshcore_theme_map(MESHCORE_PALETTE_DAY, 0x120C1E), text = meshcore_theme_map(MESHCORE_PALETTE_DAY, 0xF0E8FF);
    CHECK(luminance(ground) > 0.75 && luminance(text) < 0.03);
    CHECK(meshcore_theme_map(MESHCORE_PALETTE_DAY, 0x000000) == 0xFFFFFF);
    CHECK(near(hue(meshcore_theme_map(MESHCORE_PALETTE_DAY, 0xC99AFF)), 224, 4));
    CHECK(contrast(meshcore_theme_map(MESHCORE_PALETTE_DAY, 0xC99AFF), ground) >= 4.5); /* the accent reads on white */

    /* Each palette: what is read keeps its contrast on its ground. */
    const uint32_t grounds[] = {0x000000, 0x080712, 0x120C1E, 0x160F24};
    const struct {
        uint32_t colour;
        double least; /* the least contrast wanted, whatever the palette */
    } reads[] = {
        {0xF0E8FF, 7.0}, /* text */
        {0xEEE5FF, 7.0}, /* status bar text */
        {0xB4A7C8, 4.5}, /* secondary */
        {0xC99AFF, 4.5}, /* accent */
        {0x81758E, 3.0}, /* notes */
        {0xFF5A6E, 3.0}, /* danger */
        {0x7FE0B0, 3.0}, /* GPS green */
    };
    for (unsigned int p = 0; p < MESHCORE_PALETTE_COUNT; ++p)
        for (unsigned int g = 0; g < sizeof(grounds) / sizeof(grounds[0]); ++g)
            for (unsigned int r = 0; r < sizeof(reads) / sizeof(reads[0]); ++r) {
                uint32_t a = meshcore_theme_map((meshcore_palette_t)p, reads[r].colour);
                uint32_t b = meshcore_theme_map((meshcore_palette_t)p, grounds[g]);
                double c = contrast(a, b);
                if (c < reads[r].least) {
                    fprintf(stderr, "palette %u: %06X on %06X -> %06X on %06X, contrast %.2f < %.1f\n", p,
                            (unsigned)reads[r].colour, (unsigned)grounds[g], (unsigned)a, (unsigned)b, c, reads[r].least);
                    CHECK(false);
                }
            }

    /* In use: lv_color_hex() of the UI is the palette's colour, the same on
     * every call (the small memory of colours); back to violet. */
    CHECK(meshcore_theme_used() == MESHCORE_PALETTE_VIOLET);
    meshcore_theme_use(MESHCORE_PALETTE_GLACIER);
    CHECK(meshcore_theme_used() == MESHCORE_PALETTE_GLACIER);
    for (unsigned int round = 0; round < 3; ++round)
        for (uint32_t c = 0; c < 0x1000000U; c += 0x010307U) {
            lv_color_t got = lv_color_hex(c);
            uint32_t want = meshcore_theme_map(MESHCORE_PALETTE_GLACIER, c);
            CHECK(got.red == (want >> 16 & 0xFF) && got.green == (want >> 8 & 0xFF) && got.blue == (want & 0xFF));
        }
    meshcore_theme_use((meshcore_palette_t)42);
    CHECK(meshcore_theme_used() == MESHCORE_PALETTE_VIOLET);
    lv_color_t v = lv_color_hex(0xC99AFF);
    CHECK(v.red == 0xC9 && v.green == 0x9A && v.blue == 0xFF);
    puts("theme: violet as drawn, amber, glacier and day turned and readable");
    return 0;
}
