/* 1.2.0: admin passwords per node (core5/admin.bin): empty, save, read back
 * after a "restart", sealed (no password in clear), same password not
 * rewritten, wrong key, changed byte, oldest node replaced when full,
 * forget, refused passwords, RAM only without a path. */
#define _GNU_SOURCE /* memmem */
#include "app/meshcore_admin_file.h"
#include "app/meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); } } while (0)

/* Fake cipher (as in test_meshcore_keys_file): XOR, 12-byte nonce, 16-byte tag. */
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
    char root[] = "/tmp/meshcore-adminfile-XXXXXX", path[256], out[MESHCORE_ADMIN_PASSWORD_SIZE];
    CHECK(mkdtemp(root) != NULL);
    snprintf(path, sizeof(path), "%s/core5/admin.bin", root);
    uint8_t k1 = 0x3C, k2 = 0x77;
    meshcore_wifi_cipher_t c1 = {seal, open_, &k1}, c2 = {seal, open_, &k2};
    static meshcore_admin_file_t f;
    const uint8_t relay[6] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15}, other[6] = {0xAA, 1, 2, 3, 4, 5};

    /* Empty, then a save: the file appears, sealed. */
    CHECK(meshcore_admin_file_open(&f, path, &c1) == MESHCORE_ADMIN_FILE_EMPTY);
    CHECK(!meshcore_admin_file_load(&f, relay, out));
    meshcore_admin_store_t store = meshcore_admin_file_store(&f);
    CHECK(store.persistent);
    CHECK(store.save(store.context, relay, "Root-42!"));
    CHECK(meshcore_storage_is_file(path));
    static uint8_t raw[2048];
    size_t n = read_file(path, raw, sizeof(raw));
    CHECK(n > 5 && memcmp(raw, "C5AD", 4) == 0 && memmem(raw, n, "Root-42!", 8) == NULL);
    /* Restart: read back. */
    CHECK(meshcore_admin_file_open(&f, path, &c1) == MESHCORE_ADMIN_FILE_READ);
    CHECK(meshcore_admin_file_count(&f) == 1 && meshcore_admin_file_load(&f, relay, out) && strcmp(out, "Root-42!") == 0);
    /* The same password again: nothing written. */
    struct stat before, after;
    CHECK(stat(path, &before) == 0);
    CHECK(unlink(path) == 0);
    CHECK(meshcore_admin_file_save(&f, relay, "Root-42!") && !meshcore_storage_is_file(path));
    CHECK(meshcore_admin_file_save(&f, relay, "other") && meshcore_storage_is_file(path));
    CHECK(stat(path, &after) == 0);
    /* Refused passwords. */
    CHECK(!meshcore_admin_file_save(&f, relay, "") && !meshcore_admin_file_save(&f, relay, "sixteen-chars-xx") &&
          !meshcore_admin_file_save(&f, relay, "tab\there"));
    CHECK(meshcore_admin_file_load(&f, relay, out) && strcmp(out, "other") == 0);
    /* Another Tab5's key, or a changed byte: refused, nothing read, the file left. */
    CHECK(meshcore_admin_file_open(&f, path, &c2) == MESHCORE_ADMIN_FILE_REFUSED && meshcore_admin_file_count(&f) == 0);
    n = read_file(path, raw, sizeof(raw));
    raw[40] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_admin_file_open(&f, path, &c1) == MESHCORE_ADMIN_FILE_REFUSED);
    raw[40] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, raw, n));
    CHECK(meshcore_admin_file_open(&f, path, &c1) == MESHCORE_ADMIN_FILE_READ);
    /* Full: the node used longest ago leaves. The relay, used again, stays. */
    for (uint8_t i = 0; i < MESHCORE_ADMIN_FILE_RECORDS - 1U; ++i) {
        uint8_t key[6] = {0x50, i, 0, 0, 0, 0};
        CHECK(meshcore_admin_file_save(&f, key, "pw"));
    }
    CHECK(meshcore_admin_file_count(&f) == MESHCORE_ADMIN_FILE_RECORDS);
    CHECK(meshcore_admin_file_save(&f, relay, "newer"));
    CHECK(meshcore_admin_file_save(&f, other, "x1"));
    const uint8_t first[6] = {0x50, 0, 0, 0, 0, 0};
    CHECK(meshcore_admin_file_count(&f) == MESHCORE_ADMIN_FILE_RECORDS && !meshcore_admin_file_load(&f, first, out) &&
          meshcore_admin_file_load(&f, relay, out) && strcmp(out, "newer") == 0);
    CHECK(meshcore_admin_file_open(&f, path, &c1) == MESHCORE_ADMIN_FILE_READ);
    CHECK(meshcore_admin_file_load(&f, other, out) && strcmp(out, "x1") == 0);
    /* Forget: gone after a restart too. */
    CHECK(meshcore_admin_file_forget(&f, relay) && !meshcore_admin_file_load(&f, relay, out));
    CHECK(meshcore_admin_file_open(&f, path, &c1) == MESHCORE_ADMIN_FILE_READ && !meshcore_admin_file_load(&f, relay, out));
    /* Resave with another cipher. */
    f.cipher = c2;
    CHECK(meshcore_admin_file_resave(&f));
    CHECK(meshcore_admin_file_open(&f, path, &c2) == MESHCORE_ADMIN_FILE_READ && meshcore_admin_file_count(&f) == 15);
    /* No path: RAM only, nothing written. */
    CHECK(meshcore_admin_file_open(&f, NULL, NULL) == MESHCORE_ADMIN_FILE_RAM);
    store = meshcore_admin_file_store(&f);
    CHECK(!store.persistent && store.save(store.context, relay, "ram") && store.load(store.context, relay, out) &&
          strcmp(out, "ram") == 0);
    CHECK(store.forget(store.context, relay) && !store.load(store.context, relay, out));

    CHECK(meshcore_storage_remove_tree(root));
    puts("meshcore_admin_file: ok");
    return 0;
}
