#ifndef MESHCORE_WIFI_FILE_H
#define MESHCORE_WIFI_FILE_H
/* Remembered Wi-Fi networks in one encrypted file (on the Tab5:
 * /sdcard/core5/wifi.bin). The file holds "C5WF", a format version, then
 * the sealed records: the cipher (AES-256-GCM on the Tab5, with a key kept
 * in the Tab5's NVS) authenticates them, so a card read elsewhere shows no
 * password and a changed or damaged file is refused, never half read.
 * The whole file is rewritten (atomically) at each change. Passwords never
 * reach a log. */
#include "meshcore_wifi.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_WIFI_FILE_OVERHEAD 28U /* what seal adds: nonce 12 + tag 16 */

typedef struct {
    /* out receives size + MESHCORE_WIFI_FILE_OVERHEAD bytes. */
    bool (*seal)(void *context, const uint8_t *in, size_t size, uint8_t *out);
    /* in holds size bytes (overhead included); out receives size - overhead.
     * False when the data was not sealed with this key or was changed. */
    bool (*open)(void *context, const uint8_t *in, size_t size, uint8_t *out);
    void *context;
} meshcore_wifi_cipher_t;

typedef enum {
    MESHCORE_WIFI_FILE_EMPTY,    /* no file yet: nothing remembered */
    MESHCORE_WIFI_FILE_READ,     /* networks loaded */
    MESHCORE_WIFI_FILE_REFUSED   /* not readable with this Tab5's key, damaged or unknown version:
                                    left as it is until a network is saved */
} meshcore_wifi_file_state_t;

typedef struct {
    char path[192];
    meshcore_wifi_cipher_t cipher;
    meshcore_wifi_memory_t entries; /* what the file says, in RAM */
    meshcore_wifi_file_state_t state;
    bool write_failed;              /* last save or erase not written */
} meshcore_wifi_file_t;

/* Reads path (cut to 191 bytes) once; never writes. */
meshcore_wifi_file_state_t meshcore_wifi_file_open(meshcore_wifi_file_t *file, const char *path,
                                                   const meshcore_wifi_cipher_t *cipher);
/* Writes the networks held again (e.g. sealed with a new cipher). */
bool meshcore_wifi_file_resave(meshcore_wifi_file_t *file);
/* How many networks the file held when last read or written. */
unsigned int meshcore_wifi_file_count(const meshcore_wifi_file_t *file);
/* The store for meshcore_wifi_init; description names the card. */
meshcore_wifi_store_t meshcore_wifi_file_store(meshcore_wifi_file_t *file);
#endif
