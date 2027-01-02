#include "meshcore_admin_file.h"
#include "meshcore_keys.h" /* meshcore_keys_wipe */
#include "meshcore_storage.h"
#include <stdio.h>
#include <string.h>

#define MAGIC "C5AD"
#define VERSION 1U
#define HEAD 5U
#define RECORD (1U + 6U + 4U + MESHCORE_ADMIN_PASSWORD_SIZE)
#define PLAIN (MESHCORE_ADMIN_FILE_RECORDS * RECORD)
#define FILE_SIZE (HEAD + PLAIN + MESHCORE_WIFI_FILE_OVERHEAD)

static bool valid_password(const char *p, size_t max)
{
    size_t n = strnlen(p, max);
    if (n == 0 || n >= MESHCORE_ADMIN_PASSWORD_SIZE)
        return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)p[i] < 0x20 || (unsigned char)p[i] > 0x7E)
            return false;
    return true;
}

static void pack(const meshcore_admin_file_t *f, uint8_t *out)
{
    memset(out, 0, PLAIN);
    for (unsigned int i = 0; i < MESHCORE_ADMIN_FILE_RECORDS; ++i) {
        const meshcore_admin_record_t *r = &f->records[i];
        uint8_t *o = out + i * RECORD;
        if (!r->used)
            continue;
        o[0] = 1;
        memcpy(o + 1, r->key, 6);
        o[7] = (uint8_t)r->seq, o[8] = (uint8_t)(r->seq >> 8), o[9] = (uint8_t)(r->seq >> 16),
        o[10] = (uint8_t)(r->seq >> 24);
        memcpy(o + 11, r->password, strnlen(r->password, MESHCORE_ADMIN_PASSWORD_SIZE - 1U));
    }
}

/* Taken only whole, each record as meshcore_admin_file_save allows it. */
static bool unpack(const uint8_t *in, meshcore_admin_file_t *f)
{
    static meshcore_admin_record_t got[MESHCORE_ADMIN_FILE_RECORDS];
    memset(got, 0, sizeof(got));
    uint32_t top = 0;
    bool ok = true;
    for (unsigned int i = 0; i < MESHCORE_ADMIN_FILE_RECORDS && ok; ++i) {
        const uint8_t *r = in + i * RECORD;
        if (r[0] > 1) {
            ok = false;
        } else if (r[0] == 1) {
            char pw[MESHCORE_ADMIN_PASSWORD_SIZE + 1U];
            memcpy(pw, r + 11, MESHCORE_ADMIN_PASSWORD_SIZE);
            pw[MESHCORE_ADMIN_PASSWORD_SIZE] = '\0';
            ok = valid_password(pw, sizeof(pw));
            if (ok) {
                got[i].used = true;
                memcpy(got[i].key, r + 1, 6);
                got[i].seq = (uint32_t)r[7] | (uint32_t)r[8] << 8 | (uint32_t)r[9] << 16 | (uint32_t)r[10] << 24;
                memcpy(got[i].password, pw, strlen(pw) + 1U);
                if (got[i].seq > top)
                    top = got[i].seq;
            }
            meshcore_keys_wipe(pw, sizeof(pw));
        }
    }
    if (ok) {
        meshcore_keys_wipe(f->records, sizeof(f->records));
        memcpy(f->records, got, sizeof(got));
        f->seq = top;
    }
    meshcore_keys_wipe(got, sizeof(got));
    return ok;
}

meshcore_admin_file_state_t meshcore_admin_file_open(meshcore_admin_file_t *f, const char *path,
                                                     const meshcore_wifi_cipher_t *cipher)
{
    if (f == NULL)
        return MESHCORE_ADMIN_FILE_REFUSED;
    meshcore_keys_wipe(f, sizeof(*f));
    f->state = MESHCORE_ADMIN_FILE_RAM;
    if (path == NULL || path[0] == '\0' || cipher == NULL || cipher->seal == NULL || cipher->open == NULL)
        return f->state;
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->cipher = *cipher;
    f->state = MESHCORE_ADMIN_FILE_REFUSED;
    if (!meshcore_storage_is_file(f->path)) {
        f->state = MESHCORE_ADMIN_FILE_EMPTY;
        return f->state;
    }
    static uint8_t raw[FILE_SIZE + 1U], plain[PLAIN];
    size_t size = 0;
    if (meshcore_storage_read(f->path, raw, sizeof(raw), &size) && size == FILE_SIZE && memcmp(raw, MAGIC, 4) == 0 &&
        raw[4] == VERSION && f->cipher.open(f->cipher.context, raw + HEAD, size - HEAD, plain) && unpack(plain, f))
        f->state = MESHCORE_ADMIN_FILE_READ;
    meshcore_keys_wipe(plain, sizeof(plain));
    meshcore_keys_wipe(raw, sizeof(raw));
    return f->state;
}

