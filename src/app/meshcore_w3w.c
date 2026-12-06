#define _POSIX_C_SOURCE 200809L
#include "meshcore_w3w.h"
#include "meshcore_trace.h"
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Typed text ------------------------------------------------------------------------------ */

/* Length of the UTF-8 character at s (1..4), 0 when it is not valid UTF-8
 * (overlong, surrogate, beyond U+10FFFF) or is a control character. */
static size_t utf8_char(const unsigned char *s)
{
    unsigned char c = s[0];
    if (c < 0x80)
        return c >= 0x20 && c != 0x7F ? 1 : 0;
    size_t n = c >= 0xF0 && c <= 0xF4 ? 4 : c >= 0xE0 ? 3 : c >= 0xC2 && c <= 0xDF ? 2 : 0;
    if (n == 0 || (n == 3 && c > 0xEF))
        return 0;
    uint32_t cp = c & (n == 2 ? 0x1F : n == 3 ? 0x0F : 0x07);
    for (size_t i = 1; i < n; ++i) {
        if ((s[i] & 0xC0) != 0x80)
            return 0;
        cp = (cp << 6) | (s[i] & 0x3F);
    }
    if ((n == 3 && (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF))) || (n == 4 && (cp < 0x10000 || cp > 0x10FFFF)))
        return 0;
    if (cp >= 0x80 && cp < 0xA0) /* C1 controls */
        return 0;
    return n;
}

/* A letter of a word: ASCII letters, or any non-ASCII character except the
 * ideographic and full-width dots, which what3words also reads as dots. */
static size_t word_char(const unsigned char *s, bool *dot)
{
    *dot = false;
    if (s[0] < 0x80)
        return isalpha(s[0]) ? 1 : 0;
    size_t n = utf8_char(s);
    if (n == 3 && ((s[0] == 0xE3 && s[1] == 0x80 && s[2] == 0x82) || (s[0] == 0xEF && s[1] == 0xBD && s[2] == 0xA1) ||
                   (s[0] == 0xEF && s[1] == 0xBC && s[2] == 0x8E))) {
        *dot = true;
        return 3;
    }
    if (n == 2 && s[0] == 0xC2 && (s[1] == 0xA0 || s[1] == 0xB7)) /* no-break space, middle dot */
        return 0;
    return n;
}

static bool starts_with_ci(const char *s, const char *prefix)
{
    for (; *prefix != '\0'; ++s, ++prefix)
        if (tolower((unsigned char)*s) != *prefix)
            return false;
    return true;
}

bool meshcore_w3w_normalize(const char *text, char *out, size_t size)
{
    if (out != NULL && size > 0)
        out[0] = '\0';
    if (text == NULL || out == NULL || size < 6)
        return false;
    const char *s = text;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')
        ++s;
    static const char *const prefixes[] = {"https://", "http://"};
    for (size_t i = 0; i < 2; ++i)
        if (starts_with_ci(s, prefixes[i]))
            s += strlen(prefixes[i]);
    static const char *const hosts[] = {"www.what3words.com/", "what3words.com/", "w3w.co/", "map.what3words.com/"};
    for (size_t i = 0; i < 4; ++i)
        if (starts_with_ci(s, hosts[i])) {
            s += strlen(hosts[i]);
            break;
        }
    while (*s == '/')
        ++s;
    size_t n = 0, words = 0;
    while (*s != '\0') {
        /* A run of separators: blanks, and at most one dot. */
        size_t blanks = 0;
        bool has_dot = false, dot;
        while (*s != '\0') {
            size_t len = word_char((const unsigned char *)s, &dot);
            if (*s == '.' || dot) {
                if (has_dot)
                    goto bad;
                has_dot = true;
                s += dot ? len : 1;
            } else if (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') {
                ++s;
                ++blanks;
            } else {
                break;
            }
        }
        if (*s == '\0') { /* trailing blanks are fine, a trailing dot is not */
            if (has_dot)
                goto bad;
            break;
        }
        if (words > 0) {
            if (!has_dot && blanks == 0)
                goto bad; /* a character that is neither a letter nor a separator */
            if (n + 1 >= size)
                goto bad;
            out[n++] = '.';
        } else if (has_dot) {
            goto bad;
        }
        if (++words > 3)
            goto bad;
        size_t letters = 0;
        while (*s != '\0') {
            const unsigned char *u = (const unsigned char *)s;
            size_t len = word_char(u, &dot);
            if (len == 0 || dot)
                break;
            if (n + len >= size || ++letters > 32) /* no word is that long */
                goto bad;
            for (size_t i = 0; i < len; ++i)
                out[n++] = len == 1 ? (char)tolower(u[0]) : (char)u[i];
            s += len;
        }
        if (letters == 0)
            goto bad;
    }
    out[n] = '\0';
    if (words == 3)
        return true;
bad:
    out[0] = '\0';
    return false;
}

