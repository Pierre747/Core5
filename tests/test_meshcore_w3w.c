/* what3words: typed addresses and coordinates, requests (key only in the
 * query, words percent-encoded), answers (success, every error, hostile
 * bodies), key check answers, and the client thread with a fake transport
 * (answers, replacement of a queued request, stop while a request waits,
 * no key left in its memory). */
#include "app/meshcore_w3w.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

#define KEY "TESTKEY8"

static void sleep_ms(long ms)
{
    struct timespec t = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&t, NULL);
}

static bool norm(const char *in, const char *expected)
{
    char out[MESHCORE_W3W_WORDS_SIZE];
    bool ok = meshcore_w3w_normalize(in, out, sizeof(out));
    if (expected == NULL)
        return !ok && out[0] == '\0';
    return ok && strcmp(out, expected) == 0;
}

static void test_normalize(void)
{
    CHECK(norm("index.home.raft", "index.home.raft"));
    CHECK(norm("///index.home.raft", "index.home.raft"));
    CHECK(norm("  ///Index.Home.RAFT  ", "index.home.raft"));
    CHECK(norm("index home raft", "index.home.raft"));
    CHECK(norm("index . home . raft", "index.home.raft"));
    CHECK(norm("https://w3w.co/index.home.raft", "index.home.raft"));
    CHECK(norm("https://what3words.com/index.home.raft", "index.home.raft"));
    CHECK(norm("///écrire.forêt.château", "écrire.forêt.château"));       /* accents kept */
    CHECK(norm("///слово.слово.слово", "слово.слово.слово"));             /* any script */
    CHECK(norm("中文。中文。中文", "中文.中文.中文"));                       /* ideographic dots */
    CHECK(norm("index.home", NULL));
    CHECK(norm("index.home.raft.extra", NULL));
    CHECK(norm("index..home.raft", NULL));
    CHECK(norm(".index.home.raft", NULL));
    CHECK(norm("index.home.raft.", NULL));
    CHECK(norm("index.h0me.raft", NULL));   /* digits */
    CHECK(norm("index.home.raft&key=x", NULL));
    CHECK(norm("index.home.r\x01ft", NULL)); /* control */
    CHECK(norm("index.home.\xC3", NULL));    /* cut UTF-8 */
    CHECK(norm("index.home.\xC0\xAF", NULL)); /* overlong */
    CHECK(norm("", NULL) && norm("   ", NULL) && norm(NULL, NULL));
    char longword[80];
    memset(longword, 'a', sizeof(longword));
    memcpy(longword + 60, ".bb.cc", 7);
    CHECK(norm(longword, NULL)); /* a 60-letter word */
    char tiny[8];
    CHECK(!meshcore_w3w_normalize("index.home.raft", tiny, sizeof(tiny)) && tiny[0] == '\0'); /* does not fit */
}

static bool point(const char *in, double lat, double lon)
{
    meshcore_geo_point_t p = {0, 0};
    if (!meshcore_w3w_parse_point(in, &p))
        return isnan(lat);
    return !isnan(lat) && fabs(p.latitude - lat) < 1e-9 && fabs(p.longitude - lon) < 1e-9;
}

static void test_points(void)
{
    CHECK(point("48.8566, 2.3522", 48.8566, 2.3522));
    CHECK(point("48.8566 2.3522", 48.8566, 2.3522));
    CHECK(point("  -33.5,-70.25 ", -33.5, -70.25));
    CHECK(point("48,8566; 2,3522", 48.8566, 2.3522));
    CHECK(point("48,8566 2,3522", 48.8566, 2.3522));
    CHECK(point("44.5 0", 44.5, 0));
    CHECK(point("91, 2", NAN, 0));       /* out of range */
    CHECK(point("48.8, 181", NAN, 0));
    CHECK(point("86, 2", NAN, 0));       /* beyond the Mercator square */
    CHECK(point("inf, 2", NAN, 0));
    CHECK(point("0x10, 2", NAN, 0));
    CHECK(point("1e2, 2", NAN, 0));
    CHECK(point("48.8566", NAN, 0));
    CHECK(point("1, 2, 3", NAN, 0));
    CHECK(point("index.home.raft", NAN, 0));
    CHECK(point("", NAN, 0));
}

