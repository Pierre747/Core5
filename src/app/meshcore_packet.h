#ifndef MESHCORE_PACKET_H
#define MESHCORE_PACKET_H
/* MeshCore packets as the radio sends them, for what the Tab5 needs to
 * recognise its own channel messages in the radio's receive log
 * (PUSH_CODE_LOG_RX_DATA, 0x88): when repeaters relay one, the radio hears
 * the relay, with the path of the repeaters it went through.
 *
 * A channel text (PAYLOAD_TYPE_GRP_TXT) is deterministic, so the Tab5 builds
 * the very payload the radio sent (MeshCore BaseChatMesh::sendGroupMessage,
 * Mesh::createGroupDatagram, Utils::encryptThenMAC):
 *   channel hash (1: SHA-256 of the 16-byte secret, first byte)
 *   MAC (2: HMAC-SHA256 over the ciphertext, key = secret + 16 zeros)
 *   ciphertext (AES-128 ECB, key = secret, zero-padded blocks) of
 *     timestamp (4, little endian), 0 (TXT_TYPE_PLAIN), "<name>: <text>"
 * and a raw packet is header (1), transport codes (4, transport routes
 * only), path length (1: count in bits 0-5, hash size - 1 in bits 6-7),
 * path, payload (MeshCore Packet::writeTo).
 *
 * Pure C99, no allocation. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_PACKET_SECRET 16U
#define MESHCORE_PACKET_MAX_TEXT 160U    /* MAX_TEXT_LEN: "<name>: <text>" */
#define MESHCORE_PACKET_MAX_PAYLOAD 184U /* MAX_PACKET_PAYLOAD */
#define MESHCORE_PACKET_MAX_PATH 64U     /* MAX_PATH_SIZE bytes */
#define MESHCORE_PACKET_TYPE_TXT_MSG 0x02U /* 0.9.44: direct text (also a room post) */
#define MESHCORE_PACKET_TYPE_GRP_TXT 0x05U
#define MESHCORE_PACKET_TYPE_TRACE 0x09U

/* AES-128 (FIPS-197), one block. */
void meshcore_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);
/* HMAC-SHA256 (RFC 2104), the first out_size bytes (at most 32). key_size
 * and size at most 256 bytes each. */
bool meshcore_hmac_sha256(const uint8_t *key, size_t key_size, const uint8_t *data, size_t size, uint8_t *out,
                          size_t out_size);

/* The GRP_TXT payload the radio sends for this channel message; its length
 * in *size. name: the radio's own name; text cut as MeshCore cuts it. */
bool meshcore_packet_channel_text(const uint8_t secret[MESHCORE_PACKET_SECRET], uint32_t timestamp, const char *name,
                                  const char *text, uint8_t out[MESHCORE_PACKET_MAX_PAYLOAD], size_t *size);

typedef struct {
    uint8_t header;
    uint8_t route;        /* header bits 0-1 */
    uint8_t type;         /* header bits 2-5 */
    uint8_t hash_size;    /* bytes per repeater in the path, 1..3 */
    uint8_t hash_count;   /* repeaters in the path */
    const uint8_t *path;  /* hash_size * hash_count bytes, in the raw buffer */
    const uint8_t *payload;
    size_t payload_size;
} meshcore_packet_t;

/* A raw packet of the receive log; false when malformed. */
bool meshcore_packet_parse(const uint8_t *raw, size_t size, meshcore_packet_t *out);
#endif
