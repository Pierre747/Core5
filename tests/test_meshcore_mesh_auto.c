/* Automatic MeshCore actions (0.8.0): advert position (none, about 1 km,
 * exact; at most every 10 min while moving), automatic flood advert. */
#include "app/meshcore_mesh_auto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static meshcore_model_t model;

/* What the provider would do: take the requests, answer them. */
static unsigned int adverts, locations;
static meshcore_advert_location_t sent;
static void serve(bool ok)
{
    meshcore_advert_scope_t scope;
    if (meshcore_model_take_advert_location(&model, &sent)) {
        ++locations;
        meshcore_model_advert_location_result(&model, ok);
    }
    if (meshcore_model_take_advert(&model, &scope)) {
        CHECK(scope == MESHCORE_ADVERT_FLOOD);
        ++adverts;
        meshcore_model_advert_result(&model, ok, 0);
    }
}

int main(void)
{
    meshcore_mesh_auto_input_t in = {.advert_every_min = 0, .position = MESHCORE_ADVERT_POSITION_NONE,
                                     .has_point = true, .latitude_e6 = 44501234, .longitude_e6 = 166789};
    meshcore_advert_location_t l;
    /* Rounding to 0.01°: no more than about 1 km given away. */
    in.position = MESHCORE_ADVERT_POSITION_APPROX;
    CHECK(meshcore_mesh_auto_location(&in, &l) && l.share && l.latitude_e6 == 44500000 && l.longitude_e6 == 170000);
    in.latitude_e6 = -33456789;
    in.longitude_e6 = -70654999;
    CHECK(meshcore_mesh_auto_location(&in, &l) && l.latitude_e6 == -33460000 && l.longitude_e6 == -70650000);
    in.position = MESHCORE_ADVERT_POSITION_EXACT;
    CHECK(meshcore_mesh_auto_location(&in, &l) && l.latitude_e6 == -33456789);
    in.has_point = false; /* asked for, but no position known */
    CHECK(!meshcore_mesh_auto_location(&in, &l));
    in.position = MESHCORE_ADVERT_POSITION_NONE;
    CHECK(meshcore_mesh_auto_location(&in, &l) && !l.share && l.latitude_e6 == 0);
    in = (meshcore_mesh_auto_input_t){.position = MESHCORE_ADVERT_POSITION_NONE, .has_point = true,
                                      .latitude_e6 = 44501234, .longitude_e6 = 166789};

    meshcore_model_init(&model);
    meshcore_mesh_auto_t a;
    meshcore_mesh_auto_init(&a);
    uint32_t now = 1000;
    /* No radio: nothing. */
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == 0);
    CHECK(meshcore_model_set_link(&model, MESHCORE_LINK_CONNECTED, now));
    /* The radio's state not read yet: nothing either. */
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == 0);
    meshcore_advert_location_t radio = {.share = true, .latitude_e6 = 44000000, .longitude_e6 = 1000000};
    CHECK(meshcore_model_set_advert_location(&model, &radio));
    /* The radio shares, CORE5 says none: sent at once, coordinates wiped. */
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == MESHCORE_MESH_AUTO_LOCATION);
    serve(true);
    CHECK(locations == 1 && !sent.share && sent.latitude_e6 == 0 && !meshcore_model_advert_location(&model)->share);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == 0); /* settled */
    /* Approximate: the rounded point. */
    in.position = MESHCORE_ADVERT_POSITION_APPROX;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == MESHCORE_MESH_AUTO_LOCATION);
    serve(true);
    CHECK(locations == 2 && sent.share && sent.latitude_e6 == 44500000 && sent.longitude_e6 == 170000);
    /* A few hundred metres inside the same cell: nothing. */
    in.latitude_e6 += 2000;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == 0);
    /* Exact: the true point; then a move of 10 m is ignored, 100 m waits
     * the 10 minutes, then goes. */
    in.position = MESHCORE_ADVERT_POSITION_EXACT;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == 0); /* same share, moved < 10 min ago */
    now += MESHCORE_MESH_AUTO_MOVE_MS;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == MESHCORE_MESH_AUTO_LOCATION);
    serve(true);
    CHECK(locations == 3 && sent.latitude_e6 == 44503234 && sent.longitude_e6 == 166789);
    in.latitude_e6 += 90; /* 10 m */
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += MESHCORE_MESH_AUTO_MOVE_MS) == 0);
    in.latitude_e6 += 900; /* 100 m */
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == MESHCORE_MESH_AUTO_LOCATION);
    serve(true);
    in.latitude_e6 += 900;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 60000) == 0); /* only a minute later */
    /* A refused command: the setting stays to be sent, tried again later. */
    in.position = MESHCORE_ADVERT_POSITION_NONE;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == MESHCORE_MESH_AUTO_LOCATION);
    serve(false);
    CHECK(meshcore_model_advert_location(&model)->share);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == MESHCORE_MESH_AUTO_LOCATION);
    serve(true);
    CHECK(!meshcore_model_advert_location(&model)->share);

    /* Automatic advert every hour: the first 2 min after the radio is ready. */
    adverts = 0;
    meshcore_model_set_link(&model, MESHCORE_LINK_DISCONNECTED, now);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == 0);
    meshcore_model_set_link(&model, MESHCORE_LINK_CONNECTED, now);
    in.advert_every_min = 60;
    uint32_t ready = now;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == 0);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now = ready + MESHCORE_MESH_AUTO_FIRST_MS - 1) == 0);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now = ready + MESHCORE_MESH_AUTO_FIRST_MS) == MESHCORE_MESH_AUTO_ADVERT);
    serve(true);
    CHECK(adverts == 1);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 3599000U) == 0);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000U) == MESHCORE_MESH_AUTO_ADVERT);
    serve(true);
    /* An advert by hand 30 min later restarts the wait. */
    now += 1800000U;
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_ZERO_HOP));
    meshcore_advert_scope_t scope;
    CHECK(meshcore_model_take_advert(&model, &scope) && meshcore_model_advert_result(&model, true, now));
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1800000U) == 0);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1800000U) == MESHCORE_MESH_AUTO_ADVERT);
    serve(true);
    /* A position to send first: the advert waits for it, then carries it. */
    in.position = MESHCORE_ADVERT_POSITION_EXACT;
    now += 3600000U;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == MESHCORE_MESH_AUTO_LOCATION);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now) == 0); /* the position is in flight */
    serve(true);
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 1000) == MESHCORE_MESH_AUTO_ADVERT);
    serve(true);
    /* Off: never. */
    in.advert_every_min = 0;
    CHECK(meshcore_mesh_auto_step(&a, &model, &in, now += 86400000U) == 0);
    puts("Mesh auto: advert position (none, approximate, exact, moves limited), automatic advert passed");
    return EXIT_SUCCESS;
}
