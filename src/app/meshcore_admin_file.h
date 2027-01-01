#ifndef MESHCORE_ADMIN_FILE_H
#define MESHCORE_ADMIN_FILE_H
/* 1.2.0: admin passwords of repeaters and room servers, remembered per
 * node (its 6-byte key prefix), so the console opens without typing them
 * again. Same scheme as the Wi-Fi passwords and map keys
 * (meshcore_wifi_file.h): one file, "C5AD", a format version, then the
 * records sealed with this Tab5's key; a file read elsewhere shows nothing,
 * a changed or damaged one is refused, never half read. On the Tab5:
 * core5/admin.bin in the storage in use (microSD, or the Tab5's own memory
 * without a card). With no path, the passwords stay in RAM until restart.
 * At most MESHCORE_ADMIN_FILE_RECORDS nodes: the one used longest ago
 * leaves for a new one. Passwords never reach a log. */
#include "meshcore_wifi_file.h" /* meshcore_wifi_cipher_t */
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_ADMIN_FILE_RECORDS 16U
#define MESHCORE_ADMIN_PASSWORD_SIZE 16U /* 15 characters + NUL, as MeshCore */

typedef enum {
    MESHCORE_ADMIN_FILE_RAM,    /* no file: RAM only */
    MESHCORE_ADMIN_FILE_EMPTY,  /* no file yet */
    MESHCORE_ADMIN_FILE_READ,   /* passwords loaded */
    MESHCORE_ADMIN_FILE_REFUSED /* not readable with this key, damaged or unknown version:
                                   left as it is until a password is saved */
} meshcore_admin_file_state_t;

typedef struct {
    bool used;
    uint8_t key[6];
    uint32_t seq; /* higher: used more recently */
    char password[MESHCORE_ADMIN_PASSWORD_SIZE];
} meshcore_admin_record_t;

typedef struct {
    char path[192];
    meshcore_wifi_cipher_t cipher;
    meshcore_admin_record_t records[MESHCORE_ADMIN_FILE_RECORDS];
    uint32_t seq;
    meshcore_admin_file_state_t state;
    bool write_failed;
} meshcore_admin_file_t;

/* Reads path once (NULL or no cipher: RAM only); never writes. */
meshcore_admin_file_state_t meshcore_admin_file_open(meshcore_admin_file_t *file, const char *path,
                                                     const meshcore_wifi_cipher_t *cipher);
/* The password kept for a node, copied to out (16 bytes). */
bool meshcore_admin_file_load(meshcore_admin_file_t *file, const uint8_t key[6], char out[MESHCORE_ADMIN_PASSWORD_SIZE]);
/* Keeps (or replaces) a node's password: 1 to 15 printable ASCII
 * characters. False when refused or not written (then nothing changes). */
bool meshcore_admin_file_save(meshcore_admin_file_t *file, const uint8_t key[6], const char *password);
/* Forgets a node's password. True when none is kept any more. */
bool meshcore_admin_file_forget(meshcore_admin_file_t *file, const uint8_t key[6]);
unsigned int meshcore_admin_file_count(const meshcore_admin_file_t *file);
/* Writes the passwords held again (e.g. sealed with a new cipher). */
bool meshcore_admin_file_resave(meshcore_admin_file_t *file);

/* What the node sheet uses. */
typedef struct {
    bool (*load)(void *context, const uint8_t key[6], char out[MESHCORE_ADMIN_PASSWORD_SIZE]);
    bool (*save)(void *context, const uint8_t key[6], const char *password);
    bool (*forget)(void *context, const uint8_t key[6]);
    void *context;
    bool persistent; /* kept across restarts */
} meshcore_admin_store_t;

meshcore_admin_store_t meshcore_admin_file_store(meshcore_admin_file_t *file);
#endif
