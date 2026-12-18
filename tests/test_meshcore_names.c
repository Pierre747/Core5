/* 0.9.44: names given by the user to nodes, in the model and in
 * core5/config/names.txt. */
#include "app/meshcore_backup.h"
#include "app/meshcore_model.h"
#include "app/meshcore_names.h"
#include "app/meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x);                                 \
            ++failures;                                                                                           \
        }                                                                                                         \
    } while (0)

static meshcore_model_t model, other;
static unsigned int notified;
static void listener(const meshcore_model_t *m, void *user)
{
    (void)m;
    (void)user;
    ++notified;
}

static meshcore_node_t node(uint8_t first, const char *name, meshcore_node_type_t type)
{
    meshcore_node_t n;
    memset(&n, 0, sizeof(n));
    n.key[0] = first;
    n.key[1] = 0x11;
    n.key[5] = 0x55;
    snprintf(n.name, sizeof(n.name), "%s", name);
    n.type = type;
    return n;
}

static void test_model(void)
{
    meshcore_model_init(&model);
    CHECK(meshcore_model_subscribe(&model, listener, NULL));
    meshcore_node_t gaujac = node(0x86, "", MESHCORE_NODE_REPEATER), bob = node(0xB0, "Bob", MESHCORE_NODE_CHAT);
    CHECK(meshcore_model_heard_node(&model, &gaujac) && meshcore_model_heard_node(&model, &bob));
    const meshcore_node_t *g = meshcore_model_find_node(&model, gaujac.key), *b = meshcore_model_find_node(&model, bob.key);
    CHECK(g != NULL && b != NULL);
    /* None given: the advertised name, or nothing. */
    CHECK(meshcore_model_alias(&model, gaujac.key) == NULL && strcmp(meshcore_model_node_name(&model, g), "") == 0);
    CHECK(strcmp(meshcore_model_node_name(&model, b), "Bob") == 0);
    /* Given: first everywhere, the advertised one kept apart. */
    uint32_t gen = meshcore_model_alias_generation(&model);
    unsigned int before = notified;
    CHECK(meshcore_model_set_alias(&model, gaujac.key, "Relais du château 📶"));
    CHECK(notified > before && meshcore_model_alias_generation(&model) != gen);
    CHECK(strcmp(meshcore_model_node_name(&model, g), "Relais du château 📶") == 0 && g->name[0] == '\0');
    gen = meshcore_model_alias_generation(&model);
    CHECK(!meshcore_model_set_alias(&model, gaujac.key, "Relais du château 📶")); /* unchanged */
    CHECK(meshcore_model_alias_generation(&model) == gen);
    /* The owner renames it (advert): the user's name stays first. */
    CHECK(meshcore_model_set_node_name(&model, gaujac.key, "Repeater Gaujac"));
    CHECK(strcmp(g->name, "Repeater Gaujac") == 0 && strcmp(meshcore_model_node_name(&model, g), "Relais du château 📶") == 0);
    /* Refused: too long, a tab or a line break, an invalid key. */
    CHECK(!meshcore_model_set_alias(&model, bob.key, "123456789012345678901234567890123"));
    CHECK(!meshcore_model_set_alias(&model, bob.key, "a\tb") && !meshcore_model_set_alias(&model, bob.key, "a\nb"));
    CHECK(!meshcore_model_set_alias(&model, bob.key, "\xC3"));
    uint8_t zero[MESHCORE_MODEL_KEY_PREFIX] = {0};
    CHECK(!meshcore_model_set_alias(&model, zero, "X"));
    CHECK(!meshcore_model_set_alias(NULL, bob.key, "X") && meshcore_model_alias(NULL, bob.key) == NULL);
    /* Conversations: DM title is the user's name, else the advertised one now. */
    size_t dm = 0;
    CHECK(meshcore_model_contact_conversation(&model, b, &dm));
    const meshcore_conversation_t *c = meshcore_model_conversation(&model, dm);
    CHECK(strcmp(meshcore_model_conversation_name(&model, c), "Bob") == 0);
    CHECK(meshcore_model_set_node_name(&model, bob.key, "Bob B."));
    CHECK(strcmp(meshcore_model_conversation_name(&model, c), "Bob B.") == 0); /* renamed by its owner */
    CHECK(meshcore_model_set_alias(&model, bob.key, "Robert"));
    CHECK(strcmp(meshcore_model_conversation_name(&model, c), "Robert") == 0);
    /* Channel senders: by the advertised name. */
    CHECK(strcmp(meshcore_model_sender_name(&model, "Bob B."), "Robert") == 0);
    CHECK(strcmp(meshcore_model_sender_name(&model, "Alice"), "Alice") == 0);
    CHECK(strcmp(meshcore_model_sender_name(&model, NULL), "") == 0);
    /* Removed: back to the advertised name. */
    CHECK(meshcore_model_set_alias(&model, bob.key, ""));
    CHECK(meshcore_model_alias(&model, bob.key) == NULL && strcmp(meshcore_model_node_name(&model, b), "Bob B.") == 0);
    CHECK(!meshcore_model_set_alias(&model, bob.key, NULL)); /* nothing to remove */
    /* A name for a node not heard now is kept too; the limit. */
    for (unsigned int i = 0; meshcore_model_alias_count(&model) < MESHCORE_MODEL_MAX_ALIASES; ++i) {
        uint8_t k[MESHCORE_MODEL_KEY_PREFIX] = {0x20, (uint8_t)i, (uint8_t)(i >> 8), 1, 2, 3};
        CHECK(meshcore_model_set_alias(&model, k, "Nœud"));
    }
    CHECK(!meshcore_model_set_alias(&model, bob.key, "Full"));
    CHECK(meshcore_model_set_alias(&model, gaujac.key, "Gaujac")); /* an existing one still changes */
    meshcore_model_clear_aliases(&model);
    CHECK(meshcore_model_alias_count(&model) == 0 && strcmp(meshcore_model_node_name(&model, g), "Repeater Gaujac") == 0);
}

