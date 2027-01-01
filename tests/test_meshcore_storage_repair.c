/* 1.0.3 (issue #6): the internal memory repaired. Files kept in memory,
 * written back identical under a new root, map tiles left out, a full
 * buffer refusing (nothing may be formatted then), the disk use counted in
 * 4 KB clusters. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_storage.h"
#include "app/meshcore_storage_repair.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr);                                                 \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    } while (0)

static unsigned yields;
static void count_yield(void) { ++yields; }

static void put(const char *root, const char *rel, const char *text)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    CHECK(meshcore_storage_write_atomic(path, text, strlen(text)));
}

static bool same(const char *root, const char *rel, const char *text)
{
    char path[512];
    uint8_t buf[256];
    size_t size = 0;
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    return meshcore_storage_read(path, buf, sizeof(buf), &size) && size == strlen(text) &&
           memcmp(buf, text, size) == 0;
}

static bool exists(const char *root, const char *rel)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    return meshcore_storage_is_file(path) || meshcore_storage_is_dir(path);
}

int main(void)
{
    char base[] = "/tmp/meshcore-repair-XXXXXX";
    CHECK(mkdtemp(base) != NULL);
    char a[300], b[300];
    snprintf(a, sizeof(a), "%s/a", base);
    snprintf(b, sizeof(b), "%s/b", base);
    put(a, "core5/config/prefs.txt", "theme=violet\n");
    put(a, "core5/config/nodes.txt", "F59460 RAK4631 Repeater\n");
    put(a, "core5/history/ch0.txt", "hello \xC5\x82\n");
    put(a, "core5/wifi.bin", "x");
    put(a, "core5/empty.txt", "");
    put(a, "core5/cache/osm/1/2/3.png", "tile");

    /* one cluster per file with bytes (5, the empty one takes none) and per
     * folder below root (core5, config, history, cache, osm, 1, 2: 7) */
    CHECK(meshcore_repair_disk_use(a) == (5U + 7U) * MESHCORE_REPAIR_CLUSTER);
    CHECK(meshcore_repair_disk_use(NULL) == 0);

    meshcore_repair_t *r = meshcore_repair_new(4096);
    CHECK(r != NULL);
    CHECK(meshcore_repair_collect(r, a, count_yield));
    CHECK(meshcore_repair_files(r) == 5); /* the tile left out */
    CHECK(meshcore_repair_unreadable(r) == 0);
    CHECK(yields == 5);
    CHECK(meshcore_repair_bytes(r) == strlen("theme=violet\n") + strlen("F59460 RAK4631 Repeater\n") +
                                          strlen("hello \xC5\x82\n") + 1U);
    CHECK(meshcore_repair_write(r, b, NULL));
    CHECK(same(b, "core5/config/prefs.txt", "theme=violet\n"));
    CHECK(same(b, "core5/config/nodes.txt", "F59460 RAK4631 Repeater\n"));
    CHECK(same(b, "core5/history/ch0.txt", "hello \xC5\x82\n"));
    CHECK(same(b, "core5/wifi.bin", "x"));
    CHECK(exists(b, "core5/empty.txt"));
    CHECK(!exists(b, "core5/cache"));

    /* the same root wiped (as the format does) and written back */
    CHECK(meshcore_storage_remove_tree(a));
    CHECK(!exists(a, "core5"));
    CHECK(meshcore_repair_write(r, a, NULL));
    CHECK(same(a, "core5/config/prefs.txt", "theme=violet\n"));
    meshcore_repair_free(r);

    /* too big for the buffer: refused, so the firmware does not format */
    r = meshcore_repair_new(16);
    CHECK(r != NULL);
    CHECK(!meshcore_repair_collect(r, a, NULL));
    meshcore_repair_free(r);
    /* a root that does not exist: refused */
    r = meshcore_repair_new(64);
    CHECK(!meshcore_repair_collect(r, "/nonexistent/core5-repair", NULL));
    CHECK(!meshcore_repair_collect(NULL, a, NULL));
    CHECK(!meshcore_repair_write(NULL, a, NULL));
    meshcore_repair_free(r);
    meshcore_repair_free(NULL);

    CHECK(meshcore_storage_remove_tree(base));
    puts("storage repair: ok");
    return 0;
}
