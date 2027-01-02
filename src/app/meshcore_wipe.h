#ifndef MESHCORE_WIPE_H
#define MESHCORE_WIPE_H
/* Emergency wipe (0.9.21, Options › Screen and lock): what CORE5 keeps of
 * the user's traffic and secrets, removed from the microSD or the Tab5's
 * internal storage. No LVGL.
 *
 * Under <root>/core5, it removes:
 *   history/         messages, encrypted
 *   cache/           map tiles kept while browsing (where the user went)
 *   logs/  backup/   bug-report logs, settings exports (keys inside)
 *   keys.bin         map API keys, sealed
 *   wifi.bin         Wi-Fi passwords, sealed
 *   admin.bin        admin passwords of repeaters, sealed (1.2.0)
 *   config/seen_nodes.txt   nodes already announced
 *   config/nodes.txt        repeaters, rooms, sensors: positions, owners... (0.9.49)
 * and keeps the settings, the PIN, the language packs, the permanent maps
 * and the battery curve. The contacts kept by the radio are the model's
 * business (meshcore_model_request_wipe).
 *
 * Files are deleted, not overwritten: what was sealed (history, keys,
 * Wi-Fi) stays unreadable anyway without this Tab5's chip key.
 *
 * Deleting thousands of map tiles takes a while: the job runs in a thread of
 * its own (docs/CONTRAINTES_TAB5.md, rule 6) and the screen polls it. */
#include <pthread.h>
#include <stdbool.h>

#define MESHCORE_WIPE_ROOTS 2U
#define MESHCORE_WIPE_ROOT_SIZE 128U

/* Wipes <root>/core5 now, in the calling thread. True when nothing of the
 * list is left (also when there was nothing to remove). */
bool meshcore_wipe_root(const char *root);

typedef enum { MESHCORE_WIPE_IDLE, MESHCORE_WIPE_RUNNING, MESHCORE_WIPE_DONE } meshcore_wipe_state_t;

typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    bool ready, started, running;
    char roots[MESHCORE_WIPE_ROOTS][MESHCORE_WIPE_ROOT_SIZE];
    unsigned int root_count;
    meshcore_wipe_state_t state;
    bool ok;
} meshcore_wipe_job_t;

bool meshcore_wipe_job_init(meshcore_wipe_job_t *job);
/* Starts a wipe of up to MESHCORE_WIPE_ROOTS roots (NULL or "" skipped);
 * false while one runs or on bad arguments. */
bool meshcore_wipe_job_start(meshcore_wipe_job_t *job, const char *const *roots, unsigned int count);
/* The state now; ok is set once DONE. */
meshcore_wipe_state_t meshcore_wipe_job_state(meshcore_wipe_job_t *job, bool *ok);
/* Waits for a running wipe, then frees the job. */
void meshcore_wipe_job_deinit(meshcore_wipe_job_t *job);

#endif
