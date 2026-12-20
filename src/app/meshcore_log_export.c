#include "meshcore_log_export.h"
#include "meshcore_attr.h"
#include "meshcore_logbook.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>

#define LINE_SIZE 512U

static int by_name(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* Names: printable ASCII, no spaces, no path. */
static bool name_ok(const char *n)
{
    if (n[0] == '\0' || n[0] == '.' || strlen(n) >= 64)
        return false;
    for (const char *c = n; *c; ++c)
        if (*c <= ' ' || *c > '~' || *c == '/' || *c == '\\')
            return false;
    return true;
}

/* Text logs (.txt, .log) go line by line, cleaned again; any other file
 * (the QR reader's qr_vue.bmp) in base64, as it is: a picture sent as text
 * lines came out broken (0.9.22). */
static bool is_text(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot != NULL && (strcmp(dot, ".txt") == 0 || strcmp(dot, ".log") == 0);
}

static void send_base64(FILE *f, FILE *out)
{
    static const char abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned char raw[57]; /* 76 characters a line */
    char line[sizeof(MESHCORE_LOG_EXPORT_PREFIX64) + 80];
    size_t n;
    while ((n = fread(raw, 1, sizeof(raw), f)) > 0) {
        size_t o = snprintf(line, sizeof(line), "%s", MESHCORE_LOG_EXPORT_PREFIX64);
        for (size_t i = 0; i < n; i += 3) {
            unsigned int v = (unsigned int)raw[i] << 16;
            if (i + 1 < n)
                v |= (unsigned int)raw[i + 1] << 8;
            if (i + 2 < n)
                v |= raw[i + 2];
            line[o++] = abc[(v >> 18) & 63U];
            line[o++] = abc[(v >> 12) & 63U];
            line[o++] = i + 1 < n ? abc[(v >> 6) & 63U] : '=';
            line[o++] = i + 2 < n ? abc[v & 63U] : '=';
        }
        line[o++] = '\n';
        line[o] = '\0';
        fputs(line, out); /* one call a line: not cut by another task's line */
    }
}

/* The size sent, -1 when the file was not sent. */
static long send_file(const char *path, const char *name, bool exact, FILE *out)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return -1;
    long size = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        size = ftell(f);
    rewind(f);
    bool text = !exact && is_text(name);
    if (size < 0 || (!text && size > MESHCORE_LOG_EXPORT_MAX_BINARY)) {
        fclose(f);
        return -1;
    }
    fprintf(out, "CORE5-FILE-BEGIN %s %ld\n", name, size);
    if (text) {
        char raw[LINE_SIZE], clean[LINE_SIZE], line[LINE_SIZE + 16];
        while (fgets(raw, sizeof(raw), f) != NULL) {
            size_t n = strlen(raw);
            while (n > 0 && (raw[n - 1] == '\n' || raw[n - 1] == '\r'))
                raw[--n] = '\0';
            meshcore_logbook_clean(raw, clean, sizeof(clean));
            snprintf(line, sizeof(line), MESHCORE_LOG_EXPORT_PREFIX "%s\n", clean);
            fputs(line, out);
        }
    } else {
        send_base64(f, out);
    }
    fclose(f);
    fprintf(out, "CORE5-FILE-END %s\n", name);
    fflush(out);
    return size;
}

static bool folder_ok(const char *folder)
{
    return folder != NULL &&
           (strcmp(folder, MESHCORE_LOG_EXPORT_LOGS) == 0 || strcmp(folder, MESHCORE_LOG_EXPORT_BACKUP) == 0);
}

static int export_folder(const char *root, const char *folder, FILE *out, meshcore_log_export_sent_t *sent)
{
    if (sent != NULL)
        sent->count = 0;
    if (root == NULL || root[0] == '\0' || out == NULL || !folder_ok(folder))
        return -1;
    bool exact = strcmp(folder, MESHCORE_LOG_EXPORT_BACKUP) == 0;
    char dir[MESHCORE_STORAGE_PATH_SIZE], path[MESHCORE_STORAGE_PATH_SIZE + 72];
    if (snprintf(dir, sizeof(dir), "%s/core5/%s", root, folder) >= (int)sizeof(dir))
        return -1;
    DIR *d = opendir(dir);
    if (d == NULL)
        return -1;
    static char names[MESHCORE_LOG_EXPORT_MAX_FILES][64] MESHCORE_PSRAM_BSS; /* one export at a time (the job) */
    size_t count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && count < MESHCORE_LOG_EXPORT_MAX_FILES) {
        if (!name_ok(e->d_name))
            continue;
        if (snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path) || !meshcore_storage_is_file(path))
            continue;
        snprintf(names[count++], sizeof(names[0]), "%.63s", e->d_name); /* name_ok: shorter than 64 */
    }
    closedir(d);
    qsort(names, count, sizeof(names[0]), by_name);
    unsigned int done = 0;
    for (size_t i = 0; i < count; ++i) {
        if (snprintf(path, sizeof(path), "%s/%s", dir, names[i]) >= (int)sizeof(path))
            continue; /* cannot happen: names are short, checked by name_ok() */
        long size = send_file(path, names[i], exact, out);
        if (size < 0)
            continue;
        if (sent != NULL) {
            snprintf(sent->names[sent->count], sizeof(sent->names[0]), "%.63s", names[i]);
            sent->sizes[sent->count++] = size;
        }
        ++done;
    }
    fprintf(out, "CORE5-FILES-DONE %u\n", done);
    fflush(out);
    return (int)done;
}

