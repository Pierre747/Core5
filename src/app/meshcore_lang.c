#include "meshcore_lang.h"
#include "meshcore_cjk_file.h"
#include "meshcore_storage.h"
#include "meshcore_version.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Packs kept in the CORE5 repository (lang/<code>.lang). */
static const struct {
    const char *code, *name;
} known[] = {{"fr", "Français"}, {"es", "Español"}, {"de", "Deutsch"}, {"zh", "中文"}}; /* de, zh: 1.0.7 */
#define KNOWN_COUNT (sizeof(known) / sizeof(known[0]))

bool meshcore_lang_code_valid(const char *code)
{
    if (code == NULL)
        return false;
    size_t n = strlen(code);
    if (n < 2 || n >= MESHCORE_I18N_CODE_SIZE)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (!((code[i] >= 'a' && code[i] <= 'z') || (code[i] >= '0' && code[i] <= '9') || code[i] == '-'))
            return false;
    return true;
}

static bool dir_path(const char *root, char *out, size_t size)
{
    if (root == NULL || root[0] == '\0' || out == NULL)
        return false;
    int n = snprintf(out, size, "%s/core5/lang", root);
    return n > 0 && (size_t)n < size;
}

bool meshcore_lang_path(const char *root, const char *code, char *out, size_t size)
{
    if (root == NULL || root[0] == '\0' || out == NULL || size == 0 || !meshcore_lang_code_valid(code))
        return false;
    int n = snprintf(out, size, "%s/core5/lang/%s.lang", root, code);
    return n > 0 && (size_t)n < size;
}

/* The whole file in a fresh buffer ('\0' added); NULL if missing or too big. */
static char *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    char *text = NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        n = ftell(f);
    if (n > 0 && (unsigned long)n <= MESHCORE_LANG_FILE_MAX && fseek(f, 0, SEEK_SET) == 0 &&
        (text = malloc((size_t)n + 1U)) != NULL) {
        if (fread(text, 1, (size_t)n, f) == (size_t)n) {
            text[n] = '\0';
            *size = (size_t)n;
        } else {
            free(text);
            text = NULL;
        }
    }
    fclose(f);
    return text;
}

static bool used_builtin;

bool meshcore_lang_from_builtin(void) { return used_builtin; }

/* The text must be a pack of the language it is said to be. */
static bool load(const char *text, size_t size, const char *code, meshcore_i18n_stats_t *stats)
{
    char got[MESHCORE_I18N_CODE_SIZE], name[MESHCORE_I18N_NAME_SIZE];
    return text != NULL && meshcore_i18n_peek(text, size, got, name) && strcmp(got, code) == 0 &&
           meshcore_i18n_load(text, size, stats);
}

bool meshcore_lang_apply(const char *root, const char *code, meshcore_i18n_stats_t *stats)
{
    if (stats != NULL)
        memset(stats, 0, sizeof(*stats));
    used_builtin = false;
    if (code == NULL || strcmp(code, "en") == 0 || !meshcore_lang_code_valid(code)) {
        meshcore_i18n_reset();
        return code != NULL && strcmp(code, "en") == 0;
    }
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    size_t size = 0;
    char *text = meshcore_lang_path(root, code, path, sizeof(path)) ? read_file(path, &size) : NULL;
    bool card = load(text, size, code, stats);
    free(text);
    bool ok = card;
    /* 0.9.26: no pack on the card, an unreadable one, or one older than the
     * firmware's texts: the built-in pack, when there is one. */
    used_builtin = false;
    if ((!card || meshcore_i18n_version_compare(meshcore_i18n_version(), MESHCORE_CORE5_TEXTS_VERSION) < 0) &&
        meshcore_lang_builtin_has(code)) {
        text = meshcore_lang_builtin(code, &size);
        if (load(text, size, code, stats)) {
            ok = used_builtin = true;
        } else if (card) {
            /* Never expected (the tests load every built-in pack); the
             * card's older pack is still better than none. */
            free(text);
            text = read_file(path, &size);
            ok = load(text, size, code, stats);
        }
        free(text);
    }
    if (!ok)
        meshcore_i18n_reset();
    return ok;
}

static bool listed(const meshcore_lang_entry_t *list, size_t n, const char *code)
{
    for (size_t i = 0; i < n; ++i)
        if (strcmp(list[i].code, code) == 0)
            return true;
    return false;
}

static bool test_outdated;
void meshcore_lang_test_outdated(bool on) { test_outdated = on; }
bool meshcore_lang_test_outdated_on(void) { return test_outdated; }

