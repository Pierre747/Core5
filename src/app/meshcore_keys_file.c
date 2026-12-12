#include "meshcore_keys_file.h"
#include "meshcore_i18n.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <string.h>

#define MAGIC "C5KY"
#define VERSION 1U
#define HEAD 5U /* magic + version */
#define RECORD (1U + MESHCORE_KEY_MAX + 1U)
#define PLAIN (MESHCORE_KEY_COUNT * RECORD)
#define FILE_SIZE (HEAD + PLAIN + MESHCORE_WIFI_FILE_OVERHEAD)

static bool allowed(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
           c == '-';
}

static void pack(const meshcore_keys_memory_t *m, uint8_t *out)
{
    memset(out, 0, PLAIN);
    for (unsigned int i = 0; i < MESHCORE_KEY_COUNT; ++i) {
        uint8_t *r = out + i * RECORD;
        if (!m->set[i])
            continue;
        r[0] = 1;
        memcpy(r + 1, m->keys[i], strnlen(m->keys[i], MESHCORE_KEY_MAX));
    }
}

/* A record is taken only whole and in the format meshcore_keys_save allows. */
static bool unpack(const uint8_t *in, meshcore_keys_memory_t *m)
{
    meshcore_keys_memory_t got;
    memset(&got, 0, sizeof(got));
    bool ok = true;
    for (unsigned int i = 0; i < MESHCORE_KEY_COUNT && ok; ++i) {
        const uint8_t *r = in + i * RECORD;
        if (r[0] > 1) {
            ok = false;
        } else if (r[0] == 1) {
            const char *key = (const char *)r + 1;
            size_t n = strnlen(key, MESHCORE_KEY_MAX + 1U);
            ok = n >= MESHCORE_KEY_MIN && n <= MESHCORE_KEY_MAX;
            for (size_t c = 0; c < n && ok; ++c)
                ok = allowed(key[c]);
            if (ok) {
                memcpy(got.keys[i], key, n + 1U);
                got.set[i] = true;
            }
        }
    }
    if (ok) {
        meshcore_keys_wipe(m, sizeof(*m));
        *m = got;
    }
    meshcore_keys_wipe(&got, sizeof(got));
    return ok;
}

meshcore_keys_file_state_t meshcore_keys_file_open(meshcore_keys_file_t *f, const char *path,
                                                   const meshcore_wifi_cipher_t *cipher)
{
    if (f == NULL)
        return MESHCORE_KEYS_FILE_REFUSED;
    meshcore_keys_wipe(f, sizeof(*f));
    f->state = MESHCORE_KEYS_FILE_REFUSED;
    if (path == NULL || cipher == NULL || cipher->seal == NULL || cipher->open == NULL)
        return f->state;
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->cipher = *cipher;
    if (!meshcore_storage_is_file(f->path)) {
        f->state = MESHCORE_KEYS_FILE_EMPTY;
        return f->state;
    }
    static uint8_t raw[FILE_SIZE + 1U], plain[PLAIN];
    size_t size = 0;
    if (meshcore_storage_read(f->path, raw, sizeof(raw), &size) && size == FILE_SIZE && memcmp(raw, MAGIC, 4) == 0 &&
        raw[4] == VERSION && f->cipher.open(f->cipher.context, raw + HEAD, size - HEAD, plain) &&
        unpack(plain, &f->keys))
        f->state = MESHCORE_KEYS_FILE_READ;
    meshcore_keys_wipe(plain, sizeof(plain));
    meshcore_keys_wipe(raw, sizeof(raw));
    return f->state;
}

static bool write_out(meshcore_keys_file_t *f)
{
    static uint8_t plain[PLAIN], raw[FILE_SIZE];
    char dir[sizeof(f->path)];
    snprintf(dir, sizeof(dir), "%s", f->path);
    char *slash = strrchr(dir, '/');
    if (slash != NULL && slash != dir) {
        *slash = '\0';
        if (!meshcore_storage_make_dirs(dir)) {
            f->write_failed = true;
            return false;
        }
    }
    pack(&f->keys, plain);
    memcpy(raw, MAGIC, 4);
    raw[4] = VERSION;
    bool ok = f->cipher.seal != NULL && f->cipher.seal(f->cipher.context, plain, PLAIN, raw + HEAD) &&
              meshcore_storage_write_atomic(f->path, raw, sizeof(raw));
    meshcore_keys_wipe(plain, sizeof(plain));
    meshcore_keys_wipe(raw, sizeof(raw));
    f->write_failed = !ok;
    if (ok)
        f->state = MESHCORE_KEYS_FILE_READ; /* a refused file is replaced only now, by a save */
    return ok;
}

bool meshcore_keys_file_resave(meshcore_keys_file_t *f) { return f != NULL && f->path[0] != '\0' && write_out(f); }

unsigned int meshcore_keys_file_count(const meshcore_keys_file_t *f)
{
    unsigned int n = 0;
    for (unsigned int i = 0; f != NULL && i < MESHCORE_KEY_COUNT; ++i)
        n += f->keys.set[i];
    return n;
}

static bool file_load(void *context, meshcore_key_id_t id, char *out, size_t capacity)
{
    meshcore_keys_file_t *f = context;
    if ((unsigned int)id >= MESHCORE_KEY_COUNT || !f->keys.set[id] || out == NULL)
        return false;
    size_t n = strnlen(f->keys.keys[id], MESHCORE_KEY_MAX);
    if (n + 1U > capacity)
        return false;
    memcpy(out, f->keys.keys[id], n + 1U);
    return true;
}

static bool file_save(void *context, meshcore_key_id_t id, const char *key)
{
    meshcore_keys_file_t *f = context;
    if ((unsigned int)id >= MESHCORE_KEY_COUNT || key == NULL || strlen(key) > MESHCORE_KEY_MAX)
        return false;
    /* Kept only once on the card: a failed write leaves things as they were. */
    char before[MESHCORE_KEY_MAX + 1];
    bool was_set = f->keys.set[id];
    memcpy(before, f->keys.keys[id], sizeof(before));
    meshcore_keys_wipe(f->keys.keys[id], sizeof(f->keys.keys[id]));
    memcpy(f->keys.keys[id], key, strlen(key) + 1U);
    f->keys.set[id] = true;
    bool ok = write_out(f);
    if (!ok) {
        memcpy(f->keys.keys[id], before, sizeof(before));
        f->keys.set[id] = was_set;
    }
    meshcore_keys_wipe(before, sizeof(before));
    return ok;
}

static bool file_erase(void *context, meshcore_key_id_t id)
{
    meshcore_keys_file_t *f = context;
    if ((unsigned int)id >= MESHCORE_KEY_COUNT)
        return false;
    meshcore_keys_wipe(f->keys.keys[id], sizeof(f->keys.keys[id]));
    f->keys.set[id] = false;
    if (f->state != MESHCORE_KEYS_FILE_READ)
        return true; /* nothing of ours on the card to change */
    return write_out(f);
}

meshcore_key_backend_t meshcore_keys_file_backend(meshcore_keys_file_t *file)
{
    meshcore_key_backend_t b = {N_("microSD card, encrypted for this Tab5"), true, file_load, file_save, file_erase,
                                file};
    return b;
}
