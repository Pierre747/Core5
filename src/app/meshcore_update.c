#include "meshcore_update.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool meshcore_update_parse_version(const char *t, int v[3])
{
    if (t == NULL || v == NULL)
        return false;
    if (*t == 'v' || *t == 'V')
        ++t;
    for (int i = 0; i < 3; ++i) {
        if (*t < '0' || *t > '9')
            return false;
        long n = 0;
        for (int digits = 0; *t >= '0' && *t <= '9'; ++t)
            if (++digits > 6 || (n = n * 10 + (*t - '0')) > 999999)
                return false;
        v[i] = (int)n;
        if (i < 2 && *t++ != '.')
            return false;
    }
    return *t == '\0' || *t == '-' || *t == '+';
}

int meshcore_update_compare(const int a[3], const int b[3])
{
    for (int i = 0; i < 3; ++i)
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    return 0;
}

/* The string value after "key": at p (bounded by end), into out. */
static bool string_after(const char *p, const char *end, const char *key, char *out, size_t size)
{
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    size_t pl = strlen(pattern);
    for (; p + pl < end; ++p) {
        if (memcmp(p, pattern, pl) != 0)
            continue;
        const char *v = p + pl;
        while (v < end && (*v == ' ' || *v == '\n' || *v == '\r' || *v == '\t'))
            ++v;
        if (v >= end || *v != '"')
            return false; /* null or not a string */
        ++v;
        size_t n = 0;
        while (v < end && *v != '"' && *v != '\\') {
            if (n + 1 < size)
                out[n++] = *v;
            ++v;
        }
        out[n] = '\0';
        return v < end && *v == '"';
    }
    return false;
}

/* A boolean after "key": (true / false); -1 when not found. */
static int bool_after(const char *p, const char *end, const char *key)
{
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    size_t pl = strlen(pattern);
    for (; p + pl < end; ++p) {
        if (memcmp(p, pattern, pl) != 0)
            continue;
        const char *v = p + pl;
        while (v < end && *v == ' ')
            ++v;
        if (end - v >= 4 && memcmp(v, "true", 4) == 0)
            return 1;
        if (end - v >= 5 && memcmp(v, "false", 5) == 0)
            return 0;
        return -1;
    }
    return -1;
}

static const char *find(const char *p, const char *end, const char *needle)
{
    size_t n = strlen(needle);
    for (; p + n <= end; ++p)
        if (memcmp(p, needle, n) == 0)
            return p;
    return NULL;
}

size_t meshcore_update_releases(const char *json, size_t length, meshcore_release_t *out, size_t max)
{
    if (json == NULL || out == NULL)
        return 0;
    const char *end = json + length, *p = json;
    size_t count = 0;
    while (count < max && (p = find(p, end, "\"tag_name\":")) != NULL) {
        /* This release's fields: up to the next one (GitHub writes tag_name,
         * then draft, prerelease, published_at, then the assets and body). */
        const char *next = find(p + 11, end, "\"tag_name\":");
        const char *stop = next != NULL ? next : end;
        meshcore_release_t r;
        memset(&r, 0, sizeof(r));
        int draft = bool_after(p, stop, "draft"), pre = bool_after(p, stop, "prerelease");
        char published[32] = "";
        bool dated = string_after(p, stop, "published_at", published, sizeof(published));
        if (string_after(p, stop, "tag_name", r.tag, sizeof(r.tag)) && draft >= 0 && pre >= 0 &&
            meshcore_update_parse_version(r.tag, r.version)) {
            r.draft = draft == 1;
            r.prerelease = pre == 1;
            if (dated && strlen(published) >= 10)
                memcpy(r.date, published, 10);
            out[count++] = r;
        }
        p = stop;
    }
    return count;
}

void meshcore_update_decide(const char *json, size_t length, const int installed[3], bool betas,
                            meshcore_update_result_t *out)
{
    meshcore_release_t list[MESHCORE_UPDATE_MAX_RELEASES];
    size_t n = meshcore_update_releases(json, length, list, MESHCORE_UPDATE_MAX_RELEASES);
    const meshcore_release_t *best = NULL, *best_beta = NULL;
    for (size_t i = 0; i < n; ++i) {
        if (list[i].draft)
            continue;
        if (list[i].prerelease && (best_beta == NULL || meshcore_update_compare(list[i].version, best_beta->version) > 0))
            best_beta = &list[i];
        if ((!list[i].prerelease || betas) && (best == NULL || meshcore_update_compare(list[i].version, best->version) > 0))
            best = &list[i];
    }
    int c = best ? meshcore_update_compare(best->version, installed) : 0;
    out->state = best == NULL ? MESHCORE_UPDATE_NOTHING
                 : c > 0      ? MESHCORE_UPDATE_NEWER
                 : c == 0     ? MESHCORE_UPDATE_UP_TO_DATE
                              : MESHCORE_UPDATE_AHEAD;
    if (best != NULL)
        out->newest = *best;
    /* Betas not wanted, but a newer one is out: said, not offered. */
    if (!betas && best_beta != NULL && meshcore_update_compare(best_beta->version, installed) > 0 &&
        (best == NULL || meshcore_update_compare(best_beta->version, best->version) > 0)) {
        out->betas_hidden = true;
        out->newest_beta = *best_beta;
    }
}

