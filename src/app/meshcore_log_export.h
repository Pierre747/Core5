#ifndef MESHCORE_LOG_EXPORT_H
#define MESHCORE_LOG_EXPORT_H
/* The logs written in core5/logs, sent over the USB serial link (0.9.22,
 * Options › Diagnostic › SEND OVER USB), for tools/core5_log.py --sd: the
 * microSD stays in the Tab5. No LVGL.
 *
 * Each file goes to the output as text lines:
 *   CORE5-FILE-BEGIN <name> <bytes>
 *   CORE5-FILE|<line>          (cleaned again by meshcore_logbook_clean)
 *   CORE5-FILE-END <name>
 * then CORE5-FILES-DONE <count>. Only the plain files of core5/logs, at
 * most MESHCORE_LOG_EXPORT_MAX_FILES, oldest name first; never another
 * folder. One line is printed at a time, so other log lines may come in
 * between: the tool keeps only the prefixed ones.
 *
 * A UART console at 115200 baud prints about 11 KB per second: the export
 * runs in a thread of its own and the page polls it. */
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>

#define MESHCORE_LOG_EXPORT_MAX_FILES 64U
#define MESHCORE_LOG_EXPORT_PREFIX "CORE5-FILE|"

/* Sends the logs of <root>/core5/logs to out, now, in the calling thread;
 * the number of files sent, -1 when the folder cannot be read. */
int meshcore_log_export_run(const char *root, FILE *out);

typedef enum { MESHCORE_LOG_EXPORT_IDLE, MESHCORE_LOG_EXPORT_RUNNING, MESHCORE_LOG_EXPORT_DONE } meshcore_log_export_state_t;

typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    bool ready, started, running;
    char root[256];
    FILE *out;
    meshcore_log_export_state_t state;
    int files;
} meshcore_log_export_t;

bool meshcore_log_export_init(meshcore_log_export_t *job);
/* False while one runs or on bad arguments. */
bool meshcore_log_export_start(meshcore_log_export_t *job, const char *root, FILE *out);
/* The state now; files (may be NULL) once DONE: as meshcore_log_export_run. */
meshcore_log_export_state_t meshcore_log_export_state(meshcore_log_export_t *job, int *files);
void meshcore_log_export_deinit(meshcore_log_export_t *job);

#endif
