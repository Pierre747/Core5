#ifndef MESHCORE_STORAGE_USAGE_H
#define MESHCORE_STORAGE_USAGE_H
/* What CORE5 keeps on the microSD (or in the Tab5 memory without one), by
 * kind (0.9.19, Options › Storage), and the clean-ups the page offers.
 *
 * Walking a card full of map tiles takes seconds: both run in a thread of
 * their own (docs/CONTRAINTES_TAB5.md, rule 6) and the page polls the result.
 * The walk stops after MESHCORE_USAGE_MAX_FILES files (result marked
 * partial) and never follows anything but plain folders. */
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_USAGE_MAX_FILES 200000U
#define MESHCORE_USAGE_ROOT_SIZE 256U

typedef enum {
    MESHCORE_USAGE_MAP_CACHE, /* core5/cache: tiles kept while browsing (emptied on demand) */
    MESHCORE_USAGE_MAPS,      /* core5/maps: permanent maps, never erased from here */
    MESHCORE_USAGE_HISTORY,   /* core5/history: messages, encrypted */
    MESHCORE_USAGE_LOGS,      /* core5/logs: written for a bug report (erased on demand) */
    MESHCORE_USAGE_BACKUPS,   /* core5/backup: settings exports (all but the latest erased on demand) */
    MESHCORE_USAGE_LANGUAGES, /* core5/lang: language packs */
    MESHCORE_USAGE_SETTINGS,  /* the rest of core5: settings, keys, Wi-Fi passwords, battery curve */
    MESHCORE_USAGE_COUNT
} meshcore_usage_kind_t;

typedef struct {
    uint64_t bytes[MESHCORE_USAGE_COUNT];
    uint32_t files[MESHCORE_USAGE_COUNT];
    bool partial; /* stopped at MESHCORE_USAGE_MAX_FILES, or a folder could not be read */
} meshcore_usage_t;

/* Walks <root>/core5 now, in the calling thread; stop (may be NULL) is
 * checked between files. False when root has no core5 folder or on bad
 * arguments (out zeroed). */
bool meshcore_usage_scan(const char *root, meshcore_usage_t *out, const volatile bool *stop);

/* Clean-ups, in the calling thread; true when nothing is left to remove.
 * MAP_CACHE: the tiles of every provider, keeping the files at the top of
 * each provider folder (the Geoapify daily quota stays counted).
 * LOGS: every file in core5/logs. BACKUPS: every backup but the newest.
 * Any other kind: refused. */
bool meshcore_usage_clean(const char *root, meshcore_usage_kind_t kind);
/* Whether the page offers a clean-up for kind. */
bool meshcore_usage_cleanable(meshcore_usage_kind_t kind);
/* English name of a kind, for the log and the page (translated there). */
const char *meshcore_usage_name(meshcore_usage_kind_t kind);

/* The same, in a thread: one job at a time. */
typedef enum {
    MESHCORE_USAGE_IDLE,
    MESHCORE_USAGE_RUNNING,
    MESHCORE_USAGE_DONE,   /* result and ok below */
} meshcore_usage_state_t;

typedef struct {
    meshcore_usage_state_t state;
    bool cleaned;         /* the job was a clean-up (then a scan) */
    meshcore_usage_kind_t kind; /* what was cleaned */
    bool clean_ok, scan_ok;
    meshcore_usage_t usage;
} meshcore_usage_result_t;

typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    bool ready, started, running;
    volatile bool stop;
    char root[MESHCORE_USAGE_ROOT_SIZE];
    bool clean;
    meshcore_usage_kind_t kind;
    meshcore_usage_result_t result;
} meshcore_usage_job_t;

bool meshcore_usage_job_init(meshcore_usage_job_t *job);
/* Starts a scan, or a clean-up of kind followed by a scan (clean true);
 * false while one runs, or on bad arguments. */
bool meshcore_usage_job_start(meshcore_usage_job_t *job, const char *root, bool clean, meshcore_usage_kind_t kind);
/* The state now; once DONE, the result stays until the next start. */
meshcore_usage_result_t meshcore_usage_job_result(meshcore_usage_job_t *job);
/* Stops a running walk early and waits for the thread. */
void meshcore_usage_job_deinit(meshcore_usage_job_t *job);

#endif