static void test_requests(void)
{
    meshcore_http_request_t r;
    meshcore_geo_point_t paris = {48.8566, 2.3522};
    CHECK(meshcore_w3w_words_request(KEY, paris, &r));
    CHECK(strcmp(r.host, MESHCORE_W3W_HOST) == 0 && r.port == 443 && r.timeout_ms > 0);
    CHECK(strcmp(r.path, "/v3/convert-to-3wa?coordinates=48.856600%2C2.352200&language=fr&format=json&key=" KEY) == 0);
    char redacted[sizeof(r.path)];
    meshcore_http_redact(r.path, redacted, sizeof(redacted));
    CHECK(strstr(redacted, KEY) == NULL); /* the shared redaction hides it */
    CHECK(meshcore_w3w_point_request(KEY, "///Index.Home.Raft", &r));
    CHECK(strcmp(r.path, "/v3/convert-to-coordinates?words=index.home.raft&format=json&key=" KEY) == 0);
    CHECK(meshcore_w3w_point_request(KEY, "été.forêt.lac", &r));
    CHECK(strstr(r.path, "words=%C3%A9t%C3%A9.for%C3%AAt.lac&") != NULL);
    /* Refused: bad key characters (no injection into the query), bad words,
     * bad position; the request is cleared. */
    CHECK(!meshcore_w3w_words_request("ab&c=d12", paris, &r) && r.path[0] == '\0');
    CHECK(!meshcore_w3w_words_request("", paris, &r));
    CHECK(!meshcore_w3w_point_request(KEY, "a.b", &r) && r.host[0] == '\0');
    meshcore_geo_point_t bad = {NAN, 0};
    CHECK(!meshcore_w3w_words_request(KEY, bad, &r));
}

static meshcore_w3w_result_t answer(int status, const char *body)
{
    static uint8_t buffer[MESHCORE_W3W_BODY_MAX];
    meshcore_http_response_t r;
    memset(&r, 0, sizeof(r));
    r.status = status;
    r.body = buffer;
    r.capacity = sizeof(buffer);
    r.size = strlen(body);
    memcpy(buffer, body, r.size);
    meshcore_w3w_result_t out;
    meshcore_w3w_read(MESHCORE_HTTP_DONE, &r, &out);
    return out;
}

