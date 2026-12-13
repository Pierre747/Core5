#include "meshcore_http.h"
#include "meshcore_i18n.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool format(char *out, size_t size, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(out, size, fmt, args);
    va_end(args);
    return n > 0 && (size_t)n < size;
}

bool meshcore_http_tile_request(const meshcore_basemap_t *b, const char *key, unsigned int z, uint32_t x, uint32_t y,
                                meshcore_http_request_t *r)
{
    if (b == NULL || r == NULL || !b->online || z > MESHCORE_BASEMAP_MAX_ZOOM || x >= (1UL << z) || y >= (1UL << z))
        return false;
    memset(r, 0, sizeof(*r));
    r->port = 443;
    r->timeout_ms = 15000;
    bool ok;
    if (b->provider == MESHCORE_PROVIDER_CARTO) {
        /* https://basemaps.cartocdn.com/rastertiles/<style>/{z}/{x}/{y}.png?key=KEY */
        ok = format(r->host, sizeof(r->host), "basemaps.cartocdn.com") &&
             (key != NULL ? format(r->path, sizeof(r->path), "/rastertiles/%s/%u/%lu/%lu.png?key=%s", b->style, z,
                                   (unsigned long)x, (unsigned long)y, key)
                          : format(r->path, sizeof(r->path), "/rastertiles/%s/%u/%lu/%lu.png", b->style, z,
                                   (unsigned long)x, (unsigned long)y));
    } else if (b->provider == MESHCORE_PROVIDER_OSM) {
        /* https://tile.openstreetmap.org/{z}/{x}/{y}.png: no key, HTTPS only
         * (OSMF tile policy); "sombre" and "standard" are the same tiles. */
        ok = format(r->host, sizeof(r->host), "tile.openstreetmap.org") &&
             format(r->path, sizeof(r->path), "/%u/%lu/%lu.png", z, (unsigned long)x, (unsigned long)y);
    } else if (b->provider == MESHCORE_PROVIDER_GEOAPIFY && key != NULL) {
        /* https://maps.geoapify.com/v1/tile/<style>/{z}/{x}/{y}.png?apiKey=KEY */
        ok = format(r->host, sizeof(r->host), "maps.geoapify.com") &&
             format(r->path, sizeof(r->path), "/v1/tile/%s/%u/%lu/%lu.png?apiKey=%s", b->style, z, (unsigned long)x,
                    (unsigned long)y, key);
    } else {
        ok = false;
    }
    if (!ok)
        meshcore_keys_wipe(r, sizeof(*r));
    return ok;
}

void meshcore_http_redact(const char *text, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    size_t n = 0;
    while (text != NULL && *text != '\0' && n + 4 < size) {
        bool key = strncmp(text, "key=", 4) == 0 && (n == 0 || out[n - 1] == '?' || out[n - 1] == '&');
        bool apikey = strncmp(text, "apiKey=", 7) == 0;
        if (key || apikey) {
            size_t name = key ? 4 : 7;
            memcpy(out + n, text, name);
            n += name;
            text += name;
            while (*text != '\0' && *text != '&' && *text != ' ' && *text != '"')
                ++text; /* the value is dropped */
            if (n + 4 < size) {
                memcpy(out + n, "…", 3);
                n += 3;
            }
            continue;
        }
        out[n++] = *text++;
    }
    out[n] = '\0';
}

/* ---- Response parsing ---------------------------------------------------------------- */

static bool header_is(const char *line, size_t len, const char *name, const char **value)
{
    size_t n = strlen(name);
    if (len <= n || line[n] != ':')
        return false;
    for (size_t i = 0; i < n; ++i)
        if (tolower((unsigned char)line[i]) != tolower((unsigned char)name[i]))
            return false;
    const char *v = line + n + 1;
    while (*v == ' ' || *v == '\t')
        ++v;
    *value = v;
    return true;
}

