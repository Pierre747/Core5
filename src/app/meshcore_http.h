#ifndef MESHCORE_HTTP_H
#define MESHCORE_HTTP_H
/* HTTP pieces shared by every platform: tile URLs of the providers,
 * masking of API keys, reading a raw HTTP/1.1 response, and what an answer
 * means for a key and for the next request.
 *
 * A transport (meshcore_http_transport_t) does the network part:
 * - simulator: OpenSSL (src/platform/posix/meshcore_http_openssl.c);
 * - Tab5: esp_http_client with the certificate bundle
 *   (src/platform/esp32/meshcore_http_esp.c, to validate on the hardware);
 * - tests: fakes.
 * Transports block their (worker) thread, never the screen.
 *
 * Keys: a request holds its key in the query string (both providers ask
 * for it there). Nothing in this module or the transports logs a URL or a
 * path; use meshcore_http_redact() for any text that could show one. */
#include "meshcore_basemap.h"
#include "meshcore_keys.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_HTTP_HOST_SIZE 96
#define MESHCORE_HTTP_PATH_SIZE (160 + MESHCORE_KEY_MAX)
#define MESHCORE_HTTP_USER_AGENT "CORE5/0.2 (MeshCore Tab5; +https://github.com/Pierre747/MeshCore-T5)"

typedef struct {
    char host[MESHCORE_HTTP_HOST_SIZE];
    char path[MESHCORE_HTTP_PATH_SIZE]; /* may hold a key: wipe after use */
    uint16_t port;
    unsigned int timeout_ms;           /* whole request */
} meshcore_http_request_t;

typedef enum {
    MESHCORE_HTTP_DONE = 0,     /* a response came: see status */
    MESHCORE_HTTP_ERR_DNS,      /* name not resolved */
    MESHCORE_HTTP_ERR_CONNECT,  /* refused, unreachable */
    MESHCORE_HTTP_ERR_TLS,      /* handshake or certificate refused */
    MESHCORE_HTTP_ERR_TIMEOUT,
    MESHCORE_HTTP_ERR_PROTOCOL, /* not HTTP, truncated */
    MESHCORE_HTTP_ERR_TOO_LARGE,
    MESHCORE_HTTP_ERR_CANCELLED,
} meshcore_http_outcome_t;

typedef struct {
    meshcore_http_outcome_t outcome;
    int status;                /* HTTP status when DONE */
    uint8_t *body;             /* caller's buffer */
    size_t size, capacity;
    long max_age;              /* Cache-Control max-age in seconds, -1 if none */
    bool no_store;             /* Cache-Control no-store */
    unsigned int retry_after;  /* seconds, 0 if none */
    char content_type[48];
} meshcore_http_response_t;

/* Polled by transports while waiting; true: stop (MESHCORE_HTTP_ERR_CANCELLED). */
typedef bool (*meshcore_http_cancel_t)(void *user);

typedef struct {
    const char *name; /* "OpenSSL", "esp_http_client", "test" */
    bool real;        /* goes to the Internet */
    meshcore_http_outcome_t (*get)(void *context, const meshcore_http_request_t *request,
                                   meshcore_http_response_t *response, meshcore_http_cancel_t cancel,
                                   void *cancel_user);
    void *context;
    /* Optional: closes what get() keeps open for the calling thread (an
     * HTTP keep-alive connection). A thread that used get() calls it before
     * it ends: what a thread keeps is its own, nothing else can close it
     * (0.7.0: the Internet check, a thread a minute, lost one TLS
     * connection each time: 6 KB of internal RAM and a socket a minute). */
    void (*release)(void *context);
} meshcore_http_transport_t;

/* t->release(t->context) when the transport has one. */
static inline void meshcore_http_release(const meshcore_http_transport_t *t)
{
    if (t != NULL && t->release != NULL)
        t->release(t->context);
}

/* Tile request of an online basemap (CARTO, Geoapify); key NULL: none (a
 * CARTO probe). False for a basemap without server or a bad tile. */
bool meshcore_http_tile_request(const meshcore_basemap_t *base, const char *key, unsigned int z, uint32_t x,
                                uint32_t y, meshcore_http_request_t *request);
/* Copies text with the values of key= and apiKey= replaced by "…". */
void meshcore_http_redact(const char *text, char *out, size_t size);

/* Reads raw response bytes (status line, headers, body; chunked or not)
 * into response: body copied into response->body. MESHCORE_HTTP_DONE or
 * PROTOCOL / TOO_LARGE. */
meshcore_http_outcome_t meshcore_http_parse(const uint8_t *raw, size_t size, meshcore_http_response_t *response);

/* What an answer says. */
typedef enum {
    MESHCORE_HTTP_TILE = 0,       /* 200 with a body */
    MESHCORE_HTTP_NO_TILE,        /* 404, 204: nothing there, not an error */
    MESHCORE_HTTP_KEY_REFUSED,    /* 401: key unknown or wrong */
    MESHCORE_HTTP_KEY_RESTRICTED, /* 403: key valid but not for this use */
    MESHCORE_HTTP_QUOTA,          /* 429 */
    MESHCORE_HTTP_RETRY_LATER,    /* 5xx, 408, timeout, network, TLS */
    MESHCORE_HTTP_FAILED,         /* other 4xx, protocol: give up this tile */
} meshcore_http_verdict_t;
meshcore_http_verdict_t meshcore_http_verdict(const meshcore_http_response_t *response);
/* For a key check: the state the answer proves. */
meshcore_key_answer_t meshcore_http_key_answer(meshcore_http_verdict_t verdict);
/* "TLS : certificat refusé", "HTTP 503", ... (no URL, no key). */
void meshcore_http_describe(const meshcore_http_response_t *response, char *out, size_t size);

/* Exponential pause after failures in a row: 1, 2, 4 ... 60 s; a server's
 * Retry-After wins when longer. */
unsigned int meshcore_http_backoff(unsigned int failures, unsigned int retry_after);
#endif
