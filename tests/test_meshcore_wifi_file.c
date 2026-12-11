/* Encrypted Wi-Fi file: empty card, save, read back, forget, the card read
 * with another key, a changed byte, a damaged or foreign file, a missing
 * folder, an unwritable card, and no password in clear on the card. */
#define _GNU_SOURCE /* memmem */
#include "app/meshcore_storage.h"
#include "app/meshcore_wifi_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); } } while (0)

/* Fake cipher for the test: XOR with the key byte, a 12-byte "nonce" and a
 * 16-byte "tag" (sum of the clear bytes and the key). Enough to tell a wrong
 * key or a changed byte; the Tab5 uses AES-256-GCM. */
static bool seal(void *context, const uint8_t *in, size_t size, uint8_t *out)
{
    uint8_t key = *(const uint8_t *)context;
    uint32_t sum = key;
    memset(out, 0xA5, 12);
    for (size_t i = 0; i < size; ++i) {
        out[12 + i] = in[i] ^ key;
        sum = sum * 31U + in[i];
    }
    memset(out + 12 + size, 0, 16);
    memcpy(out + 12 + size, &sum, sizeof(sum));
    return true;
}

static bool open_(void *context, const uint8_t *in, size_t size, uint8_t *out)
{
    uint8_t key = *(const uint8_t *)context;
    if (size < MESHCORE_WIFI_FILE_OVERHEAD)
        return false;
    size_t n = size - MESHCORE_WIFI_FILE_OVERHEAD;
    uint32_t sum = key, tag;
    for (size_t i = 0; i < n; ++i) {
        out[i] = in[12 + i] ^ key;
        sum = sum * 31U + out[i];
    }
    memcpy(&tag, in + 12 + n, sizeof(tag));
    return tag == sum;
}

static size_t read_file(const char *path, uint8_t *buf, size_t cap)
{
    size_t n = 0;
    return meshcore_storage_read(path, buf, cap, &n) ? n : 0;
}

int main(void)
{
    char root[] = "/tmp/meshcore-wififile-XXXXXX", path[256], ssid[MESHCORE_WIFI_SSID_SIZE],
         pass[MESHCORE_WIFI_PASSWORD_SIZE];
    CHECK(mkdtemp(root) != NULL);
    snprintf(path, sizeof(path), "%s/core5/wifi.bin", root);
    uint8_t key = 0x5C, other = 0x33;
    meshcore_wifi_cipher_t cipher = {seal, open_, &key}, wrong = {seal, open_, &other};
    static meshcore_wifi_file_t f;

    /* No card file yet: empty; forgetting writes nothing. */
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_EMPTY);
    meshcore_wifi_store_t s = meshcore_wifi_file_store(&f);
    CHECK(s.persistent && strstr(s.description, "microSD") != NULL);
    CHECK(!s.load(s.context, 0, ssid, pass) && s.erase(s.context, 0) && !meshcore_storage_is_file(path));
    /* Save: the folder is made, nothing readable on the card. */
    CHECK(s.save(s.context, 0, "pierrot", "MotDePasse-Box-47") && meshcore_storage_is_file(path));
    CHECK(s.save(s.context, 3, "Café du Port", ""));
    static uint8_t raw[4096];
    size_t n = read_file(path, raw, sizeof(raw));
    CHECK(n > 0 && memcmp(raw, "C5WF", 4) == 0 && memmem(raw, n, "MotDePasse", 10) == NULL);
    CHECK(memmem(raw, n, "pierrot", 7) == NULL); /* network names are sealed too */
    /* Read back after a restart. */
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_READ);
    CHECK(s.load(s.context, 0, ssid, pass) && strcmp(ssid, "pierrot") == 0 && strcmp(pass, "MotDePasse-Box-47") == 0);
    CHECK(s.load(s.context, 3, ssid, pass) && strcmp(ssid, "Café du Port") == 0 && pass[0] == '\0');
    CHECK(!s.load(s.context, 1, ssid, pass) && !s.load(s.context, MESHCORE_WIFI_KNOWN, ssid, pass));
    /* Bad input refused, nothing written. */
    CHECK(!s.save(s.context, MESHCORE_WIFI_KNOWN, "x", "y") && !s.save(s.context, 1, "", "y"));
    char long_ssid[40];
    memset(long_ssid, 'S', sizeof(long_ssid) - 1U);
    long_ssid[sizeof(long_ssid) - 1U] = '\0';
    CHECK(!s.save(s.context, 1, long_ssid, "y"));
    /* Forget: rewritten without it. */
    CHECK(s.erase(s.context, 3));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_READ && !s.load(s.context, 3, ssid, pass));
    CHECK(meshcore_wifi_file_count(&f) == 1);
    /* 0.6.7: sealed again with another key (the chip's replacing the NVS one). */
    f.cipher = wrong;
    CHECK(meshcore_wifi_file_resave(&f));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_REFUSED && meshcore_wifi_file_count(&f) == 0);
    CHECK(meshcore_wifi_file_open(&f, path, &wrong) == MESHCORE_WIFI_FILE_READ && meshcore_wifi_file_count(&f) == 1);
    f.cipher = cipher;
    CHECK(meshcore_wifi_file_resave(&f) && !meshcore_wifi_file_resave(NULL));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_READ);

    /* Another Tab5's key, a changed byte, a cut file, a foreign file: refused,
     * left untouched by a forget, replaced only by a save. */
    n = read_file(path, raw, sizeof(raw));
    CHECK(meshcore_wifi_file_open(&f, path, &wrong) == MESHCORE_WIFI_FILE_REFUSED && !s.load(s.context, 0, ssid, pass));
    CHECK(s.erase(s.context, 0) && read_file(path, raw + 2048, 2048) == n && memcmp(raw, raw + 2048, n) == 0);
    raw[100] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_REFUSED);
    raw[100] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, raw, n - 1U));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_REFUSED);
    CHECK(meshcore_storage_write_atomic(path, "hello", 5));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_REFUSED);
    raw[4] = 9; /* future version */
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_REFUSED);
    CHECK(s.save(s.context, 2, "Nouveau", "12345678"));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_READ);
    CHECK(s.load(s.context, 2, ssid, pass) && strcmp(pass, "12345678") == 0 && !s.load(s.context, 0, ssid, pass));

    /* A card that cannot be written: the save fails and says so. */
    snprintf(path, sizeof(path), "%s/blocked/wifi.bin", root);
    char blocked[256];
    snprintf(blocked, sizeof(blocked), "%s/blocked", root);
    CHECK(meshcore_storage_write_atomic(blocked, "file, not a folder", 18));
    CHECK(meshcore_wifi_file_open(&f, path, &cipher) == MESHCORE_WIFI_FILE_EMPTY);
    CHECK(!s.save(s.context, 0, "x", "12345678") && f.write_failed);
    /* Bad arguments. */
    CHECK(meshcore_wifi_file_open(&f, NULL, &cipher) == MESHCORE_WIFI_FILE_REFUSED);
    CHECK(meshcore_wifi_file_open(NULL, path, &cipher) == MESHCORE_WIFI_FILE_REFUSED);

    CHECK(meshcore_storage_remove_tree(root));
    puts("Wi-Fi file: empty, save, sealed, read back, forget, wrong key, changed, cut, foreign, version, blocked passed");
    return EXIT_SUCCESS;
}
