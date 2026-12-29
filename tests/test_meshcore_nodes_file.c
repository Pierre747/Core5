/* 0.9.49: what was learned of repeaters, rooms and sensors, written to
 * core5/config/nodes.txt and read back whole. */
#include "app/meshcore_nodes_file.h"
#include "app/meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static meshcore_model_t model, back;
static char text[MESHCORE_NODES_MAX + 1];

static meshcore_node_details_t *entry(meshcore_model_t *m, uint8_t k0)
{
    uint8_t key[6] = {k0, 0xFE, 0x2E, 0x0A, 0x0B, 0x0C};
    meshcore_node_details_t *e = meshcore_model_details_edit(m, key, true);
    CHECK(e != NULL);
    return e;
}

int main(void)
{
    meshcore_model_init(&model);
    meshcore_model_init(&back);
    meshcore_model_set_wall_clock(&model, 1797600000U, 0);
    meshcore_node_details_t *e = entry(&model, 0x86);
    e->type = MESHCORE_NODE_REPEATER;
    snprintf(e->name, sizeof(e->name), "Relais Gaujac \xF0\x9F\x93\xB6");
    e->has_location = true;
    e->latitude_e6 = 44489500;
    e->longitude_e6 = -102500;
    e->learned_epoch = 1797600100U;
    e->inquired_epoch = 1797600050U;
    e->kept = true;
    e->has_full_key = true;
    for (int k = 0; k < 32; ++k)
        e->full_key[k] = (uint8_t)(k < 6 ? e->key[k] : k);
    snprintf(e->firmware, sizeof(e->firmware), "v1.11.0-6d32193");
    snprintf(e->owner, sizeof(e->owner), "Pierre F4XYZ / Marmande");
    e->has_clock = true;
    e->clock_offset_s = -42;
    e->features = 0x80;
    e->has_advert_path = true;
    e->advert_epoch = 1797599000U;
    e->advert_path_len = 0x41;
    e->guest = MESHCORE_GUEST_ACCEPTED;
    e->has_stats = true;
    e->stats_epoch = 1797600060U;
    e->stats = (meshcore_repeater_stats_t){4120, 2, -112, -95, -10, 1234, 567, 3600, 259200, 11, 12, 13, 14, 5, 6, 7, 800, 9, true};
    e->has_neighbours = true;
    e->neighbour_total = 3;
    e->neighbour_count = 2;
    e->neighbours[0] = (meshcore_neighbour_t){{0xA0, 1, 2, 3, 4, 5}, 60, 40};
    e->neighbours[1] = (meshcore_neighbour_t){{0xB0, 1, 2, 3, 4, 5}, 4000000000U, -12};
    meshcore_node_details_t *r = entry(&model, 0x55); /* a room: little known */
    r->type = MESHCORE_NODE_ROOM;
    r->learned_epoch = 1797000000U;

    size_t n = meshcore_nodes_compose(&model, text, sizeof(text));
    CHECK(n > 0 && strstr(text, "[node 86fe2e0a0b0c]\ntype=2\nlearned=1797600100\nname=Relais Gaujac \xF0\x9F\x93\xB6\n"));
    CHECK(strstr(text, "position=44489500 -102500\n") && strstr(text, "neighbours=3 a00102030405:60:40 b00102030405:4000000000:-12\n"));
    CHECK(meshcore_nodes_parse(&back, text) == 2 && meshcore_model_detail_count(&back) == 2);
    const meshcore_node_details_t *b = meshcore_model_details(&back, e->key);
    CHECK(b && memcmp(b, e, sizeof(*b)) == 0); /* every field back */
    const meshcore_node_details_t *rb = meshcore_model_details(&back, r->key);
    CHECK(rb && rb->type == MESHCORE_NODE_ROOM && !rb->has_location && rb->name[0] == '\0' && rb->guest == MESHCORE_GUEST_UNTRIED);

    /* Damaged or foreign lines: skipped, the rest taken. */
    meshcore_model_init(&back);
    const char *odd = "# comment\nposition=1 2\n[node zz]\n[node 0102030405]\n[node 010203040506]\ntype=9\n"
                      "position=95000000 0\nname=\x01" "bad\x02\nfuture=1\nkey=0102\nguest=7\nstats=1 2\n"
                      "neighbours=2 nothex:1:2\n[node 0a0b0c0d0e0f]\r\nposition=1000000 2000000\r\n";
    CHECK(meshcore_nodes_parse(&back, odd) == 2);
    const uint8_t k1[6] = {1, 2, 3, 4, 5, 6}, k2[6] = {0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
    b = meshcore_model_details(&back, k1);
    CHECK(b && b->type == MESHCORE_NODE_UNKNOWN && !b->has_location && !b->has_full_key && b->guest == 0 && !b->has_stats);
    CHECK(b->has_neighbours && b->neighbour_total == 2 && b->neighbour_count == 0 && strcmp(b->name, " bad") != 0);
    b = meshcore_model_details(&back, k2);
    CHECK(b && b->has_location && b->latitude_e6 == 1000000 && b->longitude_e6 == 2000000);

    /* Too small: nothing half written. */
    CHECK(meshcore_nodes_compose(&model, text, 100) == 0 && text[0] == '\0');

    /* On disk, atomic; with nothing left, the file goes. */
    char root[] = "/tmp/meshcore-nodes-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(meshcore_nodes_save(&model, root));
    meshcore_model_init(&back);
    CHECK(meshcore_nodes_load(&back, root) && meshcore_model_detail_count(&back) == 2);
    CHECK(memcmp(meshcore_model_details(&back, e->key), e, sizeof(*e)) == 0);
    /* Read back, a node heard again without its name nor position takes them. */
    meshcore_node_t node;
    memset(&node, 0, sizeof(node));
    memcpy(node.key, e->key, 6);
    node.type = MESHCORE_NODE_REPEATER;
    CHECK(meshcore_model_heard_node(&back, &node));
    const meshcore_node_t *hn = meshcore_model_find_node(&back, e->key);
    CHECK(hn && strcmp(hn->name, e->name) == 0 && hn->has_location && hn->longitude_e6 == -102500);
    /* A person's position is not kept. */
    meshcore_node_t person;
    memset(&person, 0, sizeof(person));
    person.key[0] = 0x77;
    person.type = MESHCORE_NODE_CHAT;
    snprintf(person.name, sizeof(person.name), "Paul");
    person.has_location = true;
    person.latitude_e6 = 44500000;
    CHECK(meshcore_model_heard_node(&back, &person) && meshcore_model_details(&back, person.key) == NULL);
    meshcore_model_clear_details(&back);
    CHECK(meshcore_nodes_save(&back, root));
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", root, MESHCORE_NODES_PATH);
    CHECK(!meshcore_storage_is_file(path));
    CHECK(!meshcore_nodes_load(&back, root) && !meshcore_nodes_save(&back, NULL) && !meshcore_nodes_load(&back, ""));
    CHECK(meshcore_storage_remove_tree(root));

    /* Full: the one learned longest ago leaves. */
    meshcore_model_init(&back);
    meshcore_model_set_wall_clock(&back, 1797600000U, 0);
    for (unsigned int i = 0; i < MESHCORE_MODEL_MAX_DETAILS; ++i) {
        uint8_t key[6] = {0x20, (uint8_t)i, 1, 2, 3, 4};
        meshcore_node_details_t *f = meshcore_model_details_edit(&back, key, true);
        CHECK(f != NULL);
        f->learned_epoch = i == 7 ? 1 : 1797600000U + i;
    }
    uint8_t extra[6] = {0x30, 1, 2, 3, 4, 5}, seventh[6] = {0x20, 7, 1, 2, 3, 4}, sixth[6] = {0x20, 6, 1, 2, 3, 4};
    CHECK(meshcore_model_details_edit(&back, extra, true) != NULL && meshcore_model_detail_count(&back) == MESHCORE_MODEL_MAX_DETAILS);
    CHECK(meshcore_model_details(&back, seventh) == NULL && meshcore_model_details(&back, sixth) != NULL);
    puts("meshcore_nodes_file: ok");
    return 0;
}
