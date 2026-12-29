#ifndef MESHCORE_LOG_EXPORT_H
#define MESHCORE_LOG_EXPORT_H
/* The logs written in core5/logs, sent over the USB serial link (0.9.22,
 * Options › Diagnostic › SEND OVER USB), for tools/core5_log.py --sd: the
 * microSD stays in the Tab5. No LVGL.
 *
 * Each file goes to the output as text lines:
 *   CORE5-FILE-BEGIN <name> <bytes>
 *   CORE5-FILE|<line>          a text log (.txt, .log), cleaned again by
 *                              meshcore_logbook_clean
 *   CORE5-FILE64|<base64>      any other file (0.9.24: qr_vue.bmp), as it
 *                              is, 57 bytes a line; at most
 *                              MESHCORE_LOG_EXPORT_MAX_BINARY bytes
 *   CORE5-FILE-END <name>
 * then CORE5-FILES-DONE <count>. Only the plain files of core5/logs, at
 * most MESHCORE_LOG_EXPORT_MAX_FILES, oldest name first; never another
 * folder. One line is printed at a time, so other log lines may come in
 * between: the tool keeps only the prefixed ones.
 *
 * 0.9.51: the backups of core5/backup go the same way (a Tab5 without a
 * microSD keeps a copy on the computer), always in base64, byte for byte,
 * so that the computer's copy restores exactly.
 *
 * A UART console at 115200 baud prints about 11 KB per second: the export
 * runs in a thread of its own and the page polls it. */
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>

#define MESHCORE_LOG_EXPORT_MAX_FILES 64U
#define MESHCORE_LOG_EXPORT_PREFIX "CORE5-FILE|"
#define MESHCORE_LOG_EXPORT_PREFIX64 "CORE5-FILE64|"
#define MESHCORE_LOG_EXPORT_MAX_BINARY (2L * 1024L * 1024L)

/* What an export sent: names and sizes, to erase exactly those files once
 * the computer has them (0.9.24, ERASE THE SENT LOGS). */
typedef struct {
    unsigned int count;
    char names[MESHCORE_LOG_EXPORT_MAX_FILES][64];
    long sizes[MESHCORE_LOG_EXPORT_MAX_FILES];
} meshcore_log_export_sent_t;

/* The folders that can be sent. */
#define MESHCORE_LOG_EXPORT_LOGS   "logs"
#define MESHCORE_LOG_EXPORT_BACKUP "backup"

/* Sends the logs of <root>/core5/logs to out, now, in the calling thread;
 * the number of files sent, -1 when the folder cannot be read. */
int meshcore_log_export_run(const char *root, FILE *out);
/* The same for one of the folders above (0.9.51). */
int meshcore_log_export_run_folder(const char *root, const char *folder, FILE *out);
/* Removes from <root>/core5/logs the files listed in sent, each only if its
 * size is still the one sent (a file written again since stays); the number
 * removed, -1 on bad arguments. */
int meshcore_log_export_erase(const char *root, const meshcore_log_export_sent_t *sent);

typedef enum { MESHCORE_LOG_EXPORT_IDLE, MESHCORE_LOG_EXPORT_RUNNING, MESHCORE_LOG_EXPORT_DONE } meshcore_log_export_state_t;

typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    bool ready, started, running;
    char root[256];
    char folder[16]; /* MESHCORE_LOG_EXPORT_LOGS or _BACKUP (0.9.51) */
    FILE *out;
    meshcore_log_export_state_t state;
    int files;
    meshcore_log_export_sent_t sent; /* the last export, until erased */
} meshcore_log_export_t;

bool meshcore_log_export_init(meshcore_log_export_t *job);
/* False while one runs or on bad arguments. */
bool meshcore_log_export_start(meshcore_log_export_t *job, const char *root, FILE *out);
/* The same for a folder (0.9.51); the files sent can then be erased only
 * when they were logs. */
bool meshcore_log_export_start_folder(meshcore_log_export_t *job, const char *root, const char *folder, FILE *out);
/* The folder of the last export ("" before any). */
const char *meshcore_log_export_folder(const meshcore_log_export_t *job);
/* The state now; files (may be NULL) once DONE: as meshcore_log_export_run. */
meshcore_log_export_state_t meshcore_log_export_state(meshcore_log_export_t *job, int *files);
/* The files of the last export, once it is over (0 while it runs, or once
 * erased). */
unsigned int meshcore_log_export_sent_count(meshcore_log_export_t *job);
/* Erases the files of the last export (meshcore_log_export_erase), once:
 * the number removed, -1 while one runs. */
int meshcore_log_export_erase_sent(meshcore_log_export_t *job);
void meshcore_log_export_deinit(meshcore_log_export_t *job);

#endif
