/* Logs over USB (0.9.22): the lines framed for core5_log.py --sd, names
 * sorted, keys wiped again, nothing but plain files of core5/logs. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_log_export.h"
#include "app/meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr);                                                 \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    } while (0)

static char root[64];

static void put(const char *rel, const char *text)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    CHECK(meshcore_storage_write_atomic(path, text, strlen(text)));
}

static char *slurp(FILE *f, char *buf, size_t size)
{
    rewind(f);
    size_t n = fread(buf, 1, size - 1, f);
    buf[n] = '\0';
    return buf;
}

int main(void)
{
    snprintf(root, sizeof(root), "/tmp/core5-export-XXXXXX");
    CHECK(mkdtemp(root) != NULL);
    static char out[8192];
    FILE *f = tmpfile();
    CHECK(f != NULL);
    /* No folder: -1; bad arguments too. */
    CHECK(meshcore_log_export_run(root, f) == -1 && meshcore_log_export_run(NULL, f) == -1 && meshcore_log_export_run(root, NULL) == -1);
    put("core5/logs/core5-log-002.txt", "# CORE5 log\r\nsecond\n");
    put("core5/logs/core5-log-001.txt", "first line\nwifi password=hunter2 here\n");
    put("core5/logs/sub/core5-log-003.txt", "never sent\n");
    put("core5/history/x.bin", "never sent either\n");
    CHECK(meshcore_log_export_run(root, f) == 2);
    slurp(f, out, sizeof(out));
    const char *a = strstr(out, "CORE5-FILE-BEGIN core5-log-001.txt 38\n"), *b = strstr(out, "CORE5-FILE-BEGIN core5-log-002.txt");
    CHECK(a != NULL && b != NULL && a < b);
    CHECK(strstr(out, "CORE5-FILE|first line\n") != NULL && strstr(out, "hunter2") == NULL && strstr(out, "password=") != NULL);
    CHECK(strstr(out, "CORE5-FILE|# CORE5 log\n") != NULL && strstr(out, "CORE5-FILE-END core5-log-002.txt\n") != NULL);
    CHECK(strstr(out, "never sent") == NULL && strstr(out, "CORE5-FILES-DONE 2\n") != NULL);
    /* In a thread. */
    FILE *g = tmpfile();
    meshcore_log_export_t job;
    CHECK(meshcore_log_export_init(&job) && meshcore_log_export_state(&job, NULL) == MESHCORE_LOG_EXPORT_IDLE);
    CHECK(!meshcore_log_export_start(&job, "", g) && meshcore_log_export_start(&job, root, g));
    int files = 0;
    meshcore_log_export_state_t st = MESHCORE_LOG_EXPORT_RUNNING;
    for (int i = 0; i < 500 && st != MESHCORE_LOG_EXPORT_DONE; ++i) {
        st = meshcore_log_export_state(&job, &files);
        struct timespec t = {0, 5 * 1000 * 1000};
        nanosleep(&t, NULL);
    }
    CHECK(st == MESHCORE_LOG_EXPORT_DONE && files == 2 && strstr(slurp(g, out, sizeof(out)), "CORE5-FILES-DONE 2") != NULL);
    CHECK(meshcore_log_export_sent_count(&job) == 2);

    /* 0.9.24: a picture goes in base64, as it is (a NUL and bytes over 127). */
    {
        char path[256];
        snprintf(path, sizeof(path), "%s/core5/logs/qr_vue.bmp", root);
        const unsigned char pic[] = {'B', 'M', 0, 1, 2, 0xFF, 0xD8, 'x'};
        CHECK(meshcore_storage_write_atomic(path, pic, sizeof(pic)));
        FILE *h = tmpfile();
        CHECK(h != NULL && meshcore_log_export_run(root, h) == 3);
        slurp(h, out, sizeof(out));
        /* "BM\0\x01\x02\xFF\xD8x" in base64 */
        CHECK(strstr(out, "CORE5-FILE-BEGIN qr_vue.bmp 8\nCORE5-FILE64|Qk0AAQL/2Hg=\nCORE5-FILE-END qr_vue.bmp\n") != NULL);
        CHECK(strstr(out, "CORE5-FILE|BM") == NULL);
        fclose(h);
    }

    /* 0.9.24: ERASE THE SENT LOGS removes what was sent, once; a log written
     * again since (another size) stays, and so does one written after. */
    {
        FILE *h = tmpfile();
        CHECK(meshcore_log_export_start(&job, root, h));
        st = MESHCORE_LOG_EXPORT_RUNNING;
        for (int i = 0; i < 500 && st != MESHCORE_LOG_EXPORT_DONE; ++i) {
            st = meshcore_log_export_state(&job, &files);
            struct timespec t = {0, 5 * 1000 * 1000};
            nanosleep(&t, NULL);
        }
        CHECK(st == MESHCORE_LOG_EXPORT_DONE && files == 3 && meshcore_log_export_sent_count(&job) == 3);
        put("core5/logs/core5-log-002.txt", "# CORE5 log\r\nsecond, and more since\n");
        put("core5/logs/core5-log-004.txt", "written after the send\n");
        CHECK(meshcore_log_export_erase_sent(&job) == 2);
        CHECK(meshcore_log_export_sent_count(&job) == 0 && meshcore_log_export_erase_sent(&job) == 0);
        char path[256];
        snprintf(path, sizeof(path), "%s/core5/logs/core5-log-001.txt", root);
        CHECK(!meshcore_storage_is_file(path));
        snprintf(path, sizeof(path), "%s/core5/logs/qr_vue.bmp", root);
        CHECK(!meshcore_storage_is_file(path));
        snprintf(path, sizeof(path), "%s/core5/logs/core5-log-002.txt", root);
        CHECK(meshcore_storage_is_file(path));
        snprintf(path, sizeof(path), "%s/core5/logs/core5-log-004.txt", root);
        CHECK(meshcore_storage_is_file(path));
        snprintf(path, sizeof(path), "%s/core5/logs/sub/core5-log-003.txt", root);
        CHECK(meshcore_storage_is_file(path));
        CHECK(meshcore_log_export_erase(NULL, &job.sent) == -1 && meshcore_log_export_erase(root, NULL) == -1);
        fclose(h);
    }
    meshcore_log_export_deinit(&job);
    fclose(f);
    fclose(g);
    meshcore_storage_remove_tree(root);
    puts("Logs over USB: framing, order, keys wiped, only core5/logs, thread, pictures in base64, erase of the sent passed");
    return 0;
}
