#include "meshcore_night.h"
#include <stdbool.h>

/* Brightness to red with a curve (gamma 1.6): the dark backgrounds stay
 * black (the eyes keep their night adaptation), the bright stays bright. */
static const uint8_t CURVE[32] = {0, 0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 21, 22, 23, 25, 26, 28, 29, 31};

static bool light;
/* 1.0.10: the DAY theme turned over. Its inks are dark and often blue (the
 * violet accents become a deep blue): their brightness is their luminance,
 * not their strongest channel, turned over, then this curve, which keeps the
 * ground black but lifts the middle tones (grey subtitles, card borders) to
 * about what the dark themes give in night vision (photos of the 01/01). */
static const uint8_t LIGHT[32] = {0, 0, 0, 1, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10, 10, 11,
                                  12, 14, 15, 16, 18, 18, 19, 22, 26, 28, 30, 31, 31, 31, 31, 31};
void meshcore_night_set_light(bool on) { light = on; }
bool meshcore_night_light(void) { return light; }

uint16_t meshcore_night_pixel(uint16_t p)
{
    unsigned int r = (p >> 11) & 0x1FU, g = (p >> 6) & 0x1FU, b = p & 0x1FU; /* green on 5 bits too */
    if (light) { /* 1.0.9: the light ground black, the dark ink bright */
        unsigned int y = (r * 77U + g * 150U + b * 29U) >> 8; /* 0..31 */
        /* 1.0.11: the DAY theme's coloured inks (cyan, amber, green) are
         * of middle lightness: turned over they went dim (the Options icons,
         * the radar). Their colourfulness counts as ink: a grey gets nothing. */
        unsigned int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
        /* 1.0.12: not the blues. The DAY theme's violet fills (a chosen
         * button, QWERTY or Français; primary buttons) are middle blues:
         * lifted, they went as bright as their text (photo of the 01/01).
         * Its blue inks are dark enough to be bright without it. */
        bool blue = b >= r && b >= g && g * 4U < b * 3U;
        unsigned int v = 31U - (y > 31U ? 31U : y) + (!blue && mx - mn > 4U ? (mx - mn - 4U) * 5U / 8U : 0U);
        if (blue && v < 21U) /* a blue fill or surface: dim, as in the dark themes (11 there) */
            v = v * 2U / 3U;
        return (uint16_t)(LIGHT[v > 31U ? 31U : v] << 11);
    }
    unsigned int v = r > g ? r : g;
    v = v > b ? v : b;
    return (uint16_t)(CURVE[v] << 11);
}

void meshcore_night_rgb565(uint8_t *pixels, int32_t w, int32_t h, uint32_t stride)
{
    if (pixels == NULL || w <= 0 || h <= 0 || stride < (uint32_t)w * 2U)
        return;
    for (int32_t y = 0; y < h; ++y) {
        uint16_t *row = (uint16_t *)(void *)(pixels + (size_t)y * stride);
        for (int32_t x = 0; x < w; ++x) {
            uint16_t p = row[x];
            if (p != 0 || light) /* black stays black, the most common case (dark themes) */
                row[x] = meshcore_night_pixel(p);
        }
    }
}