/* One decimal number: [+-]digits[.digits], with dec as decimal mark. */
static bool number(const char *s, size_t len, char dec, double *out)
{
    char buf[32];
    if (len == 0 || len >= sizeof(buf))
        return false;
    size_t digits = 0, marks = 0;
    for (size_t i = 0; i < len; ++i) {
        char c = s[i];
        if (c >= '0' && c <= '9')
            ++digits, buf[i] = c;
        else if ((c == '-' || c == '+') && i == 0)
            buf[i] = c;
        else if (c == dec && marks == 0)
            ++marks, buf[i] = '.';
        else
            return false;
    }
    buf[len] = '\0';
    if (digits == 0)
        return false;
    char *end = NULL;
    double v = strtod(buf, &end);
    if (end != buf + len || !isfinite(v))
        return false;
    *out = v;
    return true;
}

bool meshcore_w3w_parse_point(const char *text, meshcore_geo_point_t *out)
{
    if (text == NULL || out == NULL)
        return false;
    /* Tokens: runs of anything but blanks, commas and semicolons. */
    const char *tok[4];
    size_t len[4], count = 0;
    bool semicolon = strchr(text, ';') != NULL, comma = strchr(text, ',') != NULL;
    const char *s = text;
    while (*s != '\0') {
        while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r' || *s == ';' || (*s == ',' && !semicolon))
            ++s;
        if (*s == '\0')
            break;
        const char *start = s;
        while (*s != '\0' && *s != ' ' && *s != '\t' && *s != '\n' && *s != '\r' && *s != ';' && (*s != ',' || semicolon))
            ++s;
        if (count == 4)
            return false;
        tok[count] = start;
        len[count] = (size_t)(s - start);
        ++count;
    }
    meshcore_geo_point_t p;
    if (count == 2) { /* "48.85, 2.35", "48.85 2.35", "48,85; 2,35" */
        char dec = semicolon ? ',' : '.';
        if (!number(tok[0], len[0], dec, &p.latitude) || !number(tok[1], len[1], dec, &p.longitude))
            return false;
    } else if (count == 4 && comma && !semicolon) {
        /* "48,85 2,35" was split at the commas: rebuild it from the text. */
        const char *mid = text;
        while (*mid == ' ' || *mid == '\t')
            ++mid;
        const char *blank = strpbrk(mid, " \t");
        if (blank == NULL)
            return false;
        if (!number(mid, (size_t)(blank - mid), ',', &p.latitude))
            return false;
        while (*blank == ' ' || *blank == '\t')
            ++blank;
        size_t lb = strlen(blank);
        while (lb > 0 && (blank[lb - 1] == ' ' || blank[lb - 1] == '\t' || blank[lb - 1] == '\n' || blank[lb - 1] == '\r'))
            --lb;
        if (!number(blank, lb, ',', &p.longitude))
            return false;
    } else {
        return false;
    }
    if (!meshcore_geo_valid(p) || fabs(p.latitude) > MESHCORE_GEO_MAX_LATITUDE)
        return false;
    *out = p;
    return true;
}

/* ---- Requests -------------------------------------------------------------------------------- */

static bool format(char *out, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out, size, fmt, ap);
    va_end(ap);
    return n >= 0 && (size_t)n < size;
}