/* The first 2 KB of a stored pack (its header), cut after its last whole
 * line; 0 when there is none. */
static size_t read_head(const char *path, char *head, size_t size)
{
    FILE *f = fopen(path, "rb");
    size_t n = f != NULL ? fread(head, 1, size - 1, f) : 0;
    if (f != NULL)
        fclose(f);
    head[n] = '\0';
    char *last = n == size - 1 ? strrchr(head, '\n') : NULL;
    if (last != NULL)
        n = (size_t)(last - head);
    return n;
}

static bool head_current(const char *head, size_t size)
{
    char version[MESHCORE_I18N_VERSION_SIZE];
    return meshcore_i18n_peek_version(head, size, version) && version[0] != '\0' &&
           meshcore_i18n_version_compare(version, MESHCORE_CORE5_TEXTS_VERSION) >= 0;
}

bool meshcore_lang_current(const char *root, const char *code)
{
    if (code == NULL || !meshcore_lang_code_valid(code))
        return false;
    if (strcmp(code, "en") == 0 || meshcore_lang_builtin_has(code))
        return true;
    char path[MESHCORE_STORAGE_PATH_SIZE + 32], head[2048];
    size_t n = meshcore_lang_path(root, code, path, sizeof(path)) ? read_head(path, head, sizeof(head)) : 0;
    return n > 0 && head_current(head, n);
}

size_t meshcore_lang_list(const char *root, meshcore_lang_entry_t *out, size_t max)
{
    if (out == NULL || max == 0)
        return 0;
    size_t n = 0;
    memset(&out[n], 0, sizeof(out[n]));
    snprintf(out[n].code, sizeof(out[n].code), "en");
    snprintf(out[n].name, sizeof(out[n].name), "English");
    out[n].current = true;
    out[n++].on_card = true; /* built in */
    char dir[MESHCORE_STORAGE_PATH_SIZE + 16];
    DIR *d = dir_path(root, dir, sizeof(dir)) ? opendir(dir) : NULL;
    struct dirent *e;
    while (d != NULL && n < max && (e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len < 7 || len - 5 >= MESHCORE_I18N_CODE_SIZE || strcmp(e->d_name + len - 5, ".lang") != 0)
            continue;
        char code[MESHCORE_I18N_CODE_SIZE];
        memcpy(code, e->d_name, len - 5);
        code[len - 5] = '\0';
        if (!meshcore_lang_code_valid(code) || strcmp(code, "en") == 0 || listed(out, n, code))
            continue;
        /* Only the header matters here: the first 2 KB hold it. */
        char path[MESHCORE_STORAGE_PATH_SIZE + 32], head[2048], got[MESHCORE_I18N_CODE_SIZE],
            name[MESHCORE_I18N_NAME_SIZE];
        if (!meshcore_lang_path(root, code, path, sizeof(path)))
            continue;
        /* A pack cut in the middle of a line: its last line is left out. */
        size_t size = read_head(path, head, sizeof(head));
        if (size == 0 || !meshcore_i18n_peek(head, size, got, name) || strcmp(got, code) != 0)
            continue;
        memset(&out[n], 0, sizeof(out[n]));
        snprintf(out[n].code, sizeof(out[n].code), "%s", code);
        snprintf(out[n].name, sizeof(out[n].name), "%s", name);
        out[n].on_card = true;
        out[n].built_in = meshcore_lang_builtin_has(code);
        out[n].current = out[n].built_in || head_current(head, size);
        for (size_t k = 0; k < KNOWN_COUNT; ++k)
            out[n].downloadable |= strcmp(known[k].code, code) == 0;
        ++n;
    }
    if (d != NULL)
        closedir(d);
    for (size_t k = 0; k < KNOWN_COUNT && n < max; ++k) {
        if (listed(out, n, known[k].code))
            continue;
        memset(&out[n], 0, sizeof(out[n]));
        snprintf(out[n].code, sizeof(out[n].code), "%s", known[k].code);
        snprintf(out[n].name, sizeof(out[n].name), "%s", known[k].name);
        out[n].built_in = out[n].current = meshcore_lang_builtin_has(known[k].code);
        out[n++].downloadable = true;
    }
    return n;
}

/* ---- Download ------------------------------------------------------------------------- */

