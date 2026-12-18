/* 0.9.41: the repeaters of a message's path, found among the nodes heard. */
#include "app/meshcore_path.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)
#include <string.h>

static meshcore_model_t model;

static void node(uint8_t k0, uint8_t k1, const char *name, meshcore_node_type_t type, bool located, double lat,
                 double lon, uint32_t heard)
{
    meshcore_node_t n;
    memset(&n, 0, sizeof(n));
    n.key[0] = k0;
    n.key[1] = k1;
    n.key[2] = (uint8_t)(heard & 0xFF);
    snprintf(n.name, sizeof(n.name), "%s", name);
    n.type = type;
    n.has_location = located;
    n.latitude_e6 = (int32_t)(lat * 1e6);
    n.longitude_e6 = (int32_t)(lon * 1e6);
    n.last_heard_ms = heard;
    CHECK(meshcore_model_heard_node(&model, &n));
}

int main(void)
{
    meshcore_model_init(&model);
    node(0xA1, 0x01, "Meilhan-RPT", MESHCORE_NODE_REPEATER, true, 44.51, 0.03, 10);
    node(0xB2, 0x02, "Escassefort", MESHCORE_NODE_REPEATER, false, 0, 0, 20);
    node(0xC3, 0x03, "Paul T-Deck", MESHCORE_NODE_CHAT, true, 44.50, 0.16, 30);
    node(0xC3, 0x04, "Marmande-RPT", MESHCORE_NODE_REPEATER, true, 44.50, 0.17, 40);
    meshcore_path_t p;
    const uint8_t hashes[] = {0xA1, 0xB2, 0xC3, 0xEE};
    CHECK(meshcore_path_resolve(&model, hashes, 1, 4, &p) == 4);
    CHECK(p.placed == 2);
    CHECK(p.hops[0].known && p.hops[0].placed && strcmp(p.hops[0].name, "Meilhan-RPT") == 0);
    CHECK(p.hops[1].known && !p.hops[1].placed && strcmp(p.hops[1].name, "Escassefort") == 0);
    /* Two nodes share C3: the repeater is preferred. */
    CHECK(strcmp(p.hops[2].name, "Marmande-RPT") == 0);
    CHECK(p.hops[2].point.latitude > 44.49 && p.hops[2].point.longitude > 0.169);
    /* Unknown: its identifier in hex. */
    CHECK(!p.hops[3].known && strcmp(p.hops[3].name, "EE") == 0);
    /* Two-byte identifiers. */
    const uint8_t two[] = {0xC3, 0x03};
    CHECK(meshcore_path_resolve(&model, two, 2, 1, &p) == 1 && strcmp(p.hops[0].name, "Paul T-Deck") == 0);
    /* 0.9.49: positions advertised before, kept in the details: a hop
     * heard without its position (Escassefort), and one not heard since
     * the start (EE), are placed; Escassefort keeps its node's name. */
    uint8_t esc[6] = {0xB2, 0x02, 20}, ee[6] = {0xEE, 0x05, 0x06};
    meshcore_node_details_t *e = meshcore_model_details_edit(&model, esc, true);
    CHECK(e != NULL);
    e->type = MESHCORE_NODE_REPEATER;
    e->has_location = true;
    e->latitude_e6 = 44470000;
    e->longitude_e6 = 330000;
    e = meshcore_model_details_edit(&model, ee, true);
    CHECK(e != NULL);
    e->type = MESHCORE_NODE_REPEATER;
    snprintf(e->name, sizeof(e->name), "Gaujac");
    e->has_location = true;
    e->latitude_e6 = 44489500;
    e->longitude_e6 = 102500;
    meshcore_model_details_changed(&model, NULL);
    CHECK(meshcore_path_resolve(&model, hashes, 1, 4, &p) == 4 && p.placed == 4);
    CHECK(p.hops[1].placed && strcmp(p.hops[1].name, "Escassefort") == 0 && p.hops[1].point.latitude > 44.46);
    CHECK(p.hops[3].known && p.hops[3].placed && strcmp(p.hops[3].name, "Gaujac") == 0);
    /* Limits. */
    uint8_t many[20];
    memset(many, 0xA1, sizeof(many));
    CHECK(meshcore_path_resolve(&model, many, 1, 20, &p) == MESHCORE_PATH_MAX);
    CHECK(meshcore_path_resolve(&model, many, 4, 1, &p) == 0);
    CHECK(meshcore_path_resolve(NULL, many, 1, 1, &p) == 1 && !p.hops[0].known);
    puts("meshcore_path: ok");
    return 0;
}
