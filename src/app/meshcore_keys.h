#ifndef MESHCORE_KEYS_H
#define MESHCORE_KEYS_H
/* Personal API keys of the map providers (CARTO, Geoapify) and of
 * what3words (addresses of places), whatever the
 * platform: the store keeps each key and its state, a backend keeps the
 * keys themselves.
 *
 * Backends:
 * - memory (meshcore_keys_memory_backend): simulator and tests. RAM only,
 *   nothing written anywhere, forgotten when the program stops.
 * - ESP-IDF encrypted NVS (src/platform/esp32/meshcore_keys_nvs.c): the
 *   Tab5. Not built in the simulator.
 *
 * Rules kept by this module:
 * - a key never goes to a log, a file of the card or the repository; the
 *   screen shows its last four characters, and the whole key only while
 *   the user asks to see it;
 * - buffers that held a key are wiped (meshcore_keys_wipe) before release;
 * - a key is VALID only after a request to the provider accepted it.
 *   When the answer comes from a test double (simulator), the state says
 *   so (meshcore_key_info_t.simulated) and the screen shows it.
 *
 * Not thread-safe: UI thread (the downloader asks for a copy). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_KEY_MAX 256    /* bytes of a key, terminator excluded */
#define MESHCORE_KEY_MIN 16     /* CARTO, Geoapify */
#define MESHCORE_KEY_MIN_W3W 8  /* what3words keys are 8 characters */

typedef enum {
    MESHCORE_KEY_CARTO = 0,
    MESHCORE_KEY_GEOAPIFY,
    MESHCORE_KEY_W3W, /* what3words: not a basemap, addresses only */
    MESHCORE_KEY_COUNT,
} meshcore_key_id_t;

typedef enum {
    MESHCORE_KEY_ABSENT = 0,  /* none entered */
    MESHCORE_KEY_SET,         /* entered, never checked with the provider */
    MESHCORE_KEY_CHECKING,    /* a check request is under way */
    MESHCORE_KEY_VALID,       /* the provider accepted it */
    MESHCORE_KEY_INVALID,     /* the provider refused it (401, 403) */
    MESHCORE_KEY_QUOTA,       /* accepted but over its quota (429) */
    MESHCORE_KEY_UNAVAILABLE, /* no answer: offline, server error, timeout */
    MESHCORE_KEY_RESTRICTED,  /* known but not allowed here (403: e.g. a key
                               * limited to some websites) */
} meshcore_key_status_t;

/* Answer of a check request (or of any tile request using the key). */
typedef enum {
    MESHCORE_KEY_ANSWER_ACCEPTED = 0,
    MESHCORE_KEY_ANSWER_REFUSED,
    MESHCORE_KEY_ANSWER_QUOTA,
    MESHCORE_KEY_ANSWER_UNAVAILABLE,
    MESHCORE_KEY_ANSWER_RESTRICTED,
} meshcore_key_answer_t;

typedef struct {
    /* Where the keys live; every call returns false on failure. load: the
     * key into out (size capacity), false if none. */
    const char *description; /* "mémoire vive", "NVS chiffrée de la Tab5" */
    bool persistent;          /* survives a restart */
    bool (*load)(void *context, meshcore_key_id_t id, char *out, size_t capacity);
    bool (*save)(void *context, meshcore_key_id_t id, const char *key);
    bool (*erase)(void *context, meshcore_key_id_t id);
    void *context;
} meshcore_key_backend_t;

typedef struct {
    meshcore_key_status_t status;
    bool simulated;  /* the last answer came from a test double */
    char last4[5];   /* last four characters, "" when absent */
    unsigned int length;
} meshcore_key_info_t;

typedef struct {
    meshcore_key_backend_t backend;
    bool test_answers; /* checks are answered by a test double (simulator) */
    char secret[MESHCORE_KEY_COUNT][MESHCORE_KEY_MAX + 1];
    meshcore_key_info_t info[MESHCORE_KEY_COUNT];
} meshcore_keys_t;

typedef enum {
    MESHCORE_KEY_SAVED = 0,
    MESHCORE_KEY_EMPTY,      /* nothing to save */
    MESHCORE_KEY_TOO_SHORT,
    MESHCORE_KEY_TOO_LONG,
    MESHCORE_KEY_BAD_CHARACTER, /* outside A-Z a-z 0-9 . _ - */
    MESHCORE_KEY_STORE_FAILED,
} meshcore_key_save_t;

/* Loads the keys the backend already holds (state SET: a restart proves
 * nothing about them). */
void meshcore_keys_init(meshcore_keys_t *keys, const meshcore_key_backend_t *backend, bool test_answers);
/* Wipes every key from memory (the backend keeps its copy). */
void meshcore_keys_deinit(meshcore_keys_t *keys);

/* Checks the format, then keeps it (outer spaces removed). State SET. */
meshcore_key_save_t meshcore_keys_save(meshcore_keys_t *keys, meshcore_key_id_t id, const char *key);
const char *meshcore_keys_save_text(meshcore_key_save_t result);
/* Removes it from memory and from the backend. */
bool meshcore_keys_erase(meshcore_keys_t *keys, meshcore_key_id_t id);

const meshcore_key_info_t *meshcore_keys_info(const meshcore_keys_t *keys, meshcore_key_id_t id);
bool meshcore_keys_has(const meshcore_keys_t *keys, meshcore_key_id_t id);
/* "•••• a1b2"; "" when absent. */
void meshcore_keys_masked(const meshcore_keys_t *keys, meshcore_key_id_t id, char *out, size_t size);
/* The whole key, for a temporary display or a request: the caller wipes
 * out (meshcore_keys_wipe) when done. False when absent or too small. */
bool meshcore_keys_copy(const meshcore_keys_t *keys, meshcore_key_id_t id, char *out, size_t size);

/* A check request starts / its answer arrived. simulated: from a test
 * double. Answers for a key that changed meanwhile are dropped by the
 * caller (compare meshcore_keys_info before and after). */
void meshcore_keys_checking(meshcore_keys_t *keys, meshcore_key_id_t id);
void meshcore_keys_answer(meshcore_keys_t *keys, meshcore_key_id_t id, meshcore_key_answer_t answer, bool simulated);

/* "CARTO", "Geoapify", "what3words". */
const char *meshcore_keys_name(meshcore_key_id_t id);
/* Shortest key accepted for that provider. */
size_t meshcore_keys_min_length(meshcore_key_id_t id);
/* State in a few words, "(test simulé)" added for simulated answers. */
void meshcore_keys_status_text(const meshcore_key_info_t *info, char *out, size_t size);

/* Clears memory that held a key (not optimised away). */
void meshcore_keys_wipe(void *buffer, size_t size);

/* RAM backend: nothing leaves memory. One instance per store. */
typedef struct {
    char keys[MESHCORE_KEY_COUNT][MESHCORE_KEY_MAX + 1];
    bool set[MESHCORE_KEY_COUNT];
} meshcore_keys_memory_t;
meshcore_key_backend_t meshcore_keys_memory_backend(meshcore_keys_memory_t *memory);
#endif
