/* HTTPS transport of the Tab5 (meshcore_http.h) over esp_http_client.
 *
 * NOT BUILT NOR TESTED in this repository (no ESP-IDF target): to validate
 * on the Tab5 (docs/archive/VERIFICATION_TAB5.md).
 *
 * - Certificates checked against ESP-IDF's bundle of root CAs
 *   (esp_crt_bundle_attach, CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y), host name
 *   checked by mbedTLS; plain HTTP refused.
 * - One client per download thread, kept open from one tile to the next
 *   on the same host (HTTP keep-alive, since 0.6.9): a TLS handshake per
 *   tile cost internal RAM and time (0.6.8: "Certificate validated" for
 *   every tile, the microSD and the C6 link short of internal RAM). A
 *   request on a connection the server closed is tried once more on a new
 *   one. Deadline from the request; cancellation polled between reads.
 *   The connection belongs to its thread (__thread): a thread that ends
 *   calls release() first, or it is lost with its TLS context (0.7.0).
 * - A new connection waits while DMA RAM is really low (INTERNAL_FLOOR):
 *   the tile comes later, the microSD and the Wi-Fi link keep working.
 * - Never logs a URL: the client's own debug logs must stay at WARN or
 *   below for HTTP_CLIENT (esp_log_level_set("HTTP_CLIENT", ESP_LOG_WARN))
 *   since they can print the path, which holds the key.
 * Component: REQUIRES esp_http_client esp-tls mbedtls. */
#ifdef ESP_PLATFORM
#include "meshcore_net_esp.h"
#include "app/meshcore_http.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    meshcore_http_response_t *response;
} capture_t;

/* Headers the parser of meshcore_http.c would read. */
static esp_err_t on_event(esp_http_client_event_t *e)
{
    capture_t *c = e->user_data;
    if (e->event_id != HTTP_EVENT_ON_HEADER || c == NULL)
        return ESP_OK;
    meshcore_http_response_t *r = c->response;
    if (strcasecmp(e->header_key, "Retry-After") == 0) {
        long s = strtol(e->header_value, NULL, 10);
        r->retry_after = s > 0 && s < 86400 ? (unsigned int)s : 0;
    } else if (strcasecmp(e->header_key, "Cache-Control") == 0) {
        r->no_store = strstr(e->header_value, "no-store") != NULL;
        const char *m = strstr(e->header_value, "max-age=");
        if (m != NULL)
            r->max_age = strtol(m + 8, NULL, 10);
    } else if (strcasecmp(e->header_key, "Content-Type") == 0) {
        snprintf(r->content_type, sizeof(r->content_type), "%s", e->header_value);
    }
    return ESP_OK;
}

/* 0.6.11: small allocations fill internal RAM down to the reserve by design
 * (CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL, now 64 KB): 0.6.10 settled at 54 KB
 * free and its 56 KB floor stopped the map for good. The floor is now well
 * under the reserve: it only stops a new TLS connection when DMA buffers
 * (the C6 link, the microSD, AES) are really short. */
#define INTERNAL_FLOOR (24U * 1024U) /* free DMA-capable RAM a new connection needs */
#define INTERNAL_BLOCK (10U * 1024U) /* ... and its largest block */

/* The connection kept by this download thread, and its host. */
static __thread esp_http_client_handle_t kept;
static __thread char kept_host[MESHCORE_HTTP_HOST_SIZE];
static __thread capture_t kept_capture;

static void drop(void)
{
    if (kept != NULL) {
        esp_http_client_close(kept);
        esp_http_client_cleanup(kept);
    }
    kept = NULL;
    kept_host[0] = '\0';
}

static bool memory_for_connection(void)
{
    size_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    size_t block = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (free_internal >= INTERNAL_FLOOR && block >= INTERNAL_BLOCK)
        return true;
    static int64_t told;
    int64_t now = esp_timer_get_time();
    if (told == 0 || now - told > 30000000) {
        told = now;
        ESP_LOGW("core5_http", "DMA RAM low (%u KB free, block %u KB): tile download waits",
                 (unsigned)(free_internal / 1024U), (unsigned)(block / 1024U));
    }
    return false;
}

