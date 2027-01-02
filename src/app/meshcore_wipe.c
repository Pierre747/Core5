#include "meshcore_wipe.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <string.h>

/* Relative to <root>/core5; folders go with everything inside. */
static const char *const targets[] = {"history", "cache", "logs", "backup", "keys.bin", "wifi.bin", "config/seen_nodes.txt",
                                      "config/names.txt", "config/quick_replies.txt" /* 0.9.44 */,
                                      "config/nodes.txt" /* 0.9.49 */, "admin.bin" /* 1.2.0 */};

bool meshcore_wipe_root(const char *root)
{
    if (root == NULL || root[0] == '\0')
        return false;
    char path[MESHCORE_STORAGE_PATH_SIZE];
    bool ok = true;
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        if (snprintf(path, sizeof(path), "%s/core5/%s", root, targets[i]) >= (int)sizeof(path)) {
            ok = false;
            continue;
        }
        if (meshcore_storage_is_dir(path))
            ok = meshcore_storage_remove_tree(path) && ok;
        else if (meshcore_storage_is_file(path))
            ok = remove(path) == 0 && ok;
    }
    return ok;
}

/* ---- In a thread ----------------------------------------------------------------------- */

bool meshcore_wipe_job_init(meshcore_wipe_job_t *job)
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
    meshcore_wipe_job_t *job = arg;
    bool ok = true;
    for (unsigned int i = 0; i < job->root_count; ++i)
        ok = meshcore_wipe_root(job->roots[i]) && ok;
    pthread_mutex_lock(&job->lock);
    job->ok = ok;
    job->state = MESHCORE_WIPE_DONE;
    job->running = false;
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

bool meshcore_wipe_job_start(meshcore_wipe_job_t *job, const char *const *roots, unsigned int count)
{
    if (job == NULL || !job->ready || (count > 0 && roots == NULL) || count > MESHCORE_WIPE_ROOTS)
        return false;
    pthread_mutex_lock(&job->lock);
    bool busy = job->running;
    pthread_mutex_unlock(&job->lock);
    if (busy)
        return false;
    if (job->started)
        pthread_join(job->thread, NULL);
    job->started = false;
    job->root_count = 0;
    for (unsigned int i = 0; i < count; ++i) {
        if (roots[i] == NULL || roots[i][0] == '\0')
            continue;
        if (strlen(roots[i]) >= MESHCORE_WIPE_ROOT_SIZE)
            return false;
        snprintf(job->roots[job->root_count++], MESHCORE_WIPE_ROOT_SIZE, "%s", roots[i]);
    }
    pthread_mutex_lock(&job->lock);
    job->running = true;
    job->state = MESHCORE_WIPE_RUNNING;
    job->ok = false;
    pthread_mutex_unlock(&job->lock);
    if (pthread_create(&job->thread, NULL, run, job) != 0) {
        pthread_mutex_lock(&job->lock);
        job->running = false;
        job->state = MESHCORE_WIPE_IDLE;
        pthread_mutex_unlock(&job->lock);
        return false;
    }
    job->started = true;
    return true;
}

meshcore_wipe_state_t meshcore_wipe_job_state(meshcore_wipe_job_t *job, bool *ok)
{
    if (job == NULL || !job->ready)
        return MESHCORE_WIPE_IDLE;
    pthread_mutex_lock(&job->lock);
    meshcore_wipe_state_t s = job->state;
    bool result = job->ok, done = !job->running;
    pthread_mutex_unlock(&job->lock);
    if (done && job->started) {
        pthread_join(job->thread, NULL);
        job->started = false;
    }
    if (ok != NULL)
        *ok = result;
    return s;
}

void meshcore_wipe_job_deinit(meshcore_wipe_job_t *job)
{
    if (job == NULL || !job->ready)
        return;
    if (job->started)
        pthread_join(job->thread, NULL);
    job->started = false;
    pthread_mutex_destroy(&job->lock);
    job->ready = false;
}
