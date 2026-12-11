#include "meshcore_net_probe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *check(void *arg)
{
    meshcore_net_probe_t *p = arg;
    static const char *const hosts[] = {"basemaps.cartocdn.com", "maps.geoapify.com"};
    meshcore_internet_t result = MESHCORE_INTERNET_NONE;
    uint8_t *body = malloc(16384);
    for (size_t i = 0; body != NULL && i < 2 && result != MESHCORE_INTERNET_OK; ++i) {
        meshcore_http_request_t rq;
        memset(&rq, 0, sizeof(rq));
        snprintf(rq.host, sizeof(rq.host), "%s", hosts[i]);
        snprintf(rq.path, sizeof(rq.path), "/");
        rq.port = 443;
        rq.timeout_ms = p->timeout_ms;
        meshcore_http_response_t r;
        memset(&r, 0, sizeof(r));
        r.body = body;
        r.capacity = 16384;
        meshcore_http_outcome_t o = p->transport.get(p->transport.context, &rq, &r, NULL, NULL);
        /* Any answer (even 403 or a body too large for this buffer) is Internet. */
        if (o == MESHCORE_HTTP_DONE || o == MESHCORE_HTTP_ERR_TOO_LARGE)
            result = MESHCORE_INTERNET_OK;
    }
    free(body);
    meshcore_http_release(&p->transport); /* the thread ends: its connection with it */
    pthread_mutex_lock(&p->lock);
    p->result = result;
    p->running = false;
    pthread_mutex_unlock(&p->lock);
    return NULL;
}

bool meshcore_net_probe_init(meshcore_net_probe_t *p, const meshcore_http_transport_t *t)
{
    if (p == NULL || t == NULL || t->get == NULL)
        return false;
    memset(p, 0, sizeof(*p));
    p->transport = *t;
    p->timeout_ms = 8000;
    return pthread_mutex_init(&p->lock, NULL) == 0;
}

static bool start(void *context)
{
    meshcore_net_probe_t *p = context;
    pthread_mutex_lock(&p->lock);
    bool busy = p->running;
    pthread_mutex_unlock(&p->lock);
    if (busy)
        return false;
    if (p->started) /* the previous check has finished: reap it */
        pthread_join(p->thread, NULL);
    p->started = false;
    pthread_mutex_lock(&p->lock);
    p->running = true;
    p->result = MESHCORE_INTERNET_CHECKING;
    pthread_mutex_unlock(&p->lock);
    if (pthread_create(&p->thread, NULL, check, p) != 0) {
        pthread_mutex_lock(&p->lock);
        p->running = false;
        p->result = MESHCORE_INTERNET_UNKNOWN;
        pthread_mutex_unlock(&p->lock);
        return false;
    }
    p->started = true;
    return true;
}

static meshcore_internet_t result(void *context)
{
    meshcore_net_probe_t *p = context;
    pthread_mutex_lock(&p->lock);
    meshcore_internet_t r = p->result;
    bool done = !p->running;
    pthread_mutex_unlock(&p->lock);
    /* Finished: reaped now, not at the next check a minute later. Until it
     * is joined, a thread keeps its stack (24 KB of internal RAM on the
     * Tab5; 0.8.3 log). Called from the thread that starts it. */
    if (done && p->started) {
        pthread_join(p->thread, NULL);
        p->started = false;
    }
    return r;
}

meshcore_wifi_probe_t meshcore_net_probe_interface(meshcore_net_probe_t *p)
{
    meshcore_wifi_probe_t i = {start, result, p};
    return i;
}

void meshcore_net_probe_deinit(meshcore_net_probe_t *p)
{
    if (p == NULL)
        return;
    if (p->started)
        pthread_join(p->thread, NULL);
    p->started = false;
    pthread_mutex_destroy(&p->lock);
}
