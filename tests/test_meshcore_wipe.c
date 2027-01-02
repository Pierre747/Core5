/* Emergency wipe (0.9.21): what goes (history, map cache, logs, backups,
 * sealed keys and Wi-Fi passwords, nodes heard), what stays (settings, PIN,
 * language packs, permanent maps, battery curve), two roots, the thread,
 * bad arguments. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_storage.h"
#include "app/meshcore_wipe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr);                                                 \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    } while (0)

static void put(const char *root, const char *rel)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    CHECK(meshcore_storage_write_atomic(path, "x", 1));
}

static bool exists(const char *root, const char *rel)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    return meshcore_storage_is_file(path) || meshcore_storage_is_dir(path);
}

static const char *const gone[] = {"core5/history/dm-abcdef.bin", "core5/history/ch-0.bin", "core5/cache/osm/sombre/12/2048/1400.png",
                                   "core5/cache/geoapify/quota.txt", "core5/logs/core5-log-001.txt", "core5/backup/core5-backup-001.txt",
                                   "core5/keys.bin", "core5/wifi.bin", "core5/config/seen_nodes.txt",
                                   "core5/admin.bin" /* 1.2.0 */};
static const char *const kept[] = {"core5/config/prefs.txt", "core5/config/pin.txt", "core5/config/map.txt", "core5/lang/fr.lang",
                                   "core5/maps/geoapify/dark/10/1/1.png", "core5/battery.txt"};

static void fill(const char *root)
{
    for (size_t i = 0; i < sizeof(gone) / sizeof(gone[0]); ++i)
        put(root, gone[i]);
    for (size_t i = 0; i < sizeof(kept) / sizeof(kept[0]); ++i)
        put(root, kept[i]);
}

static void check_wiped(const char *root)
{
    for (size_t i = 0; i < sizeof(gone) / sizeof(gone[0]); ++i)
        CHECK(!exists(root, gone[i]));
    CHECK(!exists(root, "core5/history") && !exists(root, "core5/cache") && !exists(root, "core5/logs") &&
          !exists(root, "core5/backup"));
    for (size_t i = 0; i < sizeof(kept) / sizeof(kept[0]); ++i)
        CHECK(exists(root, kept[i]));
}

int main(void)
{
    char a[64], b[64];
    snprintf(a, sizeof(a), "/tmp/core5-wipe-a-XXXXXX");
    snprintf(b, sizeof(b), "/tmp/core5-wipe-b-XXXXXX");
    CHECK(mkdtemp(a) != NULL && mkdtemp(b) != NULL);

    /* Bad arguments; nothing there yet is not a failure. */
    CHECK(!meshcore_wipe_root(NULL) && !meshcore_wipe_root(""));
    CHECK(meshcore_wipe_root(a));

    /* In the calling thread. */
    fill(a);
    CHECK(meshcore_wipe_root(a));
    check_wiped(a);
    CHECK(meshcore_wipe_root(a)); /* again: nothing left, still fine */

    /* In a thread, two roots (microSD and internal storage), one skipped. */
    fill(a);
    fill(b);
    meshcore_wipe_job_t job;
    CHECK(meshcore_wipe_job_init(&job));
    CHECK(meshcore_wipe_job_state(&job, NULL) == MESHCORE_WIPE_IDLE);
    const char *roots[] = {a, b};
    const char *too_many[] = {a, b, a};
    CHECK(!meshcore_wipe_job_start(&job, too_many, 3));
    CHECK(!meshcore_wipe_job_start(&job, NULL, 1));
    CHECK(meshcore_wipe_job_start(&job, roots, 2));
    bool ok = false;
    meshcore_wipe_state_t s = MESHCORE_WIPE_RUNNING;
    for (int i = 0; i < 500 && s != MESHCORE_WIPE_DONE; ++i) {
        s = meshcore_wipe_job_state(&job, &ok);
        struct timespec t = {0, 10 * 1000 * 1000};
        nanosleep(&t, NULL);
    }
    CHECK(s == MESHCORE_WIPE_DONE && ok);
    check_wiped(a);
    check_wiped(b);
    const char *one[] = {NULL, a};
    fill(a);
    CHECK(meshcore_wipe_job_start(&job, one, 2));
    meshcore_wipe_job_deinit(&job); /* waits for it */
    check_wiped(a);
    meshcore_wipe_job_deinit(&job); /* twice: harmless */

    puts("Emergency wipe: history, map cache, logs, backups, keys, Wi-Fi passwords and nodes heard removed; settings, PIN, "
         "language packs, permanent maps and battery curve kept; two roots in a thread passed");
    return 0;
}
