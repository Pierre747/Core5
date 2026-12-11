#ifndef MESHCORE_UPDATE_H
#define MESHCORE_UPDATE_H
/* Is a newer CORE5 published? (0.8.1) Reads the GitHub Releases of the
 * repository (api.github.com/repos/<repo>/releases, no account, 60 checks
 * an hour per address), keeps the published ones (not drafts; pre-releases
 * only when the user wants betas) whose tag is a version "v1.2.3", and
 * compares the highest with the installed one. Nothing is downloaded or
 * installed: updates still go over USB (flash package).
 * The request runs on its own thread (the HTTP transport blocks); start,
 * then poll from the UI thread. */
#include "meshcore_http.h"
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_UPDATE_BODY_MAX (96U * 1024U) /* the first releases are enough */
#define MESHCORE_UPDATE_MAX_RELEASES 12U

typedef struct {
    int version[3];      /* major, minor, patch */
    bool prerelease, draft;
    char tag[24];        /* "v0.8.0" */
    char date[11];       /* published, "2026-12-11", "" if unknown */
} meshcore_release_t;

typedef enum {
    MESHCORE_UPDATE_NONE_YET = 0, /* not checked */
    MESHCORE_UPDATE_CHECKING,
    MESHCORE_UPDATE_UP_TO_DATE,   /* the newest published is the installed one */
    MESHCORE_UPDATE_AHEAD,        /* installed newer than anything published */
    MESHCORE_UPDATE_NEWER,        /* a newer one is published */
    MESHCORE_UPDATE_NOTHING,      /* no release published (or only betas, betas not wanted) */
    MESHCORE_UPDATE_NOT_FOUND,    /* 404: no such repository, or private */
    MESHCORE_UPDATE_LIMITED,      /* 403 / 429: GitHub's hourly limit */
    MESHCORE_UPDATE_FAILED,       /* network, TLS, server, unreadable answer */
} meshcore_update_state_t;

typedef struct {
    meshcore_update_state_t state;
    meshcore_release_t newest;    /* UP_TO_DATE, AHEAD, NEWER */
    bool betas_hidden;            /* NOTHING or older: a newer pre-release exists, betas not wanted */
    meshcore_release_t newest_beta;
    int http_status;
} meshcore_update_result_t;

/* "v0.8.0", "0.8.0", "v1.2.3-beta" (suffix ignored) → version; false otherwise. */
bool meshcore_update_parse_version(const char *text, int version[3]);
/* <0, 0, >0 as a is older, the same, newer than b. */
int meshcore_update_compare(const int a[3], const int b[3]);
/* Releases found in a GitHub answer (possibly cut short: the complete
 * entries count). Returns how many were put in out. */
size_t meshcore_update_releases(const char *json, size_t length, meshcore_release_t *out, size_t max);
/* The verdict for an installed version from an answer's body. */
void meshcore_update_decide(const char *json, size_t length, const int installed[3], bool betas,
                            meshcore_update_result_t *out);

typedef struct {
    meshcore_http_transport_t transport;
    char repository[64];
    int installed[3];
    bool betas;
    pthread_mutex_t lock;
    pthread_t thread;
    bool started, running;
    meshcore_update_result_t result;
} meshcore_update_check_t;

bool meshcore_update_check_init(meshcore_update_check_t *check, const meshcore_http_transport_t *transport,
                                const char *repository, const char *installed);
/* Starts a check; false while one runs or without a thread. */
bool meshcore_update_check_start(meshcore_update_check_t *check, bool betas);
/* The latest result (state CHECKING while it runs). */
meshcore_update_result_t meshcore_update_check_result(meshcore_update_check_t *check);
/* Waits for a running check. */
void meshcore_update_check_deinit(meshcore_update_check_t *check);
#endif
