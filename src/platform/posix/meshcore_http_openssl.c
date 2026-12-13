#define _POSIX_C_SOURCE 200809L
#include "meshcore_http_openssl.h"
#include "app/meshcore_tiles.h"
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define RAW_MAX (MESHCORE_TILE_FILE_MAX + 16384U) /* a tile and its headers */
#define STEP_MS 100

typedef struct {
    SSL_CTX *ctx;
} openssl_t;

static long long now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* Waits for the socket (events) until the deadline, cancel polled. */
static meshcore_http_outcome_t wait_for(int fd, short events, long long deadline, meshcore_http_cancel_t cancel,
                                        void *user)
{
    for (;;) {
        if (cancel != NULL && cancel(user))
            return MESHCORE_HTTP_ERR_CANCELLED;
        long long left = deadline - now_ms();
        if (left <= 0)
            return MESHCORE_HTTP_ERR_TIMEOUT;
        struct pollfd p = {fd, events, 0};
        int r = poll(&p, 1, left < STEP_MS ? (int)left : STEP_MS);
        if (r > 0)
            return MESHCORE_HTTP_DONE;
        if (r < 0 && errno != EINTR)
            return MESHCORE_HTTP_ERR_CONNECT;
    }
}

static meshcore_http_outcome_t connect_to(const meshcore_http_request_t *rq, long long deadline,
                                          meshcore_http_cancel_t cancel, void *user, int *out)
{
    char port[8];
    snprintf(port, sizeof(port), "%u", (unsigned int)rq->port);
    struct addrinfo hints, *list = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(rq->host, port, &hints, &list) != 0 || list == NULL)
        return MESHCORE_HTTP_ERR_DNS;
    meshcore_http_outcome_t result = MESHCORE_HTTP_ERR_CONNECT;
    for (struct addrinfo *a = list; a != NULL; a = a->ai_next) {
        int fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0)
            continue;
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
        if (connect(fd, a->ai_addr, a->ai_addrlen) != 0 && errno != EINPROGRESS) {
            close(fd);
            continue;
        }
        meshcore_http_outcome_t w = wait_for(fd, POLLOUT, deadline, cancel, user);
        int error = 0;
        socklen_t len = sizeof(error);
        if (w == MESHCORE_HTTP_DONE && getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &len) == 0 && error == 0) {
            *out = fd;
            result = MESHCORE_HTTP_DONE;
            break;
        }
        close(fd);
        if (w == MESHCORE_HTTP_ERR_CANCELLED || w == MESHCORE_HTTP_ERR_TIMEOUT) {
            result = w;
            break;
        }
    }
    freeaddrinfo(list);
    return result;
}

/* SSL_connect / read / write on a non-blocking socket. */
static meshcore_http_outcome_t ssl_step(SSL *ssl, int fd, int r, long long deadline, meshcore_http_cancel_t cancel,
                                        void *user, bool *again)
{
    int e = SSL_get_error(ssl, r);
    *again = false;
    if (e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE) {
        meshcore_http_outcome_t w = wait_for(fd, e == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT, deadline, cancel, user);
        *again = w == MESHCORE_HTTP_DONE;
        return w;
    }
    return MESHCORE_HTTP_ERR_PROTOCOL;
}