static bool write_out(meshcore_admin_file_t *f)
{
    if (f->state == MESHCORE_ADMIN_FILE_RAM)
        return true;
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
    pack(f, plain);
    memcpy(raw, MAGIC, 4);
    raw[4] = VERSION;
    bool ok = f->cipher.seal(f->cipher.context, plain, PLAIN, raw + HEAD) &&
              meshcore_storage_write_atomic(f->path, raw, sizeof(raw));
    meshcore_keys_wipe(plain, sizeof(plain));
    meshcore_keys_wipe(raw, sizeof(raw));
    f->write_failed = !ok;
    if (ok)
        f->state = MESHCORE_ADMIN_FILE_READ;
    return ok;
}

static meshcore_admin_record_t *find(meshcore_admin_file_t *f, const uint8_t key[6])
{
    for (unsigned int i = 0; i < MESHCORE_ADMIN_FILE_RECORDS; ++i)
        if (f->records[i].used && memcmp(f->records[i].key, key, 6) == 0)
            return &f->records[i];
    return NULL;
}

bool meshcore_admin_file_load(meshcore_admin_file_t *f, const uint8_t key[6], char out[MESHCORE_ADMIN_PASSWORD_SIZE])
{
    if (f == NULL || key == NULL || out == NULL)
        return false;
    const meshcore_admin_record_t *r = find(f, key);
    if (r == NULL)
        return false;
    memcpy(out, r->password, MESHCORE_ADMIN_PASSWORD_SIZE);
    return true;
}

bool meshcore_admin_file_save(meshcore_admin_file_t *f, const uint8_t key[6], const char *password)
{
    if (f == NULL || key == NULL || password == NULL || !valid_password(password, MESHCORE_ADMIN_PASSWORD_SIZE))
        return false;
    meshcore_admin_record_t *r = find(f, key);
    if (r != NULL && strcmp(r->password, password) == 0 && f->state != MESHCORE_ADMIN_FILE_REFUSED)
        return true; /* nothing new: no write for a login with the same password */
    if (r == NULL) {
        for (unsigned int i = 0; i < MESHCORE_ADMIN_FILE_RECORDS && r == NULL; ++i)
            if (!f->records[i].used)
                r = &f->records[i];
        for (unsigned int i = 0; r == NULL && i < MESHCORE_ADMIN_FILE_RECORDS; ++i) {
            meshcore_admin_record_t *oldest = &f->records[0];
            for (unsigned int k = 1; k < MESHCORE_ADMIN_FILE_RECORDS; ++k)
                if (f->records[k].seq < oldest->seq)
                    oldest = &f->records[k];
            r = oldest;
        }
    }
    meshcore_admin_record_t before = *r;
    uint32_t seq_before = f->seq;
    meshcore_keys_wipe(r, sizeof(*r));
    r->used = true;
    memcpy(r->key, key, 6);
    r->seq = ++f->seq;
    memcpy(r->password, password, strlen(password) + 1U);
    bool ok = write_out(f);
    if (!ok) { /* kept only once written: a failed write leaves things as they were */
        *r = before;
        f->seq = seq_before;
    }
    meshcore_keys_wipe(&before, sizeof(before));
    return ok;
}

bool meshcore_admin_file_forget(meshcore_admin_file_t *f, const uint8_t key[6])
{
    if (f == NULL || key == NULL)
        return false;
    meshcore_admin_record_t *r = find(f, key);
    if (r == NULL)
        return true;
    meshcore_keys_wipe(r, sizeof(*r));
    if (f->state != MESHCORE_ADMIN_FILE_READ)
        return true;
    return write_out(f);
}

unsigned int meshcore_admin_file_count(const meshcore_admin_file_t *f)
{
    unsigned int n = 0;
    for (unsigned int i = 0; f != NULL && i < MESHCORE_ADMIN_FILE_RECORDS; ++i)
        n += f->records[i].used;
    return n;
}

bool meshcore_admin_file_resave(meshcore_admin_file_t *f) { return f != NULL && write_out(f); }

static bool store_load(void *c, const uint8_t key[6], char out[MESHCORE_ADMIN_PASSWORD_SIZE])
{
    return meshcore_admin_file_load(c, key, out);
}
static bool store_save(void *c, const uint8_t key[6], const char *password)
{
    return meshcore_admin_file_save(c, key, password);
}
static bool store_forget(void *c, const uint8_t key[6]) { return meshcore_admin_file_forget(c, key); }

meshcore_admin_store_t meshcore_admin_file_store(meshcore_admin_file_t *f)
{
    meshcore_admin_store_t s = {store_load, store_save, store_forget, f,
                                f != NULL && f->state != MESHCORE_ADMIN_FILE_RAM};
    return s;
}
