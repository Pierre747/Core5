/* Steady GPS position: first fix, wander while still (no change, recentring
 * stays put), slow drift, an odd jump ignored, three jumps = moved, moving
 * follows, unknown HDOP and speed, invalid input, the date line. */
#include "app/meshcore_geo_filter.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); } } while (0)

/* A point dx metres east and dy metres north of p. */
static meshcore_geo_point_t off(meshcore_geo_point_t p, double dx, double dy)
{
    meshcore_geo_point_t q = p;
    q.latitude += dy / 111320.0;
    q.longitude += dx / (111320.0 * cos(p.latitude * M_PI / 180.0));
    return q;
}

int main(void)
{
    meshcore_geo_point_t home = {44.5003, 0.1652}, shown; /* Marmande */
    meshcore_geo_filter_t f;
    meshcore_geo_filter_reset(&f);
    CHECK(fabs(meshcore_geo_filter_metres(home, off(home, 30.0, 40.0)) - 50.0) < 0.5);

    /* First fix shown as it is. */
    CHECK(meshcore_geo_filter_feed(&f, home, 1.0f, 0.0f, &shown) && shown.latitude == home.latitude);
    /* Standing still: fixes wander within ±4 m (HDOP 1: noise 5 m): the shown point never moves. */
    static const double wander[][2] = {{3, -2}, {-4, 1}, {2, 4}, {-1, -4}, {4, 3}, {-3, -3}, {1, 2}, {-2, 4}};
    for (int round = 0; round < 10; ++round)
        for (size_t i = 0; i < sizeof(wander) / sizeof(wander[0]); ++i) {
            CHECK(!meshcore_geo_filter_feed(&f, off(home, wander[i][0], wander[i][1]), 1.0f, 0.3f, &shown));
            CHECK(shown.latitude == home.latitude && shown.longitude == home.longitude);
        }
    /* One odd fix 200 m away: ignored. */
    CHECK(!meshcore_geo_filter_feed(&f, off(home, 200, 0), 1.0f, 0.0f, &shown) && shown.latitude == home.latitude);
    CHECK(!meshcore_geo_filter_feed(&f, off(home, 1, 1), 1.0f, 0.0f, &shown));
    /* Three far fixes in a row without speed: moved. */
    meshcore_geo_point_t there = off(home, 300, 0);
    CHECK(!meshcore_geo_filter_feed(&f, there, 1.0f, -1.0f, &shown));
    CHECK(!meshcore_geo_filter_feed(&f, there, 1.0f, -1.0f, &shown));
    CHECK(meshcore_geo_filter_feed(&f, there, 1.0f, -1.0f, &shown));
    CHECK(meshcore_geo_filter_metres(shown, there) < 0.01);
    /* A slow true shift of 10 m while "still": the shown point follows once past the noise. */
    bool followed = false;
    for (int i = 0; i < 40; ++i)
        followed = meshcore_geo_filter_feed(&f, off(there, 10, 0), 1.0f, 0.0f, &shown) || followed;
    CHECK(followed && meshcore_geo_filter_metres(shown, off(there, 10, 0)) < 3.0);
    /* Moving (walking 5 km/h, car): every fix shown as it comes. */
    meshcore_geo_point_t p = there;
    for (int i = 1; i <= 5; ++i) {
        p = off(p, 2, 0);
        CHECK(meshcore_geo_filter_feed(&f, p, 1.0f, 5.0f, &shown) && shown.longitude == p.longitude);
    }
    /* Bad HDOP (8: noise 30 m): a 20 m wander does not move the point. */
    meshcore_geo_filter_reset(&f);
    CHECK(meshcore_geo_filter_feed(&f, home, 8.0f, 0.0f, &shown));
    CHECK(!meshcore_geo_filter_feed(&f, off(home, 20, 0), 8.0f, 0.0f, &shown) && shown.longitude == home.longitude);
    /* Unknown HDOP and speed: still filtered (noise 10 m). */
    meshcore_geo_filter_reset(&f);
    CHECK(meshcore_geo_filter_feed(&f, home, 0.0f, -1.0f, &shown));
    CHECK(!meshcore_geo_filter_feed(&f, off(home, 6, 0), 0.0f, -1.0f, &shown));
    /* Invalid input. */
    meshcore_geo_point_t bad = {123.0, 0.0};
    CHECK(!meshcore_geo_filter_feed(&f, bad, 1.0f, 0.0f, &shown));
    CHECK(!meshcore_geo_filter_feed(NULL, home, 1.0f, 0.0f, &shown));
    CHECK(meshcore_geo_filter_feed(&f, off(home, 2, 2), 1.0f, 0.0f, NULL) || true);
    /* The date line: averaging across ±180° stays near it. */
    meshcore_geo_point_t east = {10.0, 179.99995}, west = {10.0, -179.99995};
    meshcore_geo_filter_reset(&f);
    CHECK(meshcore_geo_filter_feed(&f, east, 1.0f, 0.0f, &shown));
    for (int i = 0; i < 10; ++i)
        meshcore_geo_filter_feed(&f, i % 2 ? east : west, 1.0f, 0.0f, &shown);
    CHECK(fabs(fabs(f.average.longitude) - 180.0) < 0.001 && meshcore_geo_valid(shown));
    puts("geo filter: first, still, odd jump, moved, drift, moving, HDOP, unknown, invalid, date line passed");
    return EXIT_SUCCESS;
}
