#ifndef MESHCORE_CHANNEL_H
#define MESHCORE_CHANNEL_H
/* MeshCore channels and sharing links. Plain C99, no allocation.
 *
 * A channel is a name and a 16-byte secret (AES-128), stored by the radio
 * in a numbered slot (CMD_SET_CHANNEL: index, name[32], secret[16]):
 *   public   the well-known key 8b3387e9c5cdea6ac9e5edbaa115cd72, anyone
 *            can read it;
 *   #hashtag the key is the first 16 bytes of SHA-256("#name"): anyone who
 *            knows the name can read it, it is not private;
 *   private  a random key, shared by hand or by QR code.
 * Links follow docs/qr_codes.md of MeshCore (read by the MeshCore app):
 *   meshcore://channel/add?name=<name>&secret=<32 hex>
 *   meshcore://contact/add?name=<name>&public_key=<64 hex>&type=<1..4> */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_CHANNEL_SECRET_SIZE 16U
#define MESHCORE_CHANNEL_SECRET_HEX_SIZE 33U /* 32 hex digits + NUL */
#define MESHCORE_CHANNEL_NAME_MAX 31U        /* bytes: the radio keeps 32 with the NUL */
#define MESHCORE_PUBLIC_KEY_SIZE 32U
/* Longest link built here (channel or contact, name fully escaped). */
#define MESHCORE_SHARE_URL_SIZE 256U

typedef enum { MESHCORE_CHANNEL_PUBLIC, MESHCORE_CHANNEL_HASHTAG, MESHCORE_CHANNEL_PRIVATE } meshcore_channel_kind_t;

void meshcore_channel_public_secret(uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE]);
/* Non-empty, at most MESHCORE_CHANNEL_NAME_MAX bytes of strict UTF-8. */
bool meshcore_channel_name_valid(const char *name);
/* "Marmande", "#marmande" or " #Marmande " gives "#marmande": ASCII letters
 * lowered, digits and '-' kept; anything else (space inside, accent, empty)
 * is refused. */
bool meshcore_channel_hashtag_name(const char *input, char output[MESHCORE_MODEL_NAME_SIZE]);
/* name must already be a normalized hashtag ("#..."). */
bool meshcore_channel_hashtag_secret(const char *name, uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE]);
/* Public key, a hashtag whose key matches its name, or private. */
meshcore_channel_kind_t meshcore_channel_kind(const char *name, const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE]);
/* 32 hex digits, either case; spaces and ':' between them are ignored. An
 * all-zero key is refused. */
bool meshcore_channel_parse_secret(const char *hex, uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE]);
void meshcore_channel_format_secret(const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE],
                                    char output[MESHCORE_CHANNEL_SECRET_HEX_SIZE]);
/* Sharing links, ASCII only (the name is percent-escaped, space as '+').
 * False on invalid input or when size is too small. */
bool meshcore_channel_share_url(const char *name, const uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE], char *output,
                                size_t size);
bool meshcore_contact_share_url(const char *name, const uint8_t key[MESHCORE_PUBLIC_KEY_SIZE],
                                meshcore_node_type_t type, char *output, size_t size);

/* A scanned link (camera): the reverse of the two functions above. */
typedef enum { MESHCORE_SHARE_NONE, MESHCORE_SHARE_CONTACT, MESHCORE_SHARE_CHANNEL } meshcore_share_kind_t;
typedef struct {
    meshcore_share_kind_t kind;
    char name[MESHCORE_MODEL_NAME_SIZE];
    uint8_t key[MESHCORE_PUBLIC_KEY_SIZE];         /* contact */
    meshcore_node_type_t type;                     /* contact, 1 (companion) when absent */
    uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE];  /* channel */
} meshcore_share_link_t;
/* meshcore://contact/add?name=..&public_key=<64 hex>[&type=1..4] or
 * meshcore://channel/add?name=..&secret=<32 hex>, parameters in any order,
 * unknown ones ignored, names percent-decoded ('+' is a space) and checked
 * (valid UTF-8, no control character; 31 bytes at most for a channel); a
 * parameter given twice is refused (1.0.5). False, with kind NONE, for
 * anything else. */
bool meshcore_share_parse(const char *url, meshcore_share_link_t *output);
#endif
