#include "meshcore_packet.h"
#include "meshcore_keys.h" /* meshcore_keys_wipe */
#include "meshcore_sha256.h"
#include <string.h>

/* ---- AES-128 encryption (FIPS-197) ---------------------------------------- */

static const uint8_t sbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76, 0xca, 0x82, 0xc9,
    0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0, 0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f,
    0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15, 0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07,
    0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75, 0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3,
    0x29, 0xe3, 0x2f, 0x84, 0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58,
    0xcf, 0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8, 0x51, 0xa3,
    0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2, 0xcd, 0x0c, 0x13, 0xec, 0x5f,
    0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73, 0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88,
    0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb, 0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac,
    0x62, 0x91, 0x95, 0xe4, 0x79, 0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a,
    0xae, 0x08, 0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a, 0x70,
    0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e, 0xe1, 0xf8, 0x98, 0x11,
    0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf, 0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42,
    0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16};

static uint8_t xtime(uint8_t x) { return (uint8_t)((x << 1) ^ ((x & 0x80U) ? 0x1BU : 0U)); }

void meshcore_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16])
{
    uint8_t rk[176], s[16];
    memcpy(rk, key, 16);
    uint8_t rcon = 1;
    for (unsigned int i = 16; i < 176; i += 4) {
        uint8_t t[4] = {rk[i - 4], rk[i - 3], rk[i - 2], rk[i - 1]};
        if (i % 16 == 0) {
            uint8_t first = t[0];
            t[0] = (uint8_t)(sbox[t[1]] ^ rcon);
            t[1] = sbox[t[2]];
            t[2] = sbox[t[3]];
            t[3] = sbox[first];
            rcon = xtime(rcon);
        }
        for (unsigned int k = 0; k < 4; ++k)
            rk[i + k] = (uint8_t)(rk[i + k - 16] ^ t[k]);
    }
    for (unsigned int i = 0; i < 16; ++i)
        s[i] = (uint8_t)(in[i] ^ rk[i]);
    for (unsigned int round = 1; round <= 10; ++round) {
        uint8_t t[16];
        for (unsigned int i = 0; i < 16; ++i) /* SubBytes and ShiftRows (column-major state) */
            t[i] = sbox[s[(i + 4U * (i % 4U)) % 16U]];
        if (round < 10)
            for (unsigned int c = 0; c < 4; ++c) { /* MixColumns */
                uint8_t *col = t + 4 * c, a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3], all = a0 ^ a1 ^ a2 ^ a3;
                col[0] = (uint8_t)(a0 ^ all ^ xtime(a0 ^ a1));
                col[1] = (uint8_t)(a1 ^ all ^ xtime(a1 ^ a2));
                col[2] = (uint8_t)(a2 ^ all ^ xtime(a2 ^ a3));
                col[3] = (uint8_t)(a3 ^ all ^ xtime(a3 ^ a0));
            }
        for (unsigned int i = 0; i < 16; ++i)
            s[i] = (uint8_t)(t[i] ^ rk[16 * round + i]);
    }
    memcpy(out, s, 16);
    meshcore_keys_wipe(rk, sizeof(rk));
    meshcore_keys_wipe(s, sizeof(s));
}

/* ---- HMAC-SHA256 ------------------------------------------------------------ */

bool meshcore_hmac_sha256(const uint8_t *key, size_t key_size, const uint8_t *data, size_t size, uint8_t *out,
                          size_t out_size)
{
    if ((key == NULL && key_size > 0) || (data == NULL && size > 0) || out == NULL || out_size > 32 ||
        key_size > 256 || size > 256)
        return false;
    uint8_t k[64] = {0}, inner[64 + 256], outer[64 + 32], digest[32];
    if (key_size > 64)
        meshcore_sha256(key, key_size, k);
    else if (key_size > 0)
        memcpy(k, key, key_size);
    for (unsigned int i = 0; i < 64; ++i) {
        inner[i] = (uint8_t)(k[i] ^ 0x36U);
        outer[i] = (uint8_t)(k[i] ^ 0x5CU);
    }
    if (size > 0)
        memcpy(inner + 64, data, size);
    meshcore_sha256(inner, 64 + size, outer + 64);
    meshcore_sha256(outer, sizeof(outer), digest);
    memcpy(out, digest, out_size);
    meshcore_keys_wipe(k, sizeof(k));
    meshcore_keys_wipe(inner, sizeof(inner));
    meshcore_keys_wipe(outer, sizeof(outer));
    meshcore_keys_wipe(digest, sizeof(digest));
    return true;
}

