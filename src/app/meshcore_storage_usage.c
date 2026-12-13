#define _POSIX_C_SOURCE 200809L
#include "meshcore_storage_usage.h"
#include "meshcore_backup.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/* FAT on the Tab5 has no links (and ESP-IDF no lstat); on a computer, a
 * link is counted, never followed. */
#ifdef ESP_PLATFORM
#define entry_stat stat
#else
#define entry_stat lstat
#endif

#define PATH_SIZE (MESHCORE_USAGE_ROOT_SIZE + 192U)
#define MAX_DEPTH 8 /* core5/cache/<provider>/<style>/<z>/<x>/<y>.png is 5 below core5 */

static const struct {
    const char *folder; /* under core5 */
    const char *name;
} kinds[MESHCORE_USAGE_COUNT] = {
    {"cache", "Map cache"},  {"maps", "Permanent maps"}, {"history", "Message history"}, {"logs", "Logs"},
    {"backup", "Backups"},   {"lang", "Languages"},      {NULL, "Settings and keys"},
};

const char *meshcore_usage_name(meshcore_usage_kind_t kind)
{
    return (unsigned int)kind < MESHCORE_USAGE_COUNT ? kinds[kind].name : "";
}

bool meshcore_usage_cleanable(meshcore_usage_kind_t kind)
{
    return kind == MESHCORE_USAGE_MAP_CACHE || kind == MESHCORE_USAGE_LOGS || kind == MESHCORE_USAGE_BACKUPS;
}

static bool join(char *out, size_t size, const char *a, const char *b)
{
    int n = snprintf(out, size, "%s/%s", a, b);
    return n > 0 && (size_t)n < size;
}

static bool skip_name(const char *name) { return strcmp(name, ".") == 0 || strcmp(name, "..") == 0; }

typedef struct {
    meshcore_usage_t *out;
    uint32_t seen;
    const volatile bool *stop;
} walk_t;

static bool stopped(const walk_t *w) { return w->stop != NULL && *w->stop; }

/* Adds every file below dir to kind. */
static void walk(walk_t *w, const char *dir, meshcore_usage_kind_t kind, int depth)
{
    DIR *d = opendir(dir);
    if (d == NULL) {
        w->out->partial = true;
        return;
    }
    struct dirent *e;
    char path[PATH_SIZE];
    while ((e = readdir(d)) != NULL) {
        if (skip_name(e->d_name))
            continue;
        if (stopped(w) || w->seen >= MESHCORE_USAGE_MAX_FILES) {
            w->out->partial = true;
            break;
        }
        struct stat st;
        if (!join(path, sizeof(path), dir, e->d_name) || entry_stat(path, &st) != 0) {
            w->out->partial = true;
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            if (depth < MAX_DEPTH)
                walk(w, path, kind, depth + 1);
            else
                w->out->partial = true;
        } else {
            ++w->seen;
            w->out->bytes[kind] += (uint64_t)(st.st_size > 0 ? st.st_size : 0);
            ++w->out->files[kind];
        }
    }
    closedir(d);
}

bool meshcore_usage_scan(const char *root, meshcore_usage_t *out, const volatile bool *stop)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    char core5[PATH_SIZE];
    if (root == NULL || root[0] == '\0' || !join(core5, sizeof(core5), root, "core5") || !meshcore_storage_is_dir(core5))
        return false;
    walk_t w = {.out = out, .seen = 0, .stop = stop};
    DIR *d = opendir(core5);
    if (d == NULL) {
        out->partial = true;
        return true;
    }
    struct dirent *e;
    char path[PATH_SIZE];
    while ((e = readdir(d)) != NULL) {
        if (skip_name(e->d_name))
            continue;
        if (stopped(&w)) {
            out->partial = true;
            break;
        }
        meshcore_usage_kind_t kind = MESHCORE_USAGE_SETTINGS;
        for (unsigned int k = 0; k < MESHCORE_USAGE_COUNT; ++k)
            if (kinds[k].folder != NULL && strcmp(kinds[k].folder, e->d_name) == 0)
                kind = (meshcore_usage_kind_t)k;
        struct stat st;
        if (!join(path, sizeof(path), core5, e->d_name) || entry_stat(path, &st) != 0) {
            out->partial = true;
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            walk(&w, path, kind, 1);
        } else {
            ++w.seen;
            out->bytes[kind] += (uint64_t)(st.st_size > 0 ? st.st_size : 0);
            ++out->files[kind];
        }
    }
    closedir(d);
    return true;
}

/* Every sub-folder of dir goes; its plain files stay (a quota count). */
static bool remove_folders(const char *dir)
{
    DIR *d = opendir(dir);
    if (d == NULL)
        return !meshcore_storage_is_dir(dir); /* nothing there: nothing to do */
    bool ok = true;
    struct dirent *e;
    char path[PATH_SIZE];
    while ((e = readdir(d)) != NULL) {
        if (skip_name(e->d_name))
            continue;
        if (!join(path, sizeof(path), dir, e->d_name)) {
            ok = false;
            continue;
        }
        if (meshcore_storage_is_dir(path))
            ok = meshcore_storage_remove_tree(path) && ok;
    }
    closedir(d);
    return ok;
}

