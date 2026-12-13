#ifndef MESHCORE_KEYS_FILE_H
#define MESHCORE_KEYS_FILE_H
/* Map API keys (CARTO, Geoapify) in one encrypted file on the microSD (on
 * the Tab5: /sdcard/core5/keys.bin), so they are not typed again after a
 * restart or an update. Same scheme as the Wi-Fi passwords
 * (meshcore_wifi_file.h): "C5KY", a format version, then the sealed
 * records; the cipher authenticates them, so a card read elsewhere shows no
 * key and a changed or damaged file is refused, never half read. The whole
 * file is rewritten (atomically) at each change. Keys never reach a log. */
#include "meshcore_keys.h"
#include "meshcore_wifi_file.h" /* meshcore_wifi_cipher_t: the same seal / open */
#include <stdbool.h>

typedef enum {
    MESHCORE_KEYS_FILE_EMPTY,  /* no file yet */
    MESHCORE_KEYS_FILE_READ,   /* keys loaded */
    MESHCORE_KEYS_FILE_REFUSED /* not readable with this cipher, damaged or unknown version:
                                  left as it is until a key is saved */
} meshcore_keys_file_state_t;

typedef struct {
    char path[192];
    meshcore_wifi_cipher_t cipher;
    meshcore_keys_memory_t keys; /* what the file says, in RAM */
    meshcore_keys_file_state_t state;
    bool write_failed;
} meshcore_keys_file_t;

/* Reads path (cut to 191 bytes) once; never writes. Again later: reads the
 * card again (the keys in RAM are replaced by what the file holds). */
meshcore_keys_file_state_t meshcore_keys_file_open(meshcore_keys_file_t *file, const char *path,
                                                   const meshcore_wifi_cipher_t *cipher);
/* Writes the keys held again (e.g. sealed with a new cipher). */
bool meshcore_keys_file_resave(meshcore_keys_file_t *file);
/* How many keys the file held when last read or written. */
unsigned int meshcore_keys_file_count(const meshcore_keys_file_t *file);
/* The backend for meshcore_keys_init. */
meshcore_key_backend_t meshcore_keys_file_backend(meshcore_keys_file_t *file);
#endif