static void test_answers(void)
{
    /* The real shape: "square" (with lat/lng) comes before "coordinates". */
    meshcore_w3w_result_t ok = answer(
        200, "{\"country\":\"fr\",\"square\":{\"southwest\":{\"lng\":2.35,\"lat\":48.85},\"northeast\":{\"lng\":2.36,"
             "\"lat\":48.86}},\"nearestPlace\":\"Paris\",\"coordinates\":{\"lng\":2.352186,\"lat\":48.856613},"
             "\"words\":\"index.home.raft\",\"language\":\"fr\",\"map\":\"https://w3w.co/index.home.raft\"}");
    CHECK(ok.status == MESHCORE_W3W_OK && strcmp(ok.words, "index.home.raft") == 0);
    CHECK(fabs(ok.point.latitude - 48.856613) < 1e-9 && fabs(ok.point.longitude - 2.352186) < 1e-9);
    CHECK(strcmp(ok.nearest, "Paris") == 0 && strcmp(ok.country, "FR") == 0 && ok.http_status == 200);
    /* Escapes decoded; control characters out of place names. */
    meshcore_w3w_result_t esc = answer(200, "{\"nearestPlace\":\"Saint-\\u00c9tienne\\n\\u0007x\",\"coordinates\":{\"lat\":45.43,"
                                            "\"lng\":4.39},\"words\":\"\\u00e9t\\u00e9.for\\u00eat.lac\"}");
    CHECK(esc.status == MESHCORE_W3W_OK && strcmp(esc.words, "été.forêt.lac") == 0);
    CHECK(strcmp(esc.nearest, "Saint-Étienne  x") == 0);
    /* Errors. */
    CHECK(answer(401, "{\"error\":{\"code\":\"InvalidKey\",\"message\":\"no\"}}").status == MESHCORE_W3W_KEY_REFUSED);
    CHECK(answer(400, "{\"error\":{\"code\":\"MissingKey\"}}").status == MESHCORE_W3W_KEY_REFUSED);
    CHECK(answer(402, "{\"error\":{\"code\":\"QuotaExceeded\"}}").status == MESHCORE_W3W_QUOTA);
    CHECK(answer(429, "").status == MESHCORE_W3W_QUOTA);
    CHECK(answer(403, "{}").status == MESHCORE_W3W_RESTRICTED);
    CHECK(answer(400, "{\"error\":{\"code\":\"BadWords\",\"message\":\"x\"}}").status == MESHCORE_W3W_UNKNOWN);
    CHECK(answer(400, "{\"error\":{\"code\":\"BadCoordinates\"}}").status == MESHCORE_W3W_BAD_INPUT);
    CHECK(answer(503, "busy").status == MESHCORE_W3W_UNAVAILABLE);
    CHECK(answer(302, "").status == MESHCORE_W3W_FAILED);
    /* Hostile or broken bodies: never OK. */
    CHECK(answer(200, "").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"a.b\",\"coordinates\":{\"lat\":1,\"lng\":2}}").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"index.home.raft\",\"coordinates\":{\"lat\":100,\"lng\":2}}").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"index.home.raft\"}").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"index.home.raft\",\"coordinates\":{\"lat\":1e999,\"lng\":2}}").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"index.home.raft\\u0000\",\"coordinates\":{\"lat\":1,\"lng\":2}}").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"index.home.\\ud800\",\"coordinates\":{\"lat\":1,\"lng\":2}}").status == MESHCORE_W3W_FAILED);
    CHECK(answer(200, "{\"words\":\"index.home.raft").status == MESHCORE_W3W_FAILED); /* cut */
    char big[MESHCORE_W3W_BODY_MAX];
    snprintf(big, sizeof(big), "{\"nearestPlace\":\"");
    size_t n = strlen(big);
    memset(big + n, 'x', 600);
    snprintf(big + n + 600, sizeof(big) - n - 600, "\",\"coordinates\":{\"lat\":1,\"lng\":2},\"words\":\"aa.bb.cc\"}");
    meshcore_w3w_result_t longplace = answer(200, big);
    CHECK(longplace.status == MESHCORE_W3W_OK && longplace.nearest[0] == '\0'); /* too long: left out */
    /* Transport failures. */
    meshcore_w3w_result_t t;
    meshcore_w3w_read(MESHCORE_HTTP_ERR_TIMEOUT, NULL, &t);
    CHECK(t.status == MESHCORE_W3W_UNAVAILABLE);
    meshcore_w3w_read(MESHCORE_HTTP_ERR_TLS, NULL, &t);
    CHECK(t.status == MESHCORE_W3W_UNAVAILABLE);
    meshcore_w3w_read(MESHCORE_HTTP_ERR_PROTOCOL, NULL, &t);
    CHECK(t.status == MESHCORE_W3W_FAILED);
    /* Key check answers. */
    CHECK(meshcore_w3w_key_answer(MESHCORE_W3W_OK) == MESHCORE_KEY_ANSWER_ACCEPTED);
    CHECK(meshcore_w3w_key_answer(MESHCORE_W3W_KEY_REFUSED) == MESHCORE_KEY_ANSWER_REFUSED);
    CHECK(meshcore_w3w_key_answer(MESHCORE_W3W_QUOTA) == MESHCORE_KEY_ANSWER_QUOTA);
    CHECK(meshcore_w3w_key_answer(MESHCORE_W3W_RESTRICTED) == MESHCORE_KEY_ANSWER_RESTRICTED);
    CHECK(meshcore_w3w_key_answer(MESHCORE_W3W_UNAVAILABLE) == MESHCORE_KEY_ANSWER_UNAVAILABLE);
    CHECK(strstr(meshcore_w3w_status_text(MESHCORE_W3W_UNKNOWN), "inconnue") != NULL);
}

/* ---- Fake transport --------------------------------------------------------------------------------- */

static struct {
    pthread_mutex_t lock;
    int calls;
    long delay_ms;
    char last_path[MESHCORE_HTTP_PATH_SIZE];
    bool key_seen;
} fake = {PTHREAD_MUTEX_INITIALIZER, 0, 0, "", false};

static meshcore_http_outcome_t fake_get(void *context, const meshcore_http_request_t *request,
                                        meshcore_http_response_t *response, meshcore_http_cancel_t cancel,
                                        void *cancel_user)
{
    (void)context;
    for (long waited = 0; waited < fake.delay_ms; waited += 5) {
        if (cancel != NULL && cancel(cancel_user))
            return MESHCORE_HTTP_ERR_CANCELLED;
        sleep_ms(5);
    }
    pthread_mutex_lock(&fake.lock);
    ++fake.calls;
    fake.key_seen = strstr(request->path, "key=" KEY) != NULL;
    snprintf(fake.last_path, sizeof(fake.last_path), "%.*s", (int)(strstr(request->path, "key=") - request->path),
             request->path);
    pthread_mutex_unlock(&fake.lock);
    const char *body;
    if (strstr(request->path, "convert-to-coordinates") != NULL)
        body = strstr(request->path, "words=fake.fake.fake") != NULL
                   ? "{\"error\":{\"code\":\"BadWords\"}}"
                   : "{\"coordinates\":{\"lat\":44.5,\"lng\":0.16},\"words\":\"lampe.forme.ville\",\"nearestPlace\":\"Marmande\"}";
    else
        body = "{\"coordinates\":{\"lat\":48.8558,\"lng\":2.2986},\"words\":\"index.home.raft\",\"country\":\"FR\"}";
    response->outcome = MESHCORE_HTTP_DONE;
    response->status = strstr(body, "error") != NULL ? 400 : 200;
    response->size = strlen(body);
    if (response->size > response->capacity)
        return MESHCORE_HTTP_ERR_TOO_LARGE;
    memcpy(response->body, body, response->size);
    return MESHCORE_HTTP_DONE;
}