/* The client for this request: the kept one on the same host, or a new one. */
static esp_http_client_handle_t client_for(const meshcore_http_request_t *rq, const char *url, bool *reused)
{
    *reused = kept != NULL && strcmp(kept_host, rq->host) == 0;
    if (*reused) {
        if (esp_http_client_set_url(kept, url) == ESP_OK &&
            esp_http_client_set_timeout_ms(kept, (int)(rq->timeout_ms ? rq->timeout_ms : 15000)) == ESP_OK)
            return kept;
        drop();
        *reused = false;
    }
    drop();
    if (!memory_for_connection())
        return NULL;
    esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_GET,
        .timeout_ms = (int)(rq->timeout_ms ? rq->timeout_ms : 15000),
        .crt_bundle_attach = esp_crt_bundle_attach,
        .user_agent = MESHCORE_HTTP_USER_AGENT,
        .event_handler = on_event,
        .user_data = &kept_capture,
        .keep_alive_enable = true,
        .disable_auto_redirect = true,
        .buffer_size = 2048,
    };
    kept = esp_http_client_init(&cfg);
    if (kept != NULL)
        snprintf(kept_host, sizeof(kept_host), "%s", rq->host);
    return kept;
}

static meshcore_http_outcome_t get(void *context, const meshcore_http_request_t *rq, meshcore_http_response_t *r,
                                   meshcore_http_cancel_t cancel, void *user)
{
    (void)context;
    char url[MESHCORE_HTTP_HOST_SIZE + MESHCORE_HTTP_PATH_SIZE + 16];
    r->status = 0;
    r->size = 0;
    r->max_age = -1;
    r->no_store = false;
    r->retry_after = 0;
    r->content_type[0] = '\0';
    if (snprintf(url, sizeof(url), "https://%s:%u%s", rq->host, (unsigned int)rq->port, rq->path) >= (int)sizeof(url))
        return r->outcome = MESHCORE_HTTP_ERR_PROTOCOL;
    meshcore_http_outcome_t out = MESHCORE_HTTP_DONE;
    esp_http_client_handle_t h = NULL;
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 2; ++attempt) {
        bool reused = false;
        h = client_for(rq, url, &reused);
        if (h == NULL)
            break;
        kept_capture.response = r;
        err = esp_http_client_open(h, 0);
        if (err == ESP_OK && esp_http_client_fetch_headers(h) >= 0)
            break;
        drop(); /* a kept connection the server closed: once more on a new one */
        h = NULL;
        if (!reused)
            break;
    }
    meshcore_keys_wipe(url, sizeof(url)); /* the client copied it */
    if (h == NULL) {
        /* No finer cause from the client: DNS, TCP and TLS all land here;
         * the error name tells them apart in the logs without the URL. */
        if (err != ESP_FAIL)
            ESP_LOGW("core5_http", "open: %s", esp_err_to_name(err));
        return r->outcome = err == ESP_ERR_HTTP_CONNECT || err == ESP_FAIL ? MESHCORE_HTTP_ERR_CONNECT
                                                                           : MESHCORE_HTTP_ERR_TLS;
    }
    r->status = esp_http_client_get_status_code(h);
    for (;;) {
        if (cancel != NULL && cancel(user)) {
            out = MESHCORE_HTTP_ERR_CANCELLED;
            break;
        }
        if (r->size == r->capacity) {
            char probe;
            if (esp_http_client_read(h, &probe, 1) > 0)
                out = MESHCORE_HTTP_ERR_TOO_LARGE;
            break;
        }
        int n = esp_http_client_read(h, (char *)r->body + r->size, (int)(r->capacity - r->size));
        if (n < 0) {
            out = n == -ESP_ERR_HTTP_EAGAIN ? MESHCORE_HTTP_ERR_TIMEOUT : MESHCORE_HTTP_ERR_PROTOCOL;
            break;
        }
        if (n == 0) {
            if (!esp_http_client_is_complete_data_received(h))
                out = MESHCORE_HTTP_ERR_PROTOCOL; /* cut short */
            break;
        }
        r->size += (size_t)n;
    }
    /* Kept for the next tile only after a whole response read. */
    if (out != MESHCORE_HTTP_DONE || !esp_http_client_is_complete_data_received(h))
        drop();
    kept_capture.response = NULL;
    return r->outcome = out;
}

static void release(void *context)
{
    (void)context;
    drop(); /* this thread's connection, if any */
}

bool meshcore_http_esp_transport(meshcore_http_transport_t *t)
{
    if (t == NULL)
        return false;
    esp_log_level_set("HTTP_CLIENT", ESP_LOG_WARN); /* its debug lines can show the path */
    t->name = "esp_http_client";
    t->real = true;
    t->get = get;
    t->release = release;
    t->context = NULL;
    return true;
}
#endif /* ESP_PLATFORM */