static meshcore_http_outcome_t get(void *context, const meshcore_http_request_t *rq, meshcore_http_response_t *rs,
                                   meshcore_http_cancel_t cancel, void *user)
{
    openssl_t *o = context;
    long long deadline = now_ms() + (rq->timeout_ms ? rq->timeout_ms : 15000);
    int fd = -1;
    SSL *ssl = NULL;
    uint8_t *raw = NULL;
    size_t raw_size = 0;
    char head[MESHCORE_HTTP_PATH_SIZE + 512];
    meshcore_http_outcome_t out = connect_to(rq, deadline, cancel, user, &fd);
    if (out != MESHCORE_HTTP_DONE)
        goto done;
    ssl = SSL_new(o->ctx);
    if (ssl == NULL || SSL_set_fd(ssl, fd) != 1 || SSL_set_tlsext_host_name(ssl, rq->host) != 1 ||
        SSL_set1_host(ssl, rq->host) != 1) {
        out = MESHCORE_HTTP_ERR_TLS;
        goto done;
    }
    for (;;) {
        int r = SSL_connect(ssl);
        if (r == 1)
            break;
        bool again;
        int e = SSL_get_error(ssl, r);
        if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) {
            out = MESHCORE_HTTP_ERR_TLS; /* includes a refused certificate */
            goto done;
        }
        out = ssl_step(ssl, fd, r, deadline, cancel, user, &again);
        if (!again)
            goto done;
    }
    int n = snprintf(head, sizeof(head),
                     "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: %s\r\nAccept: image/png,image/*\r\n"
                     "Connection: close\r\n\r\n",
                     rq->path, rq->host, MESHCORE_HTTP_USER_AGENT);
    if (n <= 0 || (size_t)n >= sizeof(head)) {
        out = MESHCORE_HTTP_ERR_PROTOCOL;
        goto done;
    }
    for (int sent = 0; sent < n;) {
        int r = SSL_write(ssl, head + sent, n - sent);
        if (r > 0) {
            sent += r;
            continue;
        }
        bool again;
        out = ssl_step(ssl, fd, r, deadline, cancel, user, &again);
        if (!again)
            goto done;
    }
    raw = malloc(RAW_MAX);
    if (raw == NULL) {
        out = MESHCORE_HTTP_ERR_TOO_LARGE;
        goto done;
    }
    for (;;) {
        if (raw_size == RAW_MAX) {
            out = MESHCORE_HTTP_ERR_TOO_LARGE;
            goto done;
        }
        int r = SSL_read(ssl, raw + raw_size, (int)(RAW_MAX - raw_size));
        if (r > 0) {
            raw_size += (size_t)r;
            continue;
        }
        int e = SSL_get_error(ssl, r);
        if (e == SSL_ERROR_ZERO_RETURN || (e == SSL_ERROR_SYSCALL && raw_size > 0))
            break; /* closed by the server: the whole response is here */
        bool again;
        out = ssl_step(ssl, fd, r, deadline, cancel, user, &again);
        if (!again)
            goto done;
    }
    out = meshcore_http_parse(raw, raw_size, rs);
done:
    meshcore_keys_wipe(head, sizeof(head)); /* the request line held the key */
    if (ssl != NULL) {
        SSL_shutdown(ssl);
        SSL_free(ssl);
    }
    if (fd >= 0)
        close(fd);
    if (raw != NULL) {
        meshcore_keys_wipe(raw, raw_size);
        free(raw);
    }
    ERR_clear_error(); /* OpenSSL's error queue is per thread: leave it empty */
    rs->outcome = out;
    return out;
}

bool meshcore_http_openssl_transport(meshcore_http_transport_t *t)
{
    static openssl_t o;
    if (t == NULL)
        return false;
    if (o.ctx == NULL) {
        SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
        if (ctx == NULL)
            return false;
        SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
        SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
#ifdef SSL_OP_IGNORE_UNEXPECTED_EOF
        /* Many servers close without TLS close_notify; a cut body is still
         * caught by Content-Length or the chunk framing. */
        SSL_CTX_set_options(ctx, SSL_OP_IGNORE_UNEXPECTED_EOF);
#endif
        const char *ca = getenv("MESHCORE_CA_FILE");
        int loaded = ca != NULL && ca[0] != '\0' ? SSL_CTX_load_verify_locations(ctx, ca, NULL)
                                                 : SSL_CTX_set_default_verify_paths(ctx);
        if (loaded != 1) {
            SSL_CTX_free(ctx);
            return false;
        }
        o.ctx = ctx;
    }
    t->name = "OpenSSL";
    t->real = true;
    t->get = get;
    t->context = &o;
    t->release = NULL; /* nothing kept from one request to the next */
    return true;
}
