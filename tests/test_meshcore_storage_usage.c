/* Storage page (0.9.19): what core5 holds by kind, the clean-ups (map tiles
 * but not the Geoapify quota, logs, every backup but the newest), refusals,
 * links never followed, the thread. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_storage.h"
#include "app/meshcore_storage_usage.h"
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

static char root[256];

static void put(const char *rel, size_t bytes)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    static unsigned char data[4096];
    CHECK(bytes <= sizeof(data));
    memset(data, 'x', bytes);
    CHECK(meshcore_storage_write_atomic(path, data, bytes));
}

static bool exists(const char *rel)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    return meshcore_storage_is_file(path) || meshcore_storage_is_dir(path);
}

static meshcore_usage_result_t wait_done(meshcore_usage_job_t *job)
{
    for (int i = 0; i < 500; ++i) {
        meshcore_usage_result_t r = meshcore_usage_job_result(job);
        if (r.state == MESHCORE_USAGE_DONE)
            return r;
        struct timespec t = {0, 10 * 1000 * 1000};
        nanosleep(&t, NULL);
    }
    CHECK(false);
    meshcore_usage_result_t none = {0};
    return none;
}

int main(void)
{
    snprintf(root, sizeof(root), "/tmp/core5-usage-XXXXXX");
    CHECK(mkdtemp(root) != NULL);
    meshcore_usage_t u;
    /* No core5 folder yet: nothing to say. */
    CHECK(!meshcore_usage_scan(root, &u, NULL) && u.files[0] == 0);
    CHECK(!meshcore_usage_scan(NULL, &u, NULL) && !meshcore_usage_scan(root, NULL, NULL));

    put("core5/cache/carto/dark_all/5/16/11.png", 1000);
    put("core5/cache/carto/dark_all/5/16/12.png", 1000);
    put("core5/cache/osm/standard/7/64/45.png", 500);
    put("core5/cache/geoapify/quota.txt", 10);
    put("core5/cache/geoapify/dark-matter/6/32/22.png", 700);
    put("core5/maps/geoapify/dark-matter/9/1/1.png", 300);
    put("core5/history/k0102030405aa.bin", 2000);
    put("core5/history/c00-12345678.bin", 400);
    put("core5/logs/core5-log-001.txt", 3000);
    put("core5/logs/core5-log-002.txt", 100);
    put("core5/backup/core5-sauvegarde-001.txt", 200);
    put("core5/backup/core5-sauvegarde-002.txt", 210);
    put("core5/backup/core5-sauvegarde-003.txt", 220);
    put("core5/lang/fr.lang", 4000);
    put("core5/config/prefs.txt", 50);
    put("core5/keys.bin", 64);
    put("core5/battery.txt", 30);
    put("autre/photo.jpg", 4000); /* outside core5: not CORE5's */

    CHECK(meshcore_usage_scan(root, &u, NULL) && !u.partial);
    CHECK(u.bytes[MESHCORE_USAGE_MAP_CACHE] == 3210 && u.files[MESHCORE_USAGE_MAP_CACHE] == 5);
    CHECK(u.bytes[MESHCORE_USAGE_MAPS] == 300 && u.files[MESHCORE_USAGE_MAPS] == 1);
    CHECK(u.bytes[MESHCORE_USAGE_HISTORY] == 2400 && u.files[MESHCORE_USAGE_HISTORY] == 2);
    CHECK(u.bytes[MESHCORE_USAGE_LOGS] == 3100 && u.files[MESHCORE_USAGE_LOGS] == 2);
    CHECK(u.bytes[MESHCORE_USAGE_BACKUPS] == 630 && u.files[MESHCORE_USAGE_BACKUPS] == 3);
    CHECK(u.bytes[MESHCORE_USAGE_LANGUAGES] == 4000 && u.files[MESHCORE_USAGE_LANGUAGES] == 1);
    CHECK(u.bytes[MESHCORE_USAGE_SETTINGS] == 144 && u.files[MESHCORE_USAGE_SETTINGS] == 3);
    /* An early stop says so. */
    volatile bool stop = true;
    CHECK(meshcore_usage_scan(root, &u, &stop) && u.partial);

    /* Only three kinds can be cleaned from the page. */
    CHECK(meshcore_usage_cleanable(MESHCORE_USAGE_MAP_CACHE) && meshcore_usage_cleanable(MESHCORE_USAGE_LOGS) &&
          meshcore_usage_cleanable(MESHCORE_USAGE_BACKUPS));
    CHECK(!meshcore_usage_cleanable(MESHCORE_USAGE_HISTORY) && !meshcore_usage_cleanable(MESHCORE_USAGE_MAPS) &&
          !meshcore_usage_cleanable(MESHCORE_USAGE_SETTINGS) && !meshcore_usage_cleanable(MESHCORE_USAGE_LANGUAGES));
    CHECK(!meshcore_usage_clean(root, MESHCORE_USAGE_HISTORY) && exists("core5/history/k0102030405aa.bin"));
    CHECK(!meshcore_usage_clean(root, MESHCORE_USAGE_COUNT) && !meshcore_usage_clean(NULL, MESHCORE_USAGE_LOGS));
    CHECK(strcmp(meshcore_usage_name(MESHCORE_USAGE_MAP_CACHE), "Map cache") == 0 &&
          strcmp(meshcore_usage_name(MESHCORE_USAGE_COUNT), "") == 0);

    /* Map cache: every provider's tiles go, Geoapify's quota stays; the
     * permanent maps are not touched. */
    CHECK(meshcore_usage_clean(root, MESHCORE_USAGE_MAP_CACHE));
    CHECK(!exists("core5/cache/carto/dark_all") && !exists("core5/cache/osm/standard") &&
          !exists("core5/cache/geoapify/dark-matter"));
    CHECK(exists("core5/cache/geoapify/quota.txt") && exists("core5/maps/geoapify/dark-matter/9/1/1.png"));
    /* Logs: all of them. Backups: the newest stays. */
    CHECK(meshcore_usage_clean(root, MESHCORE_USAGE_LOGS) && !exists("core5/logs/core5-log-001.txt") &&
          !exists("core5/logs/core5-log-002.txt"));
    CHECK(meshcore_usage_clean(root, MESHCORE_USAGE_BACKUPS) && !exists("core5/backup/core5-sauvegarde-001.txt") &&
          !exists("core5/backup/core5-sauvegarde-002.txt") && exists("core5/backup/core5-sauvegarde-003.txt"));
    CHECK(meshcore_usage_clean(root, MESHCORE_USAGE_BACKUPS) && exists("core5/backup/core5-sauvegarde-003.txt"));
    CHECK(exists("autre/photo.jpg") && exists("core5/history/k0102030405aa.bin") && exists("core5/lang/fr.lang"));

    /* A link to a folder outside is counted as a link, never walked or cleaned through. */
    char target[512], link[512];
    snprintf(target, sizeof(target), "%s/autre", root);
    snprintf(link, sizeof(link), "%s/core5/logs/elsewhere", root);
    CHECK(symlink(target, link) == 0);
    CHECK(meshcore_usage_scan(root, &u, NULL) && u.files[MESHCORE_USAGE_LOGS] == 1 &&
          u.bytes[MESHCORE_USAGE_LOGS] < 4000);
    CHECK(exists("autre/photo.jpg"));
    CHECK(unlink(link) == 0);

    /* In a thread: one job at a time; a clean-up then a scan. */
    meshcore_usage_job_t job;
    CHECK(meshcore_usage_job_init(&job));
    CHECK(meshcore_usage_job_result(&job).state == MESHCORE_USAGE_IDLE);
    CHECK(!meshcore_usage_job_start(&job, root, true, MESHCORE_USAGE_HISTORY)); /* not cleanable */
    CHECK(meshcore_usage_job_start(&job, root, false, MESHCORE_USAGE_COUNT));
    meshcore_usage_result_t r = wait_done(&job);
    CHECK(r.scan_ok && !r.cleaned && r.usage.files[MESHCORE_USAGE_HISTORY] == 2 &&
          r.usage.files[MESHCORE_USAGE_MAP_CACHE] == 1); /* the quota file */
    put("core5/logs/core5-log-003.txt", 10);
    CHECK(meshcore_usage_job_start(&job, root, true, MESHCORE_USAGE_LOGS));
    r = wait_done(&job);
    CHECK(r.cleaned && r.kind == MESHCORE_USAGE_LOGS && r.clean_ok && r.usage.files[MESHCORE_USAGE_LOGS] == 0);
    CHECK(meshcore_usage_job_result(&job).state == MESHCORE_USAGE_DONE); /* stays until the next start */
    CHECK(meshcore_usage_job_start(&job, root, false, MESHCORE_USAGE_COUNT));
    meshcore_usage_job_deinit(&job); /* may stop it early: waits for it either way */
    CHECK(!meshcore_usage_job_start(&job, root, false, MESHCORE_USAGE_COUNT));

    CHECK(meshcore_storage_remove_tree(root));
    return 0;
}