static bool key_ok(const char *key)
{
    size_t n = key != NULL ? strnlen(key, MESHCORE_KEY_MAX + 1) : 0;
    if (n == 0 || n > MESHCORE_KEY_MAX)
        return false;
    for (size_t i = 0; i < n; ++i) {
        char c = key[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
              c == '-'))
            return false;
    }
    return true;
}

static void request_base(meshcore_http_request_t *r)
{
    memset(r, 0, sizeof(*r));
    r->port = 443;
    r->timeout_ms = MESHCORE_W3W_TIMEOUT_MS;
    snprintf(r->host, sizeof(r->host), "%s", MESHCORE_W3W_HOST);
}

bool meshcore_w3w_words_request(const char *key, meshcore_geo_point_t p, meshcore_http_request_t *r)
{
    if (r == NULL)
        return false;
    if (!key_ok(key) || !meshcore_geo_valid(p)) {
        memset(r, 0, sizeof(*r));
        return false;
    }
    request_base(r);
    /* https://api.what3words.com/v3/convert-to-3wa?coordinates=LAT%2CLNG&language=fr&format=json&key=KEY */
    bool ok = format(r->path, sizeof(r->path), "/v3/convert-to-3wa?coordinates=%.6f%%2C%.6f&language=fr&format=json&key=%s",
                     p.latitude, p.longitude, key);
    if (!ok)
        meshcore_keys_wipe(r, sizeof(*r));
    return ok;
}

bool meshcore_w3w_point_request(const char *key, const char *words, meshcore_http_request_t *r)
{
    char clean[MESHCORE_W3W_WORDS_SIZE];
    if (r == NULL)
        return false;
    if (!key_ok(key) || !meshcore_w3w_normalize(words, clean, sizeof(clean))) {
        memset(r, 0, sizeof(*r));
        return false;
    }
    request_base(r);
    /* Words percent-encoded byte by byte (UTF-8), dots kept. */
    char encoded[MESHCORE_W3W_WORDS_SIZE * 3];
    size_t n = 0;
    static const char hex[] = "0123456789ABCDEF";
    for (const unsigned char *u = (const unsigned char *)clean; *u != '\0'; ++u) {
        if (isalnum(*u) || *u == '.') {
            encoded[n++] = (char)*u;
        } else {
            encoded[n++] = '%';
            encoded[n++] = hex[*u >> 4];
            encoded[n++] = hex[*u & 15];
        }
    }
    encoded[n] = '\0';
    bool ok = format(r->path, sizeof(r->path), "/v3/convert-to-coordinates?words=%s&format=json&key=%s", encoded, key);
    if (!ok)
        meshcore_keys_wipe(r, sizeof(*r));
    return ok;
}

/* ---- Answers --------------------------------------------------------------------------------- */

/* A tiny JSON reader for the few fields used: the value after "name": from
 * position at, inside [at, end). Not a validator: what it returns is
 * checked by the callers. */