static bool append(meshcore_http_response_t *r, const uint8_t *data, size_t n)
{
    if (r->body == NULL || n > r->capacity - r->size)
        return false;
    memcpy(r->body + r->size, data, n);
    r->size += n;
    return true;
}

meshcore_http_outcome_t meshcore_http_parse(const uint8_t *raw, size_t size, meshcore_http_response_t *r)
{
    if (raw == NULL || r == NULL)
        return MESHCORE_HTTP_ERR_PROTOCOL;
    r->status = 0;
    r->size = 0;
    r->max_age = -1;
    r->no_store = false;
    r->retry_after = 0;
    r->content_type[0] = '\0';
    const char *text = (const char *)raw;
    const uint8_t *end = raw + size, *headers_end = NULL;
    for (const uint8_t *p = raw; p + 3 < end; ++p)
        if (p[0] == '\r' && p[1] == '\n' && p[2] == '\r' && p[3] == '\n') {
            headers_end = p;
            break;
        }
    int status = 0, minor = 0;
    if (headers_end == NULL || size < 12 || memcmp(raw, "HTTP/1.", 7) != 0 ||
        sscanf(text, "HTTP/1.%d %3d", &minor, &status) != 2 || status < 100 || status > 599)
        return MESHCORE_HTTP_ERR_PROTOCOL;
    r->status = status;
    long length = -1;
    bool chunked = false;
    const char *line = text;
    while ((const uint8_t *)line < headers_end) {
        const char *eol = line; /* bounded: raw is not a C string */
        while ((const uint8_t *)eol < headers_end && !(eol[0] == '\r' && eol[1] == '\n'))
            ++eol;
        size_t len = (size_t)(eol - line);
        const char *v;
        if (header_is(line, len, "Content-Length", &v)) {
            char *stop;
            length = strtol(v, &stop, 10);
            if (stop == v || length < 0)
                return MESHCORE_HTTP_ERR_PROTOCOL;
        } else if (header_is(line, len, "Transfer-Encoding", &v)) {
            chunked = strncmp(v, "chunked", 7) == 0;
        } else if (header_is(line, len, "Retry-After", &v)) {
            long s = strtol(v, NULL, 10); /* an HTTP date is ignored: the backoff applies */
            r->retry_after = s > 0 && s < 86400 ? (unsigned int)s : 0;
        } else if (header_is(line, len, "Content-Type", &v)) {
            size_t n = (size_t)(eol - v);
            if (n >= sizeof(r->content_type))
                n = sizeof(r->content_type) - 1;
            memcpy(r->content_type, v, n);
            r->content_type[n] = '\0';
        } else if (header_is(line, len, "Cache-Control", &v)) {
            for (const char *c = v; c < eol; ++c) {
                if (strncmp(c, "no-store", 8) == 0)
                    r->no_store = true;
                if (strncmp(c, "max-age=", 8) == 0)
                    r->max_age = strtol(c + 8, NULL, 10);
            }
        }
        line = eol + 2;
    }
    const uint8_t *body = headers_end + 4;
    if (!chunked) {
        size_t available = (size_t)(end - body);
        if (length >= 0 && (size_t)length > available)
            return MESHCORE_HTTP_ERR_PROTOCOL; /* cut short */
        size_t take = length >= 0 ? (size_t)length : available;
        return append(r, body, take) ? MESHCORE_HTTP_DONE : MESHCORE_HTTP_ERR_TOO_LARGE;
    }
    for (const uint8_t *p = body;;) { /* chunked */
        char hex[20];
        size_t k = 0;
        while (p < end && *p != '\r' && k + 1 < sizeof(hex))
            hex[k++] = (char)*p++;
        hex[k] = '\0';
        if (p + 1 >= end || p[0] != '\r' || p[1] != '\n')
            return MESHCORE_HTTP_ERR_PROTOCOL;
        p += 2;
        char *stop;
        unsigned long n = strtoul(hex, &stop, 16);
        if (stop == hex)
            return MESHCORE_HTTP_ERR_PROTOCOL;
        if (n == 0)
            return MESHCORE_HTTP_DONE;
        if (n > (size_t)(end - p) || (size_t)(end - p) - n < 2)
            return MESHCORE_HTTP_ERR_PROTOCOL;
        if (!append(r, p, n))
            return MESHCORE_HTTP_ERR_TOO_LARGE;
        p += n;
        if (p[0] != '\r' || p[1] != '\n')
            return MESHCORE_HTTP_ERR_PROTOCOL;
        p += 2;
    }
}

