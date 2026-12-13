/* HTTPS transport of the simulator against a local TLS server
 * (tests/http_tls_check.py): trusted chain, chunked bodies, statuses,
 * Retry-After, deadline, cancellation, truncated answers, wrong host name
 * and untrusted certificates. */
#define _POSIX_C_SOURCE 200809L
#include "platform/posix/meshcore_http_openssl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

static uint8_t body[1 << 20];

static meshcore_http_outcome_t fetch(meshcore_http_transport_t *t, int port, const char *path, unsigned int timeout,
                                     meshcore_http_response_t *r, meshcore_http_cancel_t cancel)
{
    meshcore_http_request_t rq;
    memset(&rq, 0, sizeof(rq));
    snprintf(rq.host, sizeof(rq.host), "localhost");
    snprintf(rq.path, sizeof(rq.path), "%s", path);
    rq.port = (uint16_t)port;
    rq.timeout_ms = timeout;
    memset(r, 0, sizeof(*r));
    r->body = body;
    r->capacity = sizeof(body);
    return t->get(t->context, &rq, r, cancel, NULL);
}

static int polls;
static bool cancel_soon(void *user)
{
    (void)user;
    return ++polls > 3;
}

int main(int argc, char **argv)
{
    CHECK(argc == 4);
    bool trusted = strcmp(argv[1], "trusted") == 0;
    int port = atoi(argv[2]), wrong_host = atoi(argv[3]);
    meshcore_http_transport_t t;
    CHECK(meshcore_http_openssl_transport(&t) && t.real && strcmp(t.name, "OpenSSL") == 0);
    meshcore_http_response_t r;
    if (!trusted) { /* the system store does not know the test CA */
        CHECK(fetch(&t, port, "/ok.png?key=SECRET", 5000, &r, NULL) == MESHCORE_HTTP_ERR_TLS);
        puts("HTTPS: untrusted certificate refused");
        return EXIT_SUCCESS;
    }
    meshcore_http_outcome_t first = fetch(&t, port, "/ok.png?key=SECRET", 5000, &r, NULL);
    if (first != MESHCORE_HTTP_DONE)
        fprintf(stderr, "outcome %d status %d\n", (int)first, r.status);
    CHECK(first == MESHCORE_HTTP_DONE);
    CHECK(r.status == 200 && r.size == 4096 && body[0] == 0x89 && body[4095] == 0x5A);
    CHECK(strcmp(r.content_type, "image/png") == 0 && r.max_age == 3600);
    CHECK(fetch(&t, port, "/chunked.png", 5000, &r, NULL) == MESHCORE_HTTP_DONE && r.status == 200 && r.size == 3000);
    CHECK(fetch(&t, port, "/status/401", 5000, &r, NULL) == MESHCORE_HTTP_DONE && meshcore_http_verdict(&r) == MESHCORE_HTTP_KEY_REFUSED);
    CHECK(fetch(&t, port, "/status/403", 5000, &r, NULL) == MESHCORE_HTTP_DONE && meshcore_http_verdict(&r) == MESHCORE_HTTP_KEY_RESTRICTED);
    CHECK(fetch(&t, port, "/status/429", 5000, &r, NULL) == MESHCORE_HTTP_DONE && r.retry_after == 30);
    CHECK(fetch(&t, port, "/status/503", 5000, &r, NULL) == MESHCORE_HTTP_DONE && meshcore_http_verdict(&r) == MESHCORE_HTTP_RETRY_LATER);
    CHECK(fetch(&t, port, "/status/404", 5000, &r, NULL) == MESHCORE_HTTP_DONE && meshcore_http_verdict(&r) == MESHCORE_HTTP_NO_TILE);
    CHECK(fetch(&t, port, "/slow", 800, &r, NULL) == MESHCORE_HTTP_ERR_TIMEOUT);
    CHECK(fetch(&t, port, "/slow", 5000, &r, cancel_soon) == MESHCORE_HTTP_ERR_CANCELLED);
    CHECK(fetch(&t, port, "/truncated", 5000, &r, NULL) == MESHCORE_HTTP_ERR_PROTOCOL);
    CHECK(fetch(&t, wrong_host, "/ok.png", 5000, &r, NULL) == MESHCORE_HTTP_ERR_TLS); /* certificate for another name */
    CHECK(fetch(&t, 1, "/ok.png", 2000, &r, NULL) == MESHCORE_HTTP_ERR_CONNECT);
    meshcore_http_request_t rq;
    memset(&rq, 0, sizeof(rq));
    snprintf(rq.host, sizeof(rq.host), "no-such-host.invalid");
    rq.port = 443;
    rq.timeout_ms = 3000;
    memset(&r, 0, sizeof(r));
    r.body = body;
    r.capacity = sizeof(body);
    CHECK(t.get(t.context, &rq, &r, NULL, NULL) == MESHCORE_HTTP_ERR_DNS);
    puts("HTTPS: trusted chain, chunked, statuses, Retry-After, deadline, cancel, truncation, wrong host, DNS passed");
    return EXIT_SUCCESS;
}