static const char *json_find(const char *at, const char *end, const char *name)
{
    size_t len = strlen(name);
    for (const char *p = at; p != NULL && p + len + 2 < end; ++p) {
        p = memchr(p, '"', (size_t)(end - p));
        if (p == NULL || p + len + 2 >= end)
            return NULL;
        if (memcmp(p + 1, name, len) == 0 && p[len + 1] == '"') {
            const char *q = p + len + 2;
            while (q < end && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r'))
                ++q;
            if (q < end && *q == ':') {
                ++q;
                while (q < end && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r'))
                    ++q;
                return q;
            }
        }
    }
    return NULL;
}

static int hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static bool hex4(const char *p, const char *end, uint32_t *out)
{
    if (end - p < 4)
        return false;
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        int h = hexval(p[i]);
        if (h < 0)
            return false;
        v = (v << 4) | (uint32_t)h;
    }
    *out = v;
    return true;
}

/* A JSON string at p into out (UTF-8, escapes decoded). False when it is
 * not a string, is malformed or does not fit. */
static bool json_string(const char *p, const char *end, char *out, size_t size)
{
    if (p == NULL || p >= end || *p != '"' || size == 0)
        return false;
    size_t n = 0;
    for (++p; p < end; ++p) {
        if (*p == '"') {
            out[n] = '\0';
            return true;
        }
        uint32_t cp;
        if (*p == '\\') {
            if (++p >= end)
                return false;
            switch (*p) {
            case '"': cp = '"'; break;
            case '\\': cp = '\\'; break;
            case '/': cp = '/'; break;
            case 'b': cp = 8; break;
            case 'f': cp = 12; break;
            case 'n': cp = 10; break;
            case 'r': cp = 13; break;
            case 't': cp = 9; break;
            case 'u':
                if (!hex4(p + 1, end, &cp))
                    return false;
                p += 4;
                if (cp >= 0xD800 && cp <= 0xDBFF) { /* surrogate pair */
                    uint32_t low;
                    if (end - p < 7 || p[1] != '\\' || p[2] != 'u' || !hex4(p + 3, end, &low) || low < 0xDC00 || low > 0xDFFF)
                        return false;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    p += 6;
                } else if ((cp >= 0xDC00 && cp <= 0xDFFF) || cp == 0) {
                    return false; /* lone low surrogate; NUL would cut the text */
                }
                break;
            default:
                return false;
            }
            char enc[4];
            size_t len = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
            if (len == 1)
                enc[0] = (char)cp;
            else if (len == 2)
                enc[0] = (char)(0xC0 | (cp >> 6)), enc[1] = (char)(0x80 | (cp & 0x3F));
            else if (len == 3)
                enc[0] = (char)(0xE0 | (cp >> 12)), enc[1] = (char)(0x80 | ((cp >> 6) & 0x3F)),
                enc[2] = (char)(0x80 | (cp & 0x3F));
            else
                enc[0] = (char)(0xF0 | (cp >> 18)), enc[1] = (char)(0x80 | ((cp >> 12) & 0x3F)),
                enc[2] = (char)(0x80 | ((cp >> 6) & 0x3F)), enc[3] = (char)(0x80 | (cp & 0x3F));
            if (n + len >= size)
                return false;
            memcpy(out + n, enc, len);
            n += len;
        } else {
            if ((unsigned char)*p < 0x20)
                return false;
            if (n + 1 >= size)
                return false;
            out[n++] = *p;
        }
    }
    return false;
}

static bool json_number(const char *p, const char *end, double *out)
{
    char buf[40];
    size_t n = 0;
    while (p != NULL && p < end && n + 1 < sizeof(buf) && (isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.' ||
                                                           *p == 'e' || *p == 'E'))
        buf[n++] = *p++;
    if (n == 0)
        return false;
    buf[n] = '\0';
    char *stop = NULL;
    double v = strtod(buf, &stop);
    if (stop != buf + n || !isfinite(v))
        return false;
    *out = v;
    return true;
}

/* Text from the body shown on screen: control characters and invalid UTF-8
 * replaced by a space, cut on a character boundary, outer blanks removed. */
static void clean_text(const char *in, char *out, size_t size)
{
    size_t n = 0;
    const unsigned char *u = (const unsigned char *)in;
    while (*u != '\0') {
        size_t len = utf8_char(u);
        if (len == 0) {
            if (n + 1 >= size)
                break;
            out[n++] = ' ';
            ++u;
            continue;
        }
        if (n + len >= size)
            break;
        memcpy(out + n, u, len);
        n += len;
        u += len;
    }
    while (n > 0 && out[n - 1] == ' ')
        --n;
    out[n] = '\0';
    size_t lead = 0;
    while (out[lead] == ' ')
        ++lead;
    if (lead > 0)
        memmove(out, out + lead, n - lead + 1);
}

void meshcore_w3w_read(meshcore_http_outcome_t outcome, const meshcore_http_response_t *r, meshcore_w3w_result_t *out)
{
    if (out == NULL)
        return;
    memset(out, 0, sizeof(*out));
    out->status = MESHCORE_W3W_FAILED;
    if (outcome != MESHCORE_HTTP_DONE || r == NULL) {
        out->status = outcome == MESHCORE_HTTP_ERR_PROTOCOL || outcome == MESHCORE_HTTP_ERR_TOO_LARGE ||
                              outcome == MESHCORE_HTTP_ERR_CANCELLED
                          ? MESHCORE_W3W_FAILED
                          : MESHCORE_W3W_UNAVAILABLE;
        return;
    }
    out->http_status = r->status;
    const char *body = (const char *)r->body;
    const char *end = body != NULL ? body + (r->size < r->capacity ? r->size : r->capacity) : NULL;
    char code[48] = "";
    const char *err = body != NULL ? json_find(body, end, "error") : NULL;
    if (err != NULL) {
        const char *c = json_find(err, end, "code");
        if (c != NULL && !json_string(c, end, code, sizeof(code)))
            code[0] = '\0';
    }
    if (r->status == 200 && err == NULL && body != NULL) {
        char words[MESHCORE_W3W_WORDS_SIZE * 2], place[MESHCORE_W3W_PLACE_SIZE * 2], country[16];
        const char *w = json_find(body, end, "words");
        const char *co = json_find(body, end, "coordinates");
        double lat = NAN, lng = NAN;
        if (co != NULL && co < end && *co == '{') {
            const char *close = memchr(co, '}', (size_t)(end - co));
            if (close != NULL) {
                json_number(json_find(co, close, "lat"), close, &lat);
                json_number(json_find(co, close, "lng"), close, &lng);
            }
        }
        meshcore_geo_point_t p = {lat, lng};
        if (w == NULL || !json_string(w, end, words, sizeof(words)) ||
            !meshcore_w3w_normalize(words, out->words, sizeof(out->words)) || !meshcore_geo_valid(p)) {
            out->words[0] = '\0';
            out->status = MESHCORE_W3W_FAILED;
            return;
        }
        out->point = p;
        if (json_string(json_find(body, end, "nearestPlace"), end, place, sizeof(place)))
            clean_text(place, out->nearest, sizeof(out->nearest));
        if (json_string(json_find(body, end, "country"), end, country, sizeof(country)) && strlen(country) == 2 &&
            isalpha((unsigned char)country[0]) && isalpha((unsigned char)country[1]))
            snprintf(out->country, sizeof(out->country), "%c%c", toupper((unsigned char)country[0]),
                     toupper((unsigned char)country[1]));
        out->status = MESHCORE_W3W_OK;
        return;
    }
    if (r->status == 401 || strcmp(code, "InvalidKey") == 0 || strcmp(code, "MissingKey") == 0 ||
        strcmp(code, "SuspendedKey") == 0)
        out->status = MESHCORE_W3W_KEY_REFUSED;
    else if (r->status == 402 || r->status == 429 || strcmp(code, "QuotaExceeded") == 0)
        out->status = MESHCORE_W3W_QUOTA;
    else if (r->status == 403)
        out->status = MESHCORE_W3W_RESTRICTED;
    else if (strcmp(code, "BadWords") == 0)
        out->status = MESHCORE_W3W_UNKNOWN;
    else if (r->status == 400)
        out->status = MESHCORE_W3W_BAD_INPUT;
    else if (r->status == 408 || r->status >= 500)
        out->status = MESHCORE_W3W_UNAVAILABLE;
    else
        out->status = MESHCORE_W3W_FAILED;
}

meshcore_key_answer_t meshcore_w3w_key_answer(meshcore_w3w_status_t status)
{
    switch (status) {
    case MESHCORE_W3W_OK:
        return MESHCORE_KEY_ANSWER_ACCEPTED;
    case MESHCORE_W3W_KEY_REFUSED:
        return MESHCORE_KEY_ANSWER_REFUSED;
    case MESHCORE_W3W_QUOTA:
        return MESHCORE_KEY_ANSWER_QUOTA;
    case MESHCORE_W3W_RESTRICTED:
        return MESHCORE_KEY_ANSWER_RESTRICTED;
    default:
        return MESHCORE_KEY_ANSWER_UNAVAILABLE;
    }
}

const char *meshcore_w3w_status_text(meshcore_w3w_status_t status)
{
    switch (status) {
    case MESHCORE_W3W_OK:
        return "adresse trouvée";
    case MESHCORE_W3W_BAD_INPUT:
        return "trois mots séparés par des points, ex. ///index.home.raft";
    case MESHCORE_W3W_UNKNOWN:
        return "adresse what3words inconnue";
    case MESHCORE_W3W_KEY_REFUSED:
        return "clé what3words refusée";
    case MESHCORE_W3W_QUOTA:
        return "quota what3words atteint";
    case MESHCORE_W3W_RESTRICTED:
        return "clé what3words non autorisée pour cette conversion";
    case MESHCORE_W3W_UNAVAILABLE:
        return "what3words injoignable";
    default:
        return "réponse what3words illisible";
    }
}

/* ---- Client --------------------------------------------------------------------------------------- */

typedef struct {
    bool set;
    uint32_t serial;
    meshcore_w3w_kind_t kind;
    char key[MESHCORE_KEY_MAX + 1];
    meshcore_geo_point_t point;
    char words[MESHCORE_W3W_WORDS_SIZE];
} pending_t;

typedef struct {
    bool set;
    uint32_t serial, order;
    meshcore_w3w_result_t result;
} answer_t;

struct meshcore_w3w_client {
    meshcore_http_transport_t transport;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pthread_t thread;
    bool stop, running;
    uint32_t next_serial, next_order;
    pending_t pending;
    answer_t answers[3]; /* per kind */
    uint8_t body[MESHCORE_W3W_BODY_MAX];
};

static bool stopping(void *user)
{
    meshcore_w3w_client_t *c = user;
    pthread_mutex_lock(&c->lock);
    bool stop = c->stop;
    pthread_mutex_unlock(&c->lock);
    return stop;
}

/* Fixed point of the key check: what3words' own office square in London
 * would do; any land point does. Paris, Champ-de-Mars. */
static const meshcore_geo_point_t check_point = {48.855800, 2.298600};

static void *worker(void *arg)
{
    meshcore_w3w_client_t *c = arg;
    for (;;) {
        pthread_mutex_lock(&c->lock);
        while (!c->stop && !c->pending.set)
            pthread_cond_wait(&c->wake, &c->lock);
        if (c->stop) {
            pthread_mutex_unlock(&c->lock);
            break;
        }
        pending_t job = c->pending;
        meshcore_keys_wipe(&c->pending, sizeof(c->pending));
        c->running = true;
        pthread_mutex_unlock(&c->lock);

        meshcore_http_request_t request;
        bool built = job.kind == MESHCORE_W3W_TO_POINT
                         ? meshcore_w3w_point_request(job.key, job.words, &request)
                         : meshcore_w3w_words_request(job.key, job.kind == MESHCORE_W3W_CHECK ? check_point : job.point,
                                                      &request);
        meshcore_keys_wipe(job.key, sizeof(job.key));
        meshcore_w3w_result_t result;
        if (!built) {
            memset(&result, 0, sizeof(result));
            result.status = MESHCORE_W3W_BAD_INPUT;
        } else {
            meshcore_http_response_t response;
            memset(&response, 0, sizeof(response));
            response.body = c->body;
            response.capacity = sizeof(c->body);
            meshcore_http_outcome_t outcome =
                c->transport.get(c->transport.context, &request, &response, stopping, c);
            meshcore_keys_wipe(&request, sizeof(request));
            meshcore_w3w_read(outcome, &response, &result);
            memset(c->body, 0, sizeof(c->body));
            if (meshcore_trace_enabled()) /* the state only: never the key, the words or the body */
                meshcore_trace("what3words", "%s : %s (HTTP %d)",
                               job.kind == MESHCORE_W3W_TO_POINT ? "mots vers position"
                               : job.kind == MESHCORE_W3W_CHECK  ? "vérification de la clé"
                                                                 : "position vers mots",
                               meshcore_w3w_status_text(result.status), result.http_status);
        }
        pthread_mutex_lock(&c->lock);
        answer_t *a = &c->answers[job.kind];
        a->set = true;
        a->serial = job.serial;
        a->order = ++c->next_order;
        a->result = result;
        c->running = false;
        pthread_mutex_unlock(&c->lock);
    }
    return NULL;
}

meshcore_w3w_client_t *meshcore_w3w_client_create(const meshcore_http_transport_t *transport)
{
    if (transport == NULL || transport->get == NULL)
        return NULL;
    meshcore_w3w_client_t *c = calloc(1, sizeof(*c));
    if (c == NULL)
        return NULL;
    c->transport = *transport;
    if (pthread_mutex_init(&c->lock, NULL) != 0) {
        free(c);
        return NULL;
    }
    if (pthread_cond_init(&c->wake, NULL) != 0) {
        pthread_mutex_destroy(&c->lock);
        free(c);
        return NULL;
    }
    if (pthread_create(&c->thread, NULL, worker, c) != 0) {
        pthread_cond_destroy(&c->wake);
        pthread_mutex_destroy(&c->lock);
        free(c);
        return NULL;
    }
    return c;
}

void meshcore_w3w_client_destroy(meshcore_w3w_client_t *c)
{
    if (c == NULL)
        return;
    pthread_mutex_lock(&c->lock);
    c->stop = true;
    pthread_cond_broadcast(&c->wake);
    pthread_mutex_unlock(&c->lock);
    pthread_join(c->thread, NULL);
    pthread_cond_destroy(&c->wake);
    pthread_mutex_destroy(&c->lock);
    meshcore_keys_wipe(c, sizeof(*c));
    free(c);
}

uint32_t meshcore_w3w_client_ask(meshcore_w3w_client_t *c, meshcore_w3w_kind_t kind, const char *key,
                                 meshcore_geo_point_t point, const char *words)
{
    if (c == NULL || (unsigned int)kind > MESHCORE_W3W_CHECK || !key_ok(key))
        return 0;
    pending_t job;
    memset(&job, 0, sizeof(job));
    if (kind == MESHCORE_W3W_TO_POINT && !meshcore_w3w_normalize(words, job.words, sizeof(job.words)))
        return 0;
    if (kind == MESHCORE_W3W_TO_WORDS && !meshcore_geo_valid(point))
        return 0;
    job.set = true;
    job.kind = kind;
    job.point = point;
    snprintf(job.key, sizeof(job.key), "%s", key);
    pthread_mutex_lock(&c->lock);
    uint32_t serial = 0;
    if (!c->stop) {
        if (++c->next_serial == 0)
            ++c->next_serial;
        serial = job.serial = c->next_serial;
        meshcore_keys_wipe(&c->pending, sizeof(c->pending)); /* a queued one is replaced */
        c->pending = job;
        pthread_cond_signal(&c->wake);
    }
    pthread_mutex_unlock(&c->lock);
    meshcore_keys_wipe(&job, sizeof(job));
    return serial;
}

bool meshcore_w3w_client_poll(meshcore_w3w_client_t *c, uint32_t *serial, meshcore_w3w_kind_t *kind,
                              meshcore_w3w_result_t *out)
{
    if (c == NULL)
        return false;
    pthread_mutex_lock(&c->lock);
    int best = -1;
    for (int i = 0; i < 3; ++i)
        if (c->answers[i].set && (best < 0 || c->answers[i].order < c->answers[best].order))
            best = i;
    if (best >= 0) {
        if (serial != NULL)
            *serial = c->answers[best].serial;
        if (kind != NULL)
            *kind = (meshcore_w3w_kind_t)best;
        if (out != NULL)
            *out = c->answers[best].result;
        memset(&c->answers[best], 0, sizeof(c->answers[best]));
    }
    pthread_mutex_unlock(&c->lock);
    return best >= 0;
}

bool meshcore_w3w_client_busy(meshcore_w3w_client_t *c)
{
    if (c == NULL)
        return false;
    pthread_mutex_lock(&c->lock);
    bool busy = c->pending.set || c->running;
    pthread_mutex_unlock(&c->lock);
    return busy;
}
