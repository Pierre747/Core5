#include "meshcore_log_export.h"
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

static void send_file(const char *path, const char *name, FILE *out)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return;
    long size = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        size = ftell(f);
    rewind(f);
    fprintf(out, "CORE5-FILE-BEGIN %s %ld\n", name, size);
    char raw[LINE_SIZE], clean[LINE_SIZE], line[LINE_SIZE + 16];
    while (fgets(raw, sizeof(raw), f) != NULL) {
        size_t n = strlen(raw);
        while (n > 0 && (raw[n - 1] == '\n' || raw[n - 1] == '\r'))
            raw[--n] = '\0';
        meshcore_logbook_clean(raw, clean, sizeof(clean));
        snprintf(line, sizeof(line), MESHCORE_LOG_EXPORT_PREFIX "%s\n", clean);
        fputs(line, out); /* one call a line: not cut by another task's line */
    }
    fclose(f);
    fprintf(out, "CORE5-FILE-END %s\n", name);
    fflush(out);
}

int meshcore_log_export_run(const char *root, FILE *out)
{
    if (root == NULL || root[0] == '\0' || out == NULL)
        return -1;
    char dir[MESHCORE_STORAGE_PATH_SIZE], path[MESHCORE_STORAGE_PATH_SIZE + 72];
    if (snprintf(dir, sizeof(dir), "%s/core5/logs", root) >= (int)sizeof(dir))
        return -1;
    DIR *d = opendir(dir);
    if (d == NULL)
        return -1;
    static char names[MESHCORE_LOG_EXPORT_MAX_FILES][64]; /* one export at a time (the job) */
    size_t count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && count < MESHCORE_LOG_EXPORT_MAX_FILES) {
        if (!name_ok(e->d_name))
            continue;
        if (snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path) || !meshcore_storage_is_file(path))
            continue;
        snprintf(names[count++], sizeof(names[0]), "%s", e->d_name);
    }
    closedir(d);
    qsort(names, count, sizeof(names[0]), by_name);
    for (size_t i = 0; i < count; ++i) {
        if (snprintf(path, sizeof(path), "%s/%s", dir, names[i]) >= (int)sizeof(path))
            continue; /* cannot happen: names are short, checked by name_ok() */
        send_file(path, names[i], out);
    }
    fprintf(out, "CORE5-FILES-DONE %u\n", (unsigned int)count);
    fflush(out);
    return (int)count;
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
    int n = meshcore_log_export_run(job->root, job->out);
    pthread_mutex_lock(&job->lock);
    job->files = n;
    job->state = MESHCORE_LOG_EXPORT_DONE;
    job->running = false;
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

bool meshcore_log_export_start(meshcore_log_export_t *job, const char *root, FILE *out)
{
    if (job == NULL || !job->ready || root == NULL || root[0] == '\0' || out == NULL || strlen(root) >= sizeof(job->root))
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
    job->out = out;
    pthread_mutex_lock(&job->lock);
    job->running = true;
    job->state = MESHCORE_LOG_EXPORT_RUNNING;
    job->files = 0;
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
