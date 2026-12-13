/* MeshCore packets (src/app/meshcore_packet.c): AES-128 (FIPS-197 C.1),
 * HMAC-SHA256 (RFC 4231 cases 1 and 2), channel text payloads checked
 * against an independent reference (Python cryptography: AES-ECB, hmac,
 * hashlib), and raw receive-log packets (flood, transport, path sizes,
 * malformed). */
#include "app/meshcore_packet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); } } while (0)

static size_t hex(const char *h, uint8_t *out, size_t cap)
{
    size_t n = 0;
    for (; h[0] && h[1] && n < cap; h += 2) {
        unsigned int v;
        CHECK(sscanf(h, "%2x", &v) == 1);
        out[n++] = (uint8_t)v;
    }
    return n;
}

static void test_aes_hmac(void)
{
    uint8_t key[16], pt[16], want[16], got[16];
    hex("000102030405060708090a0b0c0d0e0f", key, 16);
    hex("00112233445566778899aabbccddeeff", pt, 16);
    hex("69c4e0d86a7b0430d8cdb78070b4c55a", want, 16);
    meshcore_aes128_encrypt(key, pt, got);
    CHECK(memcmp(got, want, 16) == 0);
    uint8_t mac[32], ref[32];
    CHECK(meshcore_hmac_sha256((const uint8_t *)"Jefe", 4, (const uint8_t *)"what do ya want for nothing?", 28, mac, 32));
    hex("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", ref, 32);
    CHECK(memcmp(mac, ref, 32) == 0);
    uint8_t k1[20];
    memset(k1, 0x0b, sizeof(k1));
    CHECK(meshcore_hmac_sha256(k1, sizeof(k1), (const uint8_t *)"Hi There", 8, mac, 2));
    hex("b034", ref, 2);
    CHECK(memcmp(mac, ref, 2) == 0); /* truncated, as MeshCore's 2-byte MAC */
    CHECK(!meshcore_hmac_sha256(k1, sizeof(k1), NULL, 4, mac, 2) && !meshcore_hmac_sha256(k1, 20, k1, 4, mac, 33));
}

static void test_channel_text(void)
{
    static const struct {
        const char *secret;
        uint32_t ts;
        const char *name;
        int text_kind; /* 0: given, 1: 200 'x' */
        const char *text;
        const char *payload;
    } cases[] = {
        {"8b3387e9c5cdea6ac9e5edbaa115cd72", 1796961086U, "Tab 5 \xF0\x9F\x92\xBB", 0, "Salut le r\xC3\xA9seau",
         "115b59f4cee7fa452ba9e29da16735c8590e8a797f30a336c2534bd12471d6d33237ae7c3b8d04f5cbacd541e7043b076c292f"},
        {"000102030405060708090a0b0c0d0e0f", 0U, "A", 0, "", "be325cad7d9d043276f75739274ae6d383858b"},
        {"00112233445566778899aabbccddeeff", 0xDEADBEEFU, "Pierre", 1, NULL,
         "a8d39f7ce7e0b2f0655a565b8376e43d570e3636726d02b43c8c3d72fb5985e660ecb436726d02b43c8c3d72fb5985e660ecb436"
         "726d02b43c8c3d72fb5985e660ecb436726d02b43c8c3d72fb5985e660ecb436726d02b43c8c3d72fb5985e660ecb436726d02b43c"
         "8c3d72fb5985e660ecb436726d02b43c8c3d72fb5985e660ecb436726d02b43c8c3d72fb5985e660ecb436726d02b43c8c3d72fb59"
         "85e660ecb43770bef97078f2a72adf8d743e2e7cb5"},
    };
    char longtext[201];
    memset(longtext, 'x', 200);
    longtext[200] = '\0';
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        uint8_t secret[16], want[MESHCORE_PACKET_MAX_PAYLOAD], got[MESHCORE_PACKET_MAX_PAYLOAD];
        hex(cases[i].secret, secret, 16);
        size_t wn = hex(cases[i].payload, want, sizeof(want)), gn = 0;
        CHECK(meshcore_packet_channel_text(secret, cases[i].ts, cases[i].name,
                                           cases[i].text_kind ? longtext : cases[i].text, got, &gn));
        CHECK(gn == wn && memcmp(got, want, wn) == 0);
    }
    uint8_t s[16] = {0}, out[MESHCORE_PACKET_MAX_PAYLOAD];
    size_t n;
    CHECK(!meshcore_packet_channel_text(NULL, 0, "a", "b", out, &n) && !meshcore_packet_channel_text(s, 0, NULL, "b", out, &n));
    char longname[200];
    memset(longname, 'n', sizeof(longname) - 1);
    longname[sizeof(longname) - 1] = '\0';
    CHECK(!meshcore_packet_channel_text(s, 0, longname, "b", out, &n)); /* never past the buffer */
}

static void test_parse(void)
{
    meshcore_packet_t p;
    /* Flood GRP_TXT (header 0x15) through two repeaters 0xA1 0xB2. */
    const uint8_t flood[] = {0x15, 0x02, 0xA1, 0xB2, 0x11, 0x22, 0x33};
    CHECK(meshcore_packet_parse(flood, sizeof(flood), &p));
    CHECK(p.type == MESHCORE_PACKET_TYPE_GRP_TXT && p.route == 1 && p.hash_size == 1 && p.hash_count == 2);
    CHECK(p.path[0] == 0xA1 && p.path[1] == 0xB2 && p.payload_size == 3 && p.payload[0] == 0x11);
    /* Transport flood (route 0): 4 bytes of transport codes first. */
    const uint8_t transport[] = {0x14, 1, 2, 3, 4, 0x01, 0xC3, 0x99};
    CHECK(meshcore_packet_parse(transport, sizeof(transport), &p) && p.route == 0 && p.hash_count == 1 &&
          p.path[0] == 0xC3 && p.payload_size == 1 && p.payload[0] == 0x99);
    /* 2-byte hashes (bits 6-7 = 1): two repeaters, four bytes. */
    const uint8_t wide[] = {0x15, 0x42, 1, 2, 3, 4, 0x55};
    CHECK(meshcore_packet_parse(wide, sizeof(wide), &p) && p.hash_size == 2 && p.hash_count == 2 && p.payload[0] == 0x55);
    /* No path: heard straight from the sender. */
    const uint8_t direct[] = {0x15, 0x00, 0x77};
    CHECK(meshcore_packet_parse(direct, sizeof(direct), &p) && p.hash_count == 0 && p.payload_size == 1);
    /* Malformed: reserved hash size, path past the end, no payload, too short. */
    const uint8_t reserved[] = {0x15, 0xC1, 1, 2, 3, 4, 5};
    const uint8_t cut[] = {0x15, 0x05, 1, 2};
    const uint8_t empty[] = {0x15, 0x01, 0xA1};
    CHECK(!meshcore_packet_parse(reserved, sizeof(reserved), &p) && !meshcore_packet_parse(cut, sizeof(cut), &p) &&
          !meshcore_packet_parse(empty, sizeof(empty), &p) && !meshcore_packet_parse(flood, 1, &p) &&
          !meshcore_packet_parse(NULL, 4, &p));
    const uint8_t transport_cut[] = {0x14, 1, 2, 3};
    CHECK(!meshcore_packet_parse(transport_cut, sizeof(transport_cut), &p));
}

int main(void)
{
    test_aes_hmac();
    test_channel_text();
    test_parse();
    puts("packets: AES-128, HMAC-SHA256, channel texts (reference vectors), raw packets passed");
    return 0;
}
