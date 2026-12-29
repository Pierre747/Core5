/* 0.9.44: quick replies, their file and their place in backups. */
#include "app/meshcore_backup.h"
#include "app/meshcore_quick_replies.h"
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

static void test_list(const char *dir)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/core5/config/quick_replies.txt", dir);
    /* No file: the examples, nothing written. */
    meshcore_quick_replies_set_storage(dir);
    CHECK(!meshcore_quick_replies_custom() && meshcore_quick_replies_count() == 6);
    CHECK(strcmp(meshcore_quick_replies_at(0), "Hello everyone") == 0 && meshcore_quick_replies_at(6) == NULL);
    CHECK(!meshcore_storage_is_file(path));
    /* A change: the examples become the user's list, written at once. */
    uint32_t gen = meshcore_quick_replies_generation();
    CHECK(meshcore_quick_replies_set(1, "  Bien reçu 👍  "));
    CHECK(meshcore_quick_replies_custom() && meshcore_quick_replies_generation() != gen);
    CHECK(strcmp(meshcore_quick_replies_at(1), "Bien reçu 👍") == 0 && strcmp(meshcore_quick_replies_at(0), "Hello everyone") == 0);
    CHECK(meshcore_storage_is_file(path));
    CHECK(!meshcore_quick_replies_set(1, "Bien reçu 👍")); /* unchanged */
    /* Refused: empty, too long, a line break, a bad index. */
    char longer[MESHCORE_QUICK_REPLY_BYTES + 2];
    memset(longer, 'a', sizeof(longer) - 1);
    longer[sizeof(longer) - 1] = '\0';
    CHECK(!meshcore_quick_replies_set(0, "   ") && !meshcore_quick_replies_set(0, longer));
    CHECK(!meshcore_quick_replies_set(0, "a\nb") && !meshcore_quick_replies_set(42, "x") && !meshcore_quick_replies_add(NULL));
    longer[MESHCORE_QUICK_REPLY_BYTES] = '\0'; /* exactly the limit */
    CHECK(meshcore_quick_replies_set(5, longer));
    /* Order and removal. */
    CHECK(meshcore_quick_replies_move(1, true) && strcmp(meshcore_quick_replies_at(0), "Bien reçu 👍") == 0);
    CHECK(!meshcore_quick_replies_move(0, true) && !meshcore_quick_replies_move(5, false));
    CHECK(meshcore_quick_replies_move(0, false) && strcmp(meshcore_quick_replies_at(1), "Bien reçu 👍") == 0);
    CHECK(meshcore_quick_replies_remove(0) && meshcore_quick_replies_count() == 5);
    CHECK(strcmp(meshcore_quick_replies_at(0), "Bien reçu 👍") == 0 && !meshcore_quick_replies_remove(5));
    /* Ten at most. */
    while (meshcore_quick_replies_count() < MESHCORE_QUICK_REPLIES_MAX)
        CHECK(meshcore_quick_replies_add("Encore une"));
    CHECK(!meshcore_quick_replies_add("Une de trop"));
    /* After a restart: the same list from the file. */
    meshcore_quick_replies_set_storage(dir);
    CHECK(meshcore_quick_replies_custom() && meshcore_quick_replies_count() == MESHCORE_QUICK_REPLIES_MAX);
    CHECK(strcmp(meshcore_quick_replies_at(0), "Bien reçu 👍") == 0 && strlen(meshcore_quick_replies_at(4)) == MESHCORE_QUICK_REPLY_BYTES);
    /* Hostile file lines skipped; eleven lines: ten taken. */
    meshcore_quick_replies_forget();
    CHECK(meshcore_quick_replies_parse("# comment\n\n   \nUn\r\nDeux\n\x01Trois\n4\n5\n6\n7\n8\n9\n10\n11\n") == 10);
    CHECK(strcmp(meshcore_quick_replies_at(0), "Un") == 0 && strcmp(meshcore_quick_replies_at(2), "4") == 0);
    /* All removed: an empty list stays empty (not the examples). */
    meshcore_quick_replies_set_storage(dir);
    while (meshcore_quick_replies_count() > 0)
        CHECK(meshcore_quick_replies_remove(0));
    meshcore_quick_replies_set_storage(dir);
    CHECK(meshcore_quick_replies_custom() && meshcore_quick_replies_count() == 0);
    /* Examples back: the file goes. */
    meshcore_quick_replies_reset();
    CHECK(!meshcore_quick_replies_custom() && meshcore_quick_replies_count() == 6 && !meshcore_storage_is_file(path));
    /* Replace (a backup restored). */
    const char *texts[] = {"Alpha", "", "Bravo\n", "Charlie"};
    meshcore_quick_replies_replace(texts, 4);
    CHECK(meshcore_quick_replies_count() == 2 && strcmp(meshcore_quick_replies_at(1), "Charlie") == 0);
    CHECK(meshcore_storage_is_file(path));
    /* Without storage: in memory only. */
    meshcore_quick_replies_forget();
    CHECK(meshcore_quick_replies_count() == 6 && meshcore_quick_replies_add("Sans carte") &&
          meshcore_quick_replies_count() == 7);
    char small[8];
    CHECK(meshcore_quick_replies_compose(small, sizeof(small)) == 0 && small[0] == '\0');
}

static void test_backup(void)
{
    static meshcore_backup_t in, out;
    static char text[MESHCORE_BACKUP_MAX];
    memset(&in, 0, sizeof(in));
    meshcore_prefs_defaults(&in.prefs);
    meshcore_map_config_defaults(&in.map);
    in.has_replies = true;
    for (size_t i = 0; i < MESHCORE_QUICK_REPLIES_MAX; ++i) {
        memset(in.replies[i], 'x', MESHCORE_QUICK_REPLY_BYTES);
        in.replies[i][MESHCORE_QUICK_REPLY_BYTES] = '\0';
        in.replies[i][0] = (char)('0' + (int)i);
        ++in.reply_count;
    }
    in.has_names = true; /* and every name: the largest backup */
    for (size_t i = 0; i < MESHCORE_MODEL_MAX_ALIASES; ++i) {
        in.names[in.name_count].key[0] = 0x40;
        in.names[in.name_count].key[1] = (uint8_t)i;
        memset(in.names[in.name_count].name, 'n', MESHCORE_MODEL_NAME_SIZE - 1U);
        ++in.name_count;
    }
    size_t n = meshcore_backup_compose(&in, text, sizeof(text));
    CHECK(n > 0 && strstr(text, "[replies]\nreply=0xx") != NULL);
    memset(&out, 0, sizeof(out));
    unsigned int sections = 0;
    CHECK(meshcore_backup_parse(text, &out, &sections) && sections == 4);
    CHECK(out.has_replies && out.reply_count == MESHCORE_QUICK_REPLIES_MAX && strcmp(out.replies[9], in.replies[9]) == 0);
    CHECK(out.name_count == MESHCORE_MODEL_MAX_ALIASES);
    /* The examples are not saved: no [replies], the list stays. */
    memset(&out, 0, sizeof(out));
    CHECK(meshcore_backup_parse("# CORE5 sauvegarde v1\n[prefs]\n", &out, &sections) && !out.has_replies);
}

int main(void)
{
    char dir[] = "/tmp/core5-replies-XXXXXX";
    if (mkdtemp(dir) == NULL)
        return EXIT_FAILURE;
    test_list(dir);
    test_backup();
    CHECK(meshcore_storage_remove_tree(dir));
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    printf("Quick replies: examples, edits, file, limits and backups passed\n");
    return EXIT_SUCCESS;
}