/* Every plain file of dir but keep (NULL: all). */
static bool remove_files(const char *dir, const char *keep)
{
    DIR *d = opendir(dir);
    if (d == NULL)
        return !meshcore_storage_is_dir(dir);
    bool ok = true;
    struct dirent *e;
    char path[PATH_SIZE];
    while ((e = readdir(d)) != NULL) {
        if (skip_name(e->d_name))
            continue;
        if (!join(path, sizeof(path), dir, e->d_name)) {
            ok = false;
            continue;
        }
        if ((keep == NULL || strcmp(path, keep) != 0) && meshcore_storage_is_file(path))
            ok = remove(path) == 0 && ok;
    }
    closedir(d);
    return ok;
}

bool meshcore_usage_clean(const char *root, meshcore_usage_kind_t kind)
{
    char core5[PATH_SIZE], dir[PATH_SIZE], provider[PATH_SIZE];
    if (root == NULL || root[0] == '\0' || !meshcore_usage_cleanable(kind) || !join(core5, sizeof(core5), root, "core5") ||
        !join(dir, sizeof(dir), core5, kinds[kind].folder))
        return false;
    if (kind == MESHCORE_USAGE_LOGS)
        return remove_files(dir, NULL);
    if (kind == MESHCORE_USAGE_BACKUPS) {
        char latest[PATH_SIZE];
        return meshcore_backup_latest_path(dir, latest, sizeof(latest)) ? remove_files(dir, latest) : true;
    }
    /* Map cache: <cache>/<provider>/<style>/...: the styles go, the
     * provider's own files (Geoapify's quota.txt) stay. */
    DIR *d = opendir(dir);
    if (d == NULL)
        return !meshcore_storage_is_dir(dir);
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (skip_name(e->d_name))
            continue;
        if (!join(provider, sizeof(provider), dir, e->d_name)) {
            ok = false;
            continue;
        }
        if (meshcore_storage_is_dir(provider))
            ok = remove_folders(provider) && ok;
    }
    closedir(d);
    return ok;
}

/* ---- In a thread --------------------------------------------------------------------- */

bool meshcore_usage_job_init(meshcore_usage_job_t *job)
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
    meshcore_usage_job_t *job = arg;
    meshcore_usage_result_t r;
    memset(&r, 0, sizeof(r));
    r.state = MESHCORE_USAGE_DONE;
    r.cleaned = job->clean;
    r.kind = job->kind;
    if (job->clean)
        r.clean_ok = meshcore_usage_clean(job->root, job->kind);
    r.scan_ok = meshcore_usage_scan(job->root, &r.usage, &job->stop);
    pthread_mutex_lock(&job->lock);
    job->result = r;
    job->running = false;
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

bool meshcore_usage_job_start(meshcore_usage_job_t *job, const char *root, bool clean, meshcore_usage_kind_t kind)
{
    if (job == NULL || !job->ready || root == NULL || strlen(root) >= sizeof(job->root) ||
        (clean && !meshcore_usage_cleanable(kind)))
        return false;
    pthread_mutex_lock(&job->lock);
    bool busy = job->running;
    pthread_mutex_unlock(&job->lock);
    if (busy)
        return false;
    if (job->started) /* the previous one has finished: reap it */
        pthread_join(job->thread, NULL);
    job->started = false;
    snprintf(job->root, sizeof(job->root), "%s", root);
    job->clean = clean;
    job->kind = kind;
    job->stop = false;
    pthread_mutex_lock(&job->lock);
    job->running = true;
    memset(&job->result, 0, sizeof(job->result));
    job->result.state = MESHCORE_USAGE_RUNNING;
    job->result.cleaned = clean;
    job->result.kind = kind;
    pthread_mutex_unlock(&job->lock);
    if (pthread_create(&job->thread, NULL, run, job) != 0) {
        pthread_mutex_lock(&job->lock);
        job->running = false;
        job->result.state = MESHCORE_USAGE_IDLE;
        pthread_mutex_unlock(&job->lock);
        return false;
    }
    job->started = true;
    return true;
}

meshcore_usage_result_t meshcore_usage_job_result(meshcore_usage_job_t *job)
{
    meshcore_usage_result_t r;
    memset(&r, 0, sizeof(r));
    if (job == NULL || !job->ready)
        return r;
    pthread_mutex_lock(&job->lock);
    r = job->result;
    bool done = !job->running;
    pthread_mutex_unlock(&job->lock);
    if (done && job->started) { /* finished: its stack goes now */
        pthread_join(job->thread, NULL);
        job->started = false;
    }
    return r;
}

void meshcore_usage_job_deinit(meshcore_usage_job_t *job)
{
    if (job == NULL || !job->ready)
        return;
    job->stop = true;
    if (job->started)
        pthread_join(job->thread, NULL);
    job->started = false;
    pthread_mutex_destroy(&job->lock);
    job->ready = false;
}
