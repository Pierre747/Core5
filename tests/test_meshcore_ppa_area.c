/* 1.0.8: the areas the PPA is given, the ones the CPU turns. */
#include "app/meshcore_ppa_area.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

int main(void)
{
    /* The bands of every frame: 36 (or 24) lines, the whole width. */
    CHECK(meshcore_ppa_area_safe(36, 1280) && meshcore_ppa_area_safe(24, 1280) && meshcore_ppa_area_safe(720, 1280));
    /* The strip lost on ArtGateOne's ST7123 (issue #8 log): 7x1151. */
    CHECK(!meshcore_ppa_area_safe(7, 1151));
    /* Thin either way, or empty. */
    CHECK(!meshcore_ppa_area_safe(15, 400) && !meshcore_ppa_area_safe(400, 15) && !meshcore_ppa_area_safe(0, 0) &&
          !meshcore_ppa_area_safe(-5, 100));
    CHECK(meshcore_ppa_area_safe(16, 16));
    /* DIG-734: a small last unit (here 65 wide: 1 pixel in the last 64,
     * 17 high: 1 line in the last 16). */
    CHECK(meshcore_ppa_small_last_unit(65, 17) && !meshcore_ppa_area_safe(65, 17));
    CHECK(!meshcore_ppa_small_last_unit(64, 16) && meshcore_ppa_area_safe(64, 16));
    CHECK(!meshcore_ppa_small_last_unit(0, 10) && !meshcore_ppa_small_last_unit(10, -1));
    puts("ppa area: bands to the PPA, thin strips and small last units to the CPU");
    return 0;
}
