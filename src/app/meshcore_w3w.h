#ifndef MESHCORE_W3W_H
#define MESHCORE_W3W_H
/* what3words (api.what3words.com, API v3): 3 word addresses and
 * coordinates, both ways. Used by the map (long press: the address of a
 * place) and Options > Carte (a fixed position typed as ///mot.mot.mot).
 *
 * Pure parts (no LVGL, no thread): checks of what the user typed, request
 * building, reading of the answers. Then a small client with one worker
 * thread: one request at a time, a newer one replaces a queued one, the UI
 * thread polls the answers.
 *
 * Keys: the personal what3words key lives in meshcore_keys
 * (MESHCORE_KEY_W3W), with the same rules as the map keys: it goes in the
 * query string of the request only, every buffer that held it is wiped,
 * nothing here logs a URL, a key or a body.
 *
 * Plans (what3words, December 2026): convert-to-coordinates (words to
 * position) is counted, 100 a month on the free plan; convert-to-3wa
 * (position to words, the long press and the key check) is under a fair
 * use policy. Answers are only shown, never stored, except the fixed
 * position the user chose. */
#include "meshcore_geo.h"
#include "meshcore_http.h"
#include "meshcore_keys.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_W3W_HOST "api.what3words.com"
#define MESHCORE_W3W_WORDS_SIZE 96  /* "mot.mot.mot", UTF-8, "///" not included */
#define MESHCORE_W3W_PLACE_SIZE 80  /* nearest place, UTF-8 */
#define MESHCORE_W3W_BODY_MAX 8192  /* bigger answers are refused */
#define MESHCORE_W3W_TIMEOUT_MS 8000U

typedef enum {
    MESHCORE_W3W_OK = 0,
    MESHCORE_W3W_BAD_INPUT,   /* not three words / not a position */
    MESHCORE_W3W_UNKNOWN,     /* well formed but no such address (BadWords) */
    MESHCORE_W3W_KEY_REFUSED, /* 401: key unknown, missing or suspended */
    MESHCORE_W3W_QUOTA,       /* 402, 429: plan quota reached */
    MESHCORE_W3W_RESTRICTED,  /* 403: key valid but not for this */
    MESHCORE_W3W_UNAVAILABLE, /* network, TLS, timeout, 5xx */
    MESHCORE_W3W_FAILED,      /* other answer, unreadable answer */
} meshcore_w3w_status_t;

typedef struct {
    meshcore_w3w_status_t status;
    meshcore_geo_point_t point;            /* centre of the 3 m square */
    char words[MESHCORE_W3W_WORDS_SIZE];   /* checked like a typed address */
    char nearest[MESHCORE_W3W_PLACE_SIZE]; /* "Paris", may be "" */
    char country[4];                       /* "FR", may be "" */
    int http_status;                       /* 0 without an HTTP answer */
} meshcore_w3w_result_t;

/* What the user typed (or a link): "///index.home.raft", "index.home.raft",
 * "Index Home Raft", "https://w3w.co/index.home.raft". out gets
 * "index.home.raft" (ASCII lowercased, dots). False when it is not three
 * words of letters (any script) or does not fit. */
bool meshcore_w3w_normalize(const char *text, char *out, size_t size);
/* Decimal coordinates typed by hand: "48.8566, 2.3522", "48.8566 2.3522",
 * "48,8566; 2,3522", "48,8566 2,3522". Latitude first. */
bool meshcore_w3w_parse_point(const char *text, meshcore_geo_point_t *out);

/* Requests (HTTPS, port 443). key: the whole key (wipe request->path after
 * use). False on a bad argument or when it does not fit. */
bool meshcore_w3w_words_request(const char *key, meshcore_geo_point_t point, meshcore_http_request_t *request);
bool meshcore_w3w_point_request(const char *key, const char *words, meshcore_http_request_t *request);
/* Reads an answer (or a transport failure) into out. Everything taken from
 * the body is checked: words like a typed address, coordinates in range,
 * place names without control characters, cut on a character boundary. */
void meshcore_w3w_read(meshcore_http_outcome_t outcome, const meshcore_http_response_t *response,
                       meshcore_w3w_result_t *out);
/* The key check: what the answer proves about the key. */
meshcore_key_answer_t meshcore_w3w_key_answer(meshcore_w3w_status_t status);
/* "adresse what3words inconnue", "clé what3words refusée"... */
const char *meshcore_w3w_status_text(meshcore_w3w_status_t status);

/* ---- Client --------------------------------------------------------------------------------- */

typedef enum {
    MESHCORE_W3W_TO_WORDS = 0, /* position -> words (long press) */
    MESHCORE_W3W_TO_POINT,     /* words -> position (fixed position) */
    MESHCORE_W3W_CHECK,        /* key check: a position -> words request */
} meshcore_w3w_kind_t;

typedef struct meshcore_w3w_client meshcore_w3w_client_t;

/* Transport copied; NULL when no memory or no thread. */
meshcore_w3w_client_t *meshcore_w3w_client_create(const meshcore_http_transport_t *transport);
/* Stops the worker (a request under way is cancelled), wipes, frees. */
void meshcore_w3w_client_destroy(meshcore_w3w_client_t *client);
/* Queues a request; the key is copied and wiped once sent. A queued request
 * not started yet is replaced. words: TO_POINT only. Returns its serial
 * (never 0), 0 when refused (bad argument, bad words, stopping). */
uint32_t meshcore_w3w_client_ask(meshcore_w3w_client_t *client, meshcore_w3w_kind_t kind, const char *key,
                                 meshcore_geo_point_t point, const char *words);
/* The oldest answer not taken yet (at most one per kind is kept: the
 * newest). True when one was taken. */
bool meshcore_w3w_client_poll(meshcore_w3w_client_t *client, uint32_t *serial, meshcore_w3w_kind_t *kind,
                              meshcore_w3w_result_t *out);
/* A request is queued or under way. */
bool meshcore_w3w_client_busy(meshcore_w3w_client_t *client);
#endif