bool meshcore_update_check_init(meshcore_update_check_t *c, const meshcore_http_transport_t *t, const char *repo,
                                const char *installed)
{
    if (c == NULL || t == NULL || t->get == NULL || repo == NULL || strlen(repo) >= sizeof(c->repository))
        return false;
    memset(c, 0, sizeof(*c));
    c->transport = *t;
    snprintf(c->repository, sizeof(c->repository), "%s", repo);
    if (!meshcore_update_parse_version(installed, c->installed))
        return false;
    return pthread_mutex_init(&c->lock, NULL) == 0;
}

static void *run(void *arg)
{
    meshcore_update_check_t *c = arg;
    meshcore_update_result_t r;
    memset(&r, 0, sizeof(r));
    uint8_t *body = malloc(MESHCORE_UPDATE_BODY_MAX + 1U);
    meshcore_http_request_t rq;
    memset(&rq, 0, sizeof(rq));
    snprintf(rq.host, sizeof(rq.host), "%s", "api.github.com");
    snprintf(rq.path, sizeof(rq.path), "/repos/%s/releases?per_page=%u", c->repository, MESHCORE_UPDATE_MAX_RELEASES);
    rq.port = 443;
    rq.timeout_ms = 15000;
    meshcore_http_response_t rs;
    memset(&rs, 0, sizeof(rs));
    rs.body = body;
    rs.capacity = MESHCORE_UPDATE_BODY_MAX;
    meshcore_http_outcome_t o = body ? c->transport.get(c->transport.context, &rq, &rs, NULL, NULL) : MESHCORE_HTTP_ERR_CONNECT;
    meshcore_http_release(&c->transport); /* the thread ends: its connection with it */
    r.http_status = rs.status;
    bool answered = o == MESHCORE_HTTP_DONE || o == MESHCORE_HTTP_ERR_TOO_LARGE; /* cut: the first releases suffice */
    if (!answered)
        r.state = MESHCORE_UPDATE_FAILED;
    else if (rs.status == 404)
        r.state = MESHCORE_UPDATE_NOT_FOUND;
    else if (rs.status == 403 || rs.status == 429)
        r.state = MESHCORE_UPDATE_LIMITED;
    else if (rs.status != 200)
        r.state = MESHCORE_UPDATE_FAILED;
    else {
        body[rs.size] = '\0';
        meshcore_update_decide((const char *)body, rs.size, c->installed, c->betas, &r);
        if (r.state == MESHCORE_UPDATE_NOTHING && (rs.size == 0 || body[0] != '['))
            r.state = MESHCORE_UPDATE_FAILED; /* not a list of releases */
    }
    free(body);
    pthread_mutex_lock(&c->lock);
    c->result = r;
    c->running = false;
    pthread_mutex_unlock(&c->lock);
    return NULL;
}

bool meshcore_update_check_start(meshcore_update_check_t *c, bool betas)
{
    if (c == NULL)
        return false;
    pthread_mutex_lock(&c->lock);
    bool busy = c->running;
    pthread_mutex_unlock(&c->lock);
    if (busy)
        return false;
    if (c->started) /* the previous check has finished: reap it */
        pthread_join(c->thread, NULL);
    c->started = false;
    c->betas = betas;
    pthread_mutex_lock(&c->lock);
    c->running = true;
    memset(&c->result, 0, sizeof(c->result));
    c->result.state = MESHCORE_UPDATE_CHECKING;
    pthread_mutex_unlock(&c->lock);
    if (pthread_create(&c->thread, NULL, run, c) != 0) {
        pthread_mutex_lock(&c->lock);
        c->running = false;
        c->result.state = MESHCORE_UPDATE_FAILED;
        pthread_mutex_unlock(&c->lock);
        return false;
    }
    c->started = true;
    return true;
}

meshcore_update_result_t meshcore_update_check_result(meshcore_update_check_t *c)
{
    meshcore_update_result_t r;
    memset(&r, 0, sizeof(r));
    if (c == NULL)
        return r;
    pthread_mutex_lock(&c->lock);
    r = c->result;
    bool done = !c->running;
    pthread_mutex_unlock(&c->lock);
    /* Finished: reaped now (0.8.3 log: its 24 KB stack, internal RAM on the
     * Tab5, stayed until the next RECHERCHER). Same thread as start. */
    if (done && c->started) {
        pthread_join(c->thread, NULL);
        c->started = false;
    }
    return r;
}

void meshcore_update_check_deinit(meshcore_update_check_t *c)
{
    if (c == NULL)
        return;
    if (c->started)
        pthread_join(c->thread, NULL);
    c->started = false;
    pthread_mutex_destroy(&c->lock);
}