bool meshcore_lang_download_init(meshcore_lang_download_t *d, const meshcore_http_transport_t *t,
                                 const char *repository)
{
    if (d == NULL || t == NULL || t->get == NULL || repository == NULL || strlen(repository) >= sizeof(d->repository))
        return false;
    memset(d, 0, sizeof(*d));
    d->transport = *t;
    snprintf(d->repository, sizeof(d->repository), "%s", repository);
    d->ready = pthread_mutex_init(&d->lock, NULL) == 0;
    return d->ready;
}

/* 1.0.9: the Chinese characters file: checked whole, then written. */
static void run_font(meshcore_lang_download_t *d, meshcore_lang_result_t *r)
{
    uint8_t *body = malloc(MESHCORE_CJK_FILE_MAX + 1U);
    meshcore_http_request_t rq;
    memset(&rq, 0, sizeof(rq));
    snprintf(rq.host, sizeof(rq.host), "%s", MESHCORE_LANG_HOST);
    snprintf(rq.path, sizeof(rq.path), "/%s/%s/fonts/%s", d->repository, MESHCORE_LANG_BRANCH, MESHCORE_CJK_FILE_NAME);
    rq.port = 443;
    rq.timeout_ms = 60000;
    meshcore_http_response_t rs;
    memset(&rs, 0, sizeof(rs));
    rs.body = body;
    rs.capacity = MESHCORE_CJK_FILE_MAX;
    meshcore_http_outcome_t o = body != NULL ? d->transport.get(d->transport.context, &rq, &rs, NULL, NULL)
                                             : MESHCORE_HTTP_ERR_CONNECT;
    meshcore_http_release(&d->transport);
    r->http_status = rs.status;
    char path[MESHCORE_STORAGE_PATH_SIZE + 48], dir[MESHCORE_STORAGE_PATH_SIZE + 32];
    meshcore_cjk_file_t file;
    if (o == MESHCORE_HTTP_ERR_TOO_LARGE) {
        r->state = MESHCORE_LANG_BAD_PACK;
    } else if (o != MESHCORE_HTTP_DONE || (rs.status != 200 && rs.status != 404)) {
        r->state = MESHCORE_LANG_FAILED;
    } else if (rs.status == 404) {
        r->state = MESHCORE_LANG_NOT_FOUND;
    } else if (!meshcore_cjk_file_parse(body, rs.size, &file)) {
        r->state = MESHCORE_LANG_BAD_PACK;
    } else if (!meshcore_cjk_file_dir(d->root, dir, sizeof(dir)) || !meshcore_cjk_file_path(d->root, path, sizeof(path)) ||
               !meshcore_storage_is_dir(d->root) || !meshcore_storage_make_dirs(dir) ||
               !meshcore_storage_write_atomic(path, body, rs.size)) {
        r->state = MESHCORE_LANG_NO_CARD;
    } else {
        r->state = MESHCORE_LANG_DONE;
        r->taken = file.fonts[0].count;
    }
    free(body);
}