int meshcore_log_export_run(const char *root, FILE *out)
{
    return export_folder(root, MESHCORE_LOG_EXPORT_LOGS, out, NULL);
}

int meshcore_log_export_run_folder(const char *root, const char *folder, FILE *out)
{
    return export_folder(root, folder, out, NULL);
}

int meshcore_log_export_erase(const char *root, const meshcore_log_export_sent_t *sent)
{
    if (root == NULL || root[0] == '\0' || sent == NULL)
        return -1;
    char path[MESHCORE_STORAGE_PATH_SIZE + 96];
    int erased = 0;
    for (unsigned int i = 0; i < sent->count && i < MESHCORE_LOG_EXPORT_MAX_FILES; ++i) {
        if (!name_ok(sent->names[i]) ||
            snprintf(path, sizeof(path), "%s/core5/logs/%s", root, sent->names[i]) >= (int)sizeof(path))
            continue;
        FILE *f = fopen(path, "rb");
        if (f == NULL)
            continue;
        long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
        fclose(f);
        if (size != sent->sizes[i]) /* written again since it was sent: kept */
            continue;
        if (remove(path) == 0)
            ++erased;
    }
    return erased;
}

/* ---- In a thread ---------------------------------------------------------------------- */

bool meshcore_log_export_init(meshcore_log_export_t *job)
{
    if (job == NULL)
        return false;
    memset(job, 0, sizeof(*job));
    if (pthread_mutex_init(&job->lock, NULL) != 0)
        return false;
    job->ready = true;
    return true;
}

static void *run(void *arg)
{
    meshcore_log_export_t *job = arg;
    int n = export_folder(job->root, job->folder, job->out, &job->sent);
    pthread_mutex_lock(&job->lock);
    job->files = n;
    job->state = MESHCORE_LOG_EXPORT_DONE;
    job->running = false;
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

bool meshcore_log_export_start(meshcore_log_export_t *job, const char *root, FILE *out)
{
    return meshcore_log_export_start_folder(job, root, MESHCORE_LOG_EXPORT_LOGS, out);
}

const char *meshcore_log_export_folder(const meshcore_log_export_t *job)
{
    return job != NULL ? job->folder : "";
}

bool meshcore_log_export_start_folder(meshcore_log_export_t *job, const char *root, const char *folder, FILE *out)
{
    if (job == NULL || !job->ready || root == NULL || root[0] == '\0' || out == NULL || strlen(root) >= sizeof(job->root) ||
        !folder_ok(folder))
        return false;
    pthread_mutex_lock(&job->lock);
    bool busy = job->running;
    pthread_mutex_unlock(&job->lock);
    if (busy)
        return false;
    if (job->started)
        pthread_join(job->thread, NULL);
    job->started = false;
    snprintf(job->root, sizeof(job->root), "%s", root);
    snprintf(job->folder, sizeof(job->folder), "%s", folder);
    job->out = out;
    pthread_mutex_lock(&job->lock);
    job->running = true;
    job->state = MESHCORE_LOG_EXPORT_RUNNING;
    job->files = 0;
    job->sent.count = 0;
    pthread_mutex_unlock(&job->lock);
    if (pthread_create(&job->thread, NULL, run, job) != 0) {
        pthread_mutex_lock(&job->lock);
        job->running = false;
        job->state = MESHCORE_LOG_EXPORT_IDLE;
        pthread_mutex_unlock(&job->lock);
        return false;
    }
    job->started = true;
    return true;
}

meshcore_log_export_state_t meshcore_log_export_state(meshcore_log_export_t *job, int *files)
{
    if (job == NULL || !job->ready)
        return MESHCORE_LOG_EXPORT_IDLE;
    pthread_mutex_lock(&job->lock);
    meshcore_log_export_state_t s = job->state;
    int n = job->files;
    bool done = !job->running;
    pthread_mutex_unlock(&job->lock);
    if (done && job->started) {
        pthread_join(job->thread, NULL);
        job->started = false;
    }
    if (files != NULL)
        *files = n;
    return s;
}

int meshcore_log_export_erase_sent(meshcore_log_export_t *job)
{
    if (job == NULL || !job->ready || meshcore_log_export_state(job, NULL) == MESHCORE_LOG_EXPORT_RUNNING)
        return -1;
    if (strcmp(job->folder, MESHCORE_LOG_EXPORT_LOGS) != 0)
        return 0; /* backups are never erased this way */
    int n = meshcore_log_export_erase(job->root, &job->sent);
    job->sent.count = 0; /* once only */
    return n;
}

unsigned int meshcore_log_export_sent_count(meshcore_log_export_t *job)
{
    if (job == NULL || !job->ready || meshcore_log_export_state(job, NULL) == MESHCORE_LOG_EXPORT_RUNNING)
        return 0;
    if (strcmp(job->folder, MESHCORE_LOG_EXPORT_LOGS) != 0)
        return 0; /* only sent logs can be erased */
    return job->sent.count;
}

void meshcore_log_export_deinit(meshcore_log_export_t *job)
{
    if (job == NULL || !job->ready)
        return;
    if (job->started)
        pthread_join(job->thread, NULL);
    job->started = false;
    pthread_mutex_destroy(&job->lock);
    job->ready = false;
}
