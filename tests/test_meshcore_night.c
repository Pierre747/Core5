/* 0.9.44: night vision in the flush: each pixel becomes a red of its own
 * brightness, so a cyan or a green stays readable (it went grey with the
 * multiply filter). */
#include "ui/meshcore_night.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static uint16_t rgb(unsigned int hex)
{
    unsigned int r = hex >> 16 & 0xFF, g = hex >> 8 & 0xFF, b = hex & 0xFF;
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}

static unsigned int red(uint16_t p) { return p >> 11; }

int main(void)
{
    /* Only red is left, black stays black, white is the brightest red. */
    CHECK(meshcore_night_pixel(0) == 0 && meshcore_night_pixel(0xFFFF) == 0xF800);
    CHECK((meshcore_night_pixel(rgb(0x4FD1E8)) & 0x07FF) == 0);
    /* The Options cyan (Position, Wi-Fi, Date and time): as bright as the
     * violet of the other tiles, no longer far darker. */
    unsigned int cyan = red(meshcore_night_pixel(rgb(0x4FD1E8)));
    unsigned int violet = red(meshcore_night_pixel(rgb(0xA874FF)));
    CHECK(cyan >= 28 && violet >= 30);
    CHECK(red(meshcore_night_pixel(rgb(0x7FEB35))) >= 28); /* the OK green */
    CHECK(red(meshcore_night_pixel(0x07E0)) == 31);        /* pure green */
    /* Dark stays dark: the backgrounds are black (the eyes keep their night
     * adaptation), the dark violet surfaces nearly. */
    CHECK(red(meshcore_night_pixel(rgb(0x0D0B16))) == 0 && red(meshcore_night_pixel(rgb(0x120C1E))) <= 1);
    CHECK(red(meshcore_night_pixel(rgb(0xA99DBE))) >= 15); /* the grey subtitles stay readable */
    /* A band with a stride wider than the line: the padding is left alone. */
    uint16_t band[2][6];
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 6; ++x)
            band[y][x] = x < 4 ? rgb(0x4FD1E8) : 0x1234;
    /* 1.0.9: a light theme (DAY) is turned over: white ground black, dark
     * ink bright, black bright too. */
    CHECK(!meshcore_night_light());
    meshcore_night_set_light(true);
    CHECK(meshcore_night_pixel(0xFFFF) == 0 && meshcore_night_pixel(0) == 0xF800);
    CHECK(red(meshcore_night_pixel(rgb(0xF6F2F6))) == 0 && red(meshcore_night_pixel(rgb(0x2A2238))) >= 20);
    /* 1.0.10 (photos of the 01/01): the DAY theme's deep blue accent ink
     * bright, its grey subtitles and card borders readable. */
    CHECK(red(meshcore_night_pixel(rgb(0x00268F))) >= 28);
    CHECK(red(meshcore_night_pixel(rgb(0x414A62))) >= 17 && red(meshcore_night_pixel(rgb(0x71788A))) >= 10);
    CHECK(red(meshcore_night_pixel(rgb(0xBFC6D9))) >= 3 && red(meshcore_night_pixel(rgb(0xEDEEF0))) == 0);
    /* 1.0.11 (photos of the 01/01): the DAY theme's cyan, amber and green
     * inks (Options icons, radar) as bright as in the dark themes. */
    CHECK(red(meshcore_night_pixel(rgb(0x1799B0))) >= 26 && red(meshcore_night_pixel(rgb(0xBD790A))) >= 26 &&
          red(meshcore_night_pixel(rgb(0x5ECA14))) >= 24);
    CHECK(red(meshcore_night_pixel(rgb(0x414A62))) <= 26); /* a grey subtitle: not lifted by colour */
    /* 1.0.12 (photo of the 01/01, QWERTY chosen): a chosen button's blue
     * fill well under its text, the blue accent ink still bright. */
    CHECK(red(meshcore_night_pixel(rgb(0x4162BE))) <= 12 && red(meshcore_night_pixel(rgb(0x4062BF))) <= 12);
    CHECK(red(meshcore_night_pixel(rgb(0x000617))) == 31 && red(meshcore_night_pixel(rgb(0x1F46B3))) >= 20);
    uint16_t light_band[2] = {0x0000, 0xFFFF};
    meshcore_night_rgb565((uint8_t *)light_band, 2, 1, sizeof(light_band));
    CHECK(light_band[0] == 0xF800 && light_band[1] == 0);
    meshcore_night_set_light(false);
    CHECK(meshcore_night_pixel(0xFFFF) == 0xF800);
    meshcore_night_rgb565((uint8_t *)band, 4, 2, sizeof(band[0]));
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 6; ++x)
            CHECK(x < 4 ? band[y][x] == meshcore_night_pixel(rgb(0x4FD1E8)) : band[y][x] == 0x1234);
    /* Bad sizes: nothing touched. */
    uint16_t one = rgb(0xFFFFFF);
    meshcore_night_rgb565((uint8_t *)&one, 1, 1, 1);
    meshcore_night_rgb565(NULL, 1, 1, 2);
    CHECK(one == rgb(0xFFFFFF));
    puts("meshcore_night: ok");
    return 0;
}