static void *run(void *arg)
{
    meshcore_lang_download_t *d = arg;
    if (d->font) {
        meshcore_lang_result_t r;
        memset(&r, 0, sizeof(r));
        snprintf(r.code, sizeof(r.code), "%s", MESHCORE_LANG_FONT_CODE);
        run_font(d, &r);
        pthread_mutex_lock(&d->lock);
        d->result = r;
        d->running = false;
        pthread_mutex_unlock(&d->lock);
        return NULL;
    }
    meshcore_lang_result_t r;
    memset(&r, 0, sizeof(r));
    snprintf(r.code, sizeof(r.code), "%s", d->code);
    uint8_t *body = malloc(MESHCORE_LANG_FILE_MAX + 1U);
    meshcore_http_request_t rq;
    memset(&rq, 0, sizeof(rq));
    snprintf(rq.host, sizeof(rq.host), "%s", MESHCORE_LANG_HOST);
    snprintf(rq.path, sizeof(rq.path), "/%s/%s/lang/%s.lang", d->repository, MESHCORE_LANG_BRANCH, d->code);
    rq.port = 443;
    rq.timeout_ms = 20000;
    meshcore_http_response_t rs;
    memset(&rs, 0, sizeof(rs));
    rs.body = body;
    rs.capacity = MESHCORE_LANG_FILE_MAX;
    meshcore_http_outcome_t o = body != NULL ? d->transport.get(d->transport.context, &rq, &rs, NULL, NULL)
                                             : MESHCORE_HTTP_ERR_CONNECT;
    meshcore_http_release(&d->transport); /* the thread ends: its connection with it */
    r.http_status = rs.status;
    char path[MESHCORE_STORAGE_PATH_SIZE + 32], dir[MESHCORE_STORAGE_PATH_SIZE + 16];
    if (o == MESHCORE_HTTP_ERR_TOO_LARGE) {
        r.state = MESHCORE_LANG_BAD_PACK; /* a pack is far smaller: not one */
    } else if (o != MESHCORE_HTTP_DONE) {
        r.state = MESHCORE_LANG_FAILED;
    } else if (rs.status == 404) {
        r.state = MESHCORE_LANG_NOT_FOUND;
    } else if (rs.status != 200) {
        r.state = MESHCORE_LANG_FAILED;
    } else {
        char got[MESHCORE_I18N_CODE_SIZE], name[MESHCORE_I18N_NAME_SIZE];
        meshcore_i18n_stats_t st;
        body[rs.size] = '\0';
        const char *text = (const char *)body;
        if (rs.size == 0 || memchr(text, '\0', rs.size) != NULL || !meshcore_i18n_peek(text, rs.size, got, name) ||
            strcmp(got, d->code) != 0 || !meshcore_i18n_check(text, rs.size, &st) || st.taken == 0) {
            r.state = MESHCORE_LANG_BAD_PACK;
        } else if (!dir_path(d->root, dir, sizeof(dir)) || !meshcore_lang_path(d->root, d->code, path, sizeof(path)) ||
                   !meshcore_storage_is_dir(d->root) || !meshcore_storage_make_dirs(dir) ||
                   !meshcore_storage_write_atomic(path, body, rs.size)) {
            r.state = MESHCORE_LANG_NO_CARD;
        } else {
            r.state = MESHCORE_LANG_DONE;
            r.taken = st.taken;
            r.refused = st.refused;
        }
    }
    free(body);
    pthread_mutex_lock(&d->lock);
    d->result = r;
    d->running = false;
    pthread_mutex_unlock(&d->lock);
    return NULL;
}

static bool start(meshcore_lang_download_t *d, const char *root, const char *code, bool font)
{
    if (d == NULL || !d->ready || root == NULL || strlen(root) >= sizeof(d->root))
        return false;
    pthread_mutex_lock(&d->lock);
    bool busy = d->running;
    pthread_mutex_unlock(&d->lock);
    if (busy)
        return false;
    if (d->started) /* the previous download has finished: reap it */
        pthread_join(d->thread, NULL);
    d->started = false;
    snprintf(d->root, sizeof(d->root), "%s", root);
    snprintf(d->code, sizeof(d->code), "%s", code);
    d->font = font;
    pthread_mutex_lock(&d->lock);
    d->running = true;
    memset(&d->result, 0, sizeof(d->result));
    d->result.state = MESHCORE_LANG_RUNNING;
    snprintf(d->result.code, sizeof(d->result.code), "%s", code);
    pthread_mutex_unlock(&d->lock);
    if (pthread_create(&d->thread, NULL, run, d) != 0) {
        pthread_mutex_lock(&d->lock);
        d->running = false;
        d->result.state = MESHCORE_LANG_FAILED;
        pthread_mutex_unlock(&d->lock);
        return false;
    }
    d->started = true;
    return true;
}

bool meshcore_lang_download_start(meshcore_lang_download_t *d, const char *root, const char *code)
{
    if (!meshcore_lang_code_valid(code) || strcmp(code, "en") == 0)
        return false;
    return start(d, root, code, false);
}

bool meshcore_lang_download_font_start(meshcore_lang_download_t *d, const char *root)
{
    return start(d, root, MESHCORE_LANG_FONT_CODE, true);
}

meshcore_lang_result_t meshcore_lang_download_result(meshcore_lang_download_t *d)
{
    meshcore_lang_result_t r;
    memset(&r, 0, sizeof(r));
    if (d == NULL || !d->ready)
        return r;
    pthread_mutex_lock(&d->lock);
    r = d->result;
    bool done = !d->running;
    pthread_mutex_unlock(&d->lock);
    if (done && d->started) { /* finished: its stack goes now */
        pthread_join(d->thread, NULL);
        d->started = false;
    }
    return r;
}

void meshcore_lang_download_deinit(meshcore_lang_download_t *d)
{
    if (d == NULL || !d->ready)
        return;
    if (d->started)
        pthread_join(d->thread, NULL);
    d->started = false;
    pthread_mutex_destroy(&d->lock);
    d->ready = false;
}