/* ---- Channel text ----------------------------------------------------------- */

bool meshcore_packet_channel_text(const uint8_t secret[MESHCORE_PACKET_SECRET], uint32_t timestamp, const char *name,
                                  const char *text, uint8_t out[MESHCORE_PACKET_MAX_PAYLOAD], size_t *size)
{
    if (secret == NULL || name == NULL || text == NULL || out == NULL || size == NULL)
        return false;
    /* timestamp, TXT_TYPE_PLAIN, "<name>: <text>" cut at MAX_TEXT_LEN */
    uint8_t plain[5 + MESHCORE_PACKET_MAX_TEXT + 32];
    plain[0] = (uint8_t)timestamp;
    plain[1] = (uint8_t)(timestamp >> 8);
    plain[2] = (uint8_t)(timestamp >> 16);
    plain[3] = (uint8_t)(timestamp >> 24);
    plain[4] = 0;
    size_t name_len = strlen(name), text_len = strlen(text), prefix = name_len + 2U;
    if (prefix + 1U > sizeof(plain) - 5U)
        return false;
    memcpy(plain + 5, name, name_len);
    memcpy(plain + 5 + name_len, ": ", 2);
    if (text_len + prefix > MESHCORE_PACKET_MAX_TEXT)
        text_len = prefix < MESHCORE_PACKET_MAX_TEXT ? MESHCORE_PACKET_MAX_TEXT - prefix : 0;
    memcpy(plain + 5 + prefix, text, text_len);
    size_t plain_len = 5U + prefix + text_len;
    size_t blocks = (plain_len + 15U) / 16U;
    if (1U + 2U + blocks * 16U > MESHCORE_PACKET_MAX_PAYLOAD)
        return false;
    uint8_t digest[32];
    meshcore_sha256(secret, MESHCORE_PACKET_SECRET, digest);
    out[0] = digest[0];
    for (size_t b = 0; b < blocks; ++b) {
        uint8_t block[16] = {0};
        size_t n = plain_len - b * 16U < 16U ? plain_len - b * 16U : 16U;
        memcpy(block, plain + b * 16U, n);
        meshcore_aes128_encrypt(secret, block, out + 3 + b * 16U);
        meshcore_keys_wipe(block, sizeof(block));
    }
    uint8_t mac_key[32] = {0};
    memcpy(mac_key, secret, MESHCORE_PACKET_SECRET);
    bool ok = meshcore_hmac_sha256(mac_key, sizeof(mac_key), out + 3, blocks * 16U, out + 1, 2);
    meshcore_keys_wipe(mac_key, sizeof(mac_key));
    meshcore_keys_wipe(plain, sizeof(plain));
    *size = 3U + blocks * 16U;
    return ok;
}

/* ---- Raw packets ------------------------------------------------------------- */

bool meshcore_packet_parse(const uint8_t *raw, size_t size, meshcore_packet_t *out)
{
    if (raw == NULL || out == NULL || size < 2)
        return false;
    memset(out, 0, sizeof(*out));
    size_t i = 0;
    out->header = raw[i++];
    out->route = out->header & 0x03U;
    out->type = (uint8_t)((out->header >> 2) & 0x0FU);
    if (out->route == 0x00U || out->route == 0x03U) /* transport codes */
        i += 4;
    if (i >= size)
        return false;
    uint8_t path_len = raw[i++];
    out->hash_size = (uint8_t)((path_len >> 6) + 1U);
    out->hash_count = path_len & 63U;
    size_t path_bytes = (size_t)out->hash_size * out->hash_count;
    if (out->hash_size > 3 || path_bytes > MESHCORE_PACKET_MAX_PATH || i + path_bytes >= size)
        return false; /* MeshCore's isValidPathLen, and a payload must follow */
    out->path = raw + i;
    i += path_bytes;
    out->payload = raw + i;
    out->payload_size = size - i;
    return out->payload_size <= MESHCORE_PACKET_MAX_PAYLOAD;
}