meshcore_http_verdict_t meshcore_http_verdict(const meshcore_http_response_t *r)
{
    if (r == NULL)
        return MESHCORE_HTTP_FAILED;
    switch (r->outcome) {
    case MESHCORE_HTTP_DONE:
        break;
    case MESHCORE_HTTP_ERR_PROTOCOL:
    case MESHCORE_HTTP_ERR_TOO_LARGE:
    case MESHCORE_HTTP_ERR_CANCELLED:
        return MESHCORE_HTTP_FAILED;
    default:
        return MESHCORE_HTTP_RETRY_LATER; /* DNS, connect, TLS, timeout */
    }
    if (r->status == 200)
        return r->size > 0 ? MESHCORE_HTTP_TILE : MESHCORE_HTTP_FAILED;
    if (r->status == 204 || r->status == 404)
        return MESHCORE_HTTP_NO_TILE;
    if (r->status == 401)
        return MESHCORE_HTTP_KEY_REFUSED;
    if (r->status == 403)
        return MESHCORE_HTTP_KEY_RESTRICTED;
    if (r->status == 429)
        return MESHCORE_HTTP_QUOTA;
    if (r->status == 408 || r->status >= 500)
        return MESHCORE_HTTP_RETRY_LATER;
    return MESHCORE_HTTP_FAILED;
}

meshcore_key_answer_t meshcore_http_key_answer(meshcore_http_verdict_t v)
{
    switch (v) {
    case MESHCORE_HTTP_TILE:
    case MESHCORE_HTTP_NO_TILE:
        return MESHCORE_KEY_ANSWER_ACCEPTED;
    case MESHCORE_HTTP_KEY_REFUSED:
        return MESHCORE_KEY_ANSWER_REFUSED;
    case MESHCORE_HTTP_KEY_RESTRICTED:
        return MESHCORE_KEY_ANSWER_RESTRICTED;
    case MESHCORE_HTTP_QUOTA:
        return MESHCORE_KEY_ANSWER_QUOTA;
    default:
        return MESHCORE_KEY_ANSWER_UNAVAILABLE;
    }
}

void meshcore_http_describe(const meshcore_http_response_t *r, char *out, size_t size)
{
    static const char *const texts[] = {"", N_("Server not found (DNS)"), N_("Connection refused or impossible"),
                                        N_("TLS: certificate or encryption refused"), N_("Timed out"),
                                        N_("Unreadable answer"), N_("Answer too large"), N_("Canceled")};
    if (out == NULL || size == 0)
        return;
    if (r == NULL)
        snprintf(out, size, "—");
    else if (r->outcome != MESHCORE_HTTP_DONE && (unsigned int)r->outcome < sizeof(texts) / sizeof(texts[0]))
        snprintf(out, size, "%s", _(texts[r->outcome]));
    else
        snprintf(out, size, "HTTP %d", r->status);
}

unsigned int meshcore_http_backoff(unsigned int failures, unsigned int retry_after)
{
    unsigned int pause = failures == 0 ? 0 : failures >= 7 ? 60 : 1U << (failures - 1);
    if (pause > 60)
        pause = 60;
    if (retry_after > pause)
        pause = retry_after > 3600 ? 3600 : retry_after;
    return pause;
}