static bool wait_answer(meshcore_w3w_client_t *c, uint32_t *serial, meshcore_w3w_kind_t *kind, meshcore_w3w_result_t *out)
{
    for (int i = 0; i < 400; ++i) {
        if (meshcore_w3w_client_poll(c, serial, kind, out))
            return true;
        sleep_ms(5);
    }
    return false;
}

static void test_client(void)
{
    meshcore_http_transport_t t = {"test", false, fake_get, NULL};
    CHECK(meshcore_w3w_client_create(NULL) == NULL);
    meshcore_w3w_client_t *c = meshcore_w3w_client_create(&t);
    CHECK(c != NULL && !meshcore_w3w_client_busy(c));
    meshcore_geo_point_t p = {48.8558, 2.2986};
    uint32_t serial = 0;
    meshcore_w3w_kind_t kind;
    meshcore_w3w_result_t r;

    uint32_t s1 = meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_WORDS, KEY, p, NULL);
    CHECK(s1 != 0 && wait_answer(c, &serial, &kind, &r));
    CHECK(serial == s1 && kind == MESHCORE_W3W_TO_WORDS && r.status == MESHCORE_W3W_OK && strcmp(r.words, "index.home.raft") == 0);
    CHECK(fake.key_seen && strstr(fake.last_path, "convert-to-3wa?coordinates=48.855800%2C2.298600") != NULL);

    uint32_t s2 = meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_POINT, KEY, p, "///lampe.forme.ville");
    CHECK(s2 > s1 && wait_answer(c, &serial, &kind, &r));
    CHECK(serial == s2 && kind == MESHCORE_W3W_TO_POINT && r.status == MESHCORE_W3W_OK && strcmp(r.nearest, "Marmande") == 0);
    CHECK(meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_POINT, KEY, p, "fake.fake.fake") != 0 && wait_answer(c, &serial, &kind, &r));
    CHECK(r.status == MESHCORE_W3W_UNKNOWN);

    uint32_t s3 = meshcore_w3w_client_ask(c, MESHCORE_W3W_CHECK, KEY, p, NULL);
    CHECK(s3 != 0 && wait_answer(c, &serial, &kind, &r) && kind == MESHCORE_W3W_CHECK && r.status == MESHCORE_W3W_OK);

    /* Refused at once: bad words, bad key, bad position. */
    CHECK(meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_POINT, KEY, p, "a.b") == 0);
    CHECK(meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_WORDS, "bad key!", p, NULL) == 0);
    meshcore_geo_point_t nowhere = {NAN, NAN};
    CHECK(meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_WORDS, KEY, nowhere, NULL) == 0);

    /* A slow request: the next two queued, the last one replaces the middle one. */
    fake.delay_ms = 120;
    int before = fake.calls;
    uint32_t a = meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_WORDS, KEY, p, NULL);
    sleep_ms(30);
    CHECK(meshcore_w3w_client_busy(c));
    uint32_t b = meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_POINT, KEY, p, "lampe.forme.ville");
    uint32_t d = meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_POINT, KEY, p, "fake.fake.fake");
    CHECK(a && b && d && d > b);
    CHECK(wait_answer(c, &serial, &kind, &r) && serial == a);
    CHECK(wait_answer(c, &serial, &kind, &r) && serial == d && r.status == MESHCORE_W3W_UNKNOWN);
    CHECK(fake.calls == before + 2); /* b never sent */
    for (int i = 0; i < 100 && meshcore_w3w_client_busy(c); ++i)
        sleep_ms(5);
    CHECK(!meshcore_w3w_client_busy(c) && !meshcore_w3w_client_poll(c, NULL, NULL, NULL));

    /* Stop while a request waits on the network: cancelled, joined. */
    fake.delay_ms = 2000;
    CHECK(meshcore_w3w_client_ask(c, MESHCORE_W3W_TO_WORDS, KEY, p, NULL) != 0);
    sleep_ms(20);
    meshcore_w3w_client_destroy(c);
    meshcore_w3w_client_destroy(NULL);
}

int main(void)
{
    test_normalize();
    test_points();
    test_requests();
    test_answers();
    test_client();
    puts("what3words: addresses, coordinates, requests, answers, key check and client passed");
    return EXIT_SUCCESS;
}
