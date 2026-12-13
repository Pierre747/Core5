/* Encrypted map keys file (core5/keys.bin): empty card, save, read back by
 * meshcore_keys_init after a "restart", sealed (no key in clear), erase,
 * wrong key, changed byte, damaged file, a record outside the key format,
 * resave with another cipher (the Tab5's chip key replacing the NVS one),
 * and a failed write that leaves the card and memory as they were. */
#define _GNU_SOURCE /* memmem */
#include "app/meshcore_keys_file.h"
#include "app/meshcore_storage.h"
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

static const char *const CARTO = "eyJhbGciOiJIUzI1NiJ9.carto_Key-0123";
static const char *const GEO = "0123456789abcdef0123456789abcdef";

int main(void)
{
    char root[] = "/tmp/meshcore-keysfile-XXXXXX", path[256], out[MESHCORE_KEY_MAX + 1];
    CHECK(mkdtemp(root) != NULL);
    snprintf(path, sizeof(path), "%s/core5/keys.bin", root);
    uint8_t key = 0x5C, other = 0x33;
    meshcore_wifi_cipher_t cipher = {seal, open_, &key}, wrong = {seal, open_, &other};
    static meshcore_keys_file_t f;
    static meshcore_keys_t keys;

    /* Empty card: nothing, then a key saved through meshcore_keys. */
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_EMPTY);
    meshcore_key_backend_t b = meshcore_keys_file_backend(&f);
    CHECK(b.persistent && strstr(b.description, "microSD") != NULL);
    meshcore_keys_init(&keys, &b, false);
    CHECK(!meshcore_keys_has(&keys, MESHCORE_KEY_CARTO));
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_CARTO, CARTO) == MESHCORE_KEY_SAVED);
    CHECK(meshcore_keys_save(&keys, MESHCORE_KEY_GEOAPIFY, GEO) == MESHCORE_KEY_SAVED);
    CHECK(f.state == MESHCORE_KEYS_FILE_READ && meshcore_keys_file_count(&f) == 2);

    /* Sealed: the card shows neither key. */
    static uint8_t raw[4096];
    size_t n = read_file(path, raw, sizeof(raw));
    CHECK(n > 5 && memcmp(raw, "C5KY", 4) == 0);
    CHECK(memmem(raw, n, "carto_Key", 9) == NULL && memmem(raw, n, "0123456789abcdef", 16) == NULL);

    /* "Restart": the file read again, the keys back in meshcore_keys. */
    meshcore_keys_deinit(&keys);
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_READ && meshcore_keys_file_count(&f) == 2);
    b = meshcore_keys_file_backend(&f);
    meshcore_keys_init(&keys, &b, false);
    CHECK(meshcore_keys_copy(&keys, MESHCORE_KEY_CARTO, out, sizeof(out)) && strcmp(out, CARTO) == 0);
    CHECK(meshcore_keys_copy(&keys, MESHCORE_KEY_GEOAPIFY, out, sizeof(out)) && strcmp(out, GEO) == 0);
    CHECK(meshcore_keys_info(&keys, MESHCORE_KEY_CARTO)->status == MESHCORE_KEY_SET); /* a restart proves nothing */

    /* Erase one: gone from the card too. */
    CHECK(meshcore_keys_erase(&keys, MESHCORE_KEY_GEOAPIFY));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_READ && meshcore_keys_file_count(&f) == 1);
    CHECK(!b.load(b.context, MESHCORE_KEY_GEOAPIFY, out, sizeof(out)));
    CHECK(b.load(b.context, MESHCORE_KEY_CARTO, out, sizeof(out)) && strcmp(out, CARTO) == 0);
    CHECK(!b.load(b.context, MESHCORE_KEY_CARTO, out, 8)); /* too small: refused, never cut */

    /* Another Tab5's key: refused, nothing loaded. */
    CHECK(meshcore_keys_file_open(&f, path, &wrong) == MESHCORE_KEYS_FILE_REFUSED && meshcore_keys_file_count(&f) == 0);
    CHECK(!b.load(b.context, MESHCORE_KEY_CARTO, out, sizeof(out)));

    /* Resave with another cipher: read with the old one, sealed with the new. */
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_READ);
    f.cipher = wrong;
    CHECK(meshcore_keys_file_resave(&f));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    CHECK(meshcore_keys_file_open(&f, path, &wrong) == MESHCORE_KEYS_FILE_READ && meshcore_keys_file_count(&f) == 1);
    f.cipher = cipher;
    CHECK(meshcore_keys_file_resave(&f));

    /* A changed byte, a cut file, a foreign file, an unknown version. */
    n = read_file(path, raw, sizeof(raw));
    raw[n / 2] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    raw[n / 2] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, raw, n - 1));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    raw[4] = 9;
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    raw[4] = 1;
    memcpy(raw, "C5WF", 4);
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    memcpy(raw, "C5KY", 4);
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_READ);

    /* A record outside the key format (a space inside) is refused whole. */
    meshcore_keys_file_t bad;
    CHECK(meshcore_keys_file_open(&bad, path, &cipher) == MESHCORE_KEYS_FILE_READ);
    memcpy(bad.keys.keys[MESHCORE_KEY_GEOAPIFY], "abcdefgh ijklmnopq", 19);
    bad.keys.set[MESHCORE_KEY_GEOAPIFY] = true;
    CHECK(meshcore_keys_file_resave(&bad));
    CHECK(meshcore_keys_file_open(&bad, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED && meshcore_keys_file_count(&bad) == 0);
    meshcore_keys_wipe(&bad, sizeof(bad));
    /* A refused file is replaced by the next save only. */
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    b = meshcore_keys_file_backend(&f);
    CHECK(b.erase(b.context, MESHCORE_KEY_CARTO) && meshcore_storage_is_file(path)); /* left as it is */
    CHECK(b.save(b.context, MESHCORE_KEY_CARTO, CARTO));
    CHECK(meshcore_keys_file_open(&f, path, &cipher) == MESHCORE_KEYS_FILE_READ && meshcore_keys_file_count(&f) == 1);

    /* A card that cannot be written: false, card and memory unchanged. */
    char blocked[300];
    snprintf(blocked, sizeof(blocked), "%s/locked", root);
    CHECK(mkdir(blocked, 0500) == 0);
    char locked_path[400];
    snprintf(locked_path, sizeof(locked_path), "%s/sub/keys.bin", blocked);
    meshcore_keys_file_t lf;
    CHECK(meshcore_keys_file_open(&lf, locked_path, &cipher) == MESHCORE_KEYS_FILE_EMPTY);
    meshcore_key_backend_t lb = meshcore_keys_file_backend(&lf);
    if (geteuid() != 0) { /* root writes anyway */
        CHECK(!lb.save(lb.context, MESHCORE_KEY_CARTO, CARTO) && lf.write_failed);
        CHECK(!lb.load(lb.context, MESHCORE_KEY_CARTO, out, sizeof(out)) && !meshcore_storage_is_file(locked_path));
    }

    /* Bad arguments. */
    CHECK(meshcore_keys_file_open(&f, NULL, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    CHECK(meshcore_keys_file_open(NULL, path, &cipher) == MESHCORE_KEYS_FILE_REFUSED);
    CHECK(!meshcore_keys_file_resave(NULL));

    meshcore_keys_deinit(&keys);
    CHECK(meshcore_storage_remove_tree(root));
    puts("keys file: empty, save, sealed, restart, erase, wrong key, resave, changed, cut, foreign, version, format, "
         "refused replaced, blocked passed");
    return 0;
}