static void test_file(void)
{
    meshcore_model_init(&model);
    uint8_t a[MESHCORE_MODEL_KEY_PREFIX] = {0x86, 0xfe, 0x2e, 0xb4, 0x01, 0x02};
    uint8_t b[MESHCORE_MODEL_KEY_PREFIX] = {0xB0, 0x0B, 0, 0, 0, 1};
    CHECK(meshcore_model_set_alias(&model, a, "Gaujac 📶") && meshcore_model_set_alias(&model, b, "Robert = Bob"));
    static char text[MESHCORE_NAMES_MAX + 1];
    size_t n = meshcore_names_compose(&model, text, sizeof(text));
    CHECK(n > 0 && strstr(text, "86fe2eb40102\tGaujac 📶\n") != NULL);
    char small[20];
    CHECK(meshcore_names_compose(&model, small, sizeof(small)) == 0 && small[0] == '\0');
    meshcore_model_init(&other);
    CHECK(meshcore_names_parse(&other, text) == 2);
    CHECK(strcmp(meshcore_model_alias(&other, a), "Gaujac 📶") == 0 && strcmp(meshcore_model_alias(&other, b), "Robert = Bob") == 0);
    /* Hostile lines skipped; a later line replaces an earlier one. */
    meshcore_model_init(&other);
    CHECK(meshcore_names_parse(&other, "# comment\n86fe2eb4010\tshort key\nzzfe2eb40102\tbad hex\n86fe2eb40102 no tab\n"
                                       "86fe2eb40102\t\n86fe2eb40102\t123456789012345678901234567890123\n"
                                       "000000000000\tzero key\n86fe2eb40102\tGood\r\n86fe2eb40102\tBetter") == 2);
    CHECK(meshcore_model_alias_count(&other) == 1 && strcmp(meshcore_model_alias(&other, a), "Better") == 0);
    CHECK(meshcore_names_parse(&other, "") == 0);
    /* On disk: written, read back after a "restart", removed when empty. */
    char dir[] = "/tmp/core5-names-XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[256];
    snprintf(path, sizeof(path), "%s/core5/config/names.txt", dir);
    meshcore_model_init(&other);
    CHECK(!meshcore_names_load(&other, dir)); /* no file yet */
    CHECK(meshcore_names_save(&model, dir) && meshcore_storage_is_file(path));
    CHECK(meshcore_names_load(&other, dir) && meshcore_model_alias_count(&other) == 2);
    CHECK(strcmp(meshcore_model_alias(&other, b), "Robert = Bob") == 0);
    meshcore_model_clear_aliases(&model);
    CHECK(meshcore_names_save(&model, dir) && !meshcore_storage_is_file(path));
    CHECK(!meshcore_names_save(&model, NULL) && !meshcore_names_load(&other, ""));
    CHECK(meshcore_storage_remove_tree(dir));
}

static void test_backup(void)
{
    static meshcore_backup_t in, out;
    static char text[MESHCORE_BACKUP_MAX];
    memset(&in, 0, sizeof(in));
    meshcore_prefs_defaults(&in.prefs);
    meshcore_map_config_defaults(&in.map);
    in.has_names = true;
    for (size_t i = 0; i < MESHCORE_MODEL_MAX_ALIASES; ++i) { /* every name, at their longest */
        meshcore_alias_t *a = &in.names[in.name_count++];
        a->key[0] = 0x30;
        a->key[1] = (uint8_t)i;
        snprintf(a->name, sizeof(a->name), "%s", "Nœud très très long, numéro ");
        snprintf(a->name + strlen(a->name), sizeof(a->name) - strlen(a->name), "%u", (unsigned)i);
    }
    size_t n = meshcore_backup_compose(&in, text, sizeof(text));
    CHECK(n > 0 && strstr(text, "[names]\nname=300000000000 Nœud") != NULL);
    memset(&out, 0, sizeof(out));
    unsigned int sections = 0;
    CHECK(meshcore_backup_parse(text, &out, &sections) && sections == 3);
    CHECK(out.has_names && out.name_count == MESHCORE_MODEL_MAX_ALIASES);
    CHECK(memcmp(out.names[5].key, in.names[5].key, MESHCORE_MODEL_KEY_PREFIX) == 0 &&
          strcmp(out.names[5].name, in.names[5].name) == 0);
    /* An older backup has no [names]: the names given stay as they are. */
    memset(&out, 0, sizeof(out));
    CHECK(meshcore_backup_parse("# CORE5 sauvegarde v1 (CORE5 0.9.43)\n[prefs]\n[map]\n", &out, &sections));
    CHECK(!out.has_names && out.name_count == 0);
    /* Hostile name lines skipped. */
    memset(&out, 0, sizeof(out));
    CHECK(meshcore_backup_parse("# CORE5 sauvegarde v1\n[names]\nname=zz0000000000 Bad\nname=300000000000\n"
                                "name=3000000000001 No space\nname=300000000000 \x01Ctl\nname=300000000001 Fine\nother=1\n",
                                &out, &sections));
    CHECK(out.has_names && out.name_count == 1 && strcmp(out.names[0].name, "Fine") == 0);
}

int main(void)
{
    test_model();
    test_file();
    test_backup();
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    printf("Names given by the user: model, names.txt and backups passed\n");
    return EXIT_SUCCESS;
}
