#include "meshcore_wifi_file.h"
#include "meshcore_i18n.h"
#include "meshcore_keys.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <string.h>

#define MAGIC "C5WF"
#define VERSION 1U
#define HEAD 5U /* magic + version */
#define RECORD (1U + MESHCORE_WIFI_SSID_SIZE + MESHCORE_WIFI_PASSWORD_SIZE)
#define PLAIN (MESHCORE_WIFI_KNOWN * RECORD)
#define FILE_SIZE (HEAD + PLAIN + MESHCORE_WIFI_FILE_OVERHEAD)

/* Records <-> bytes. A record must hold terminated strings to be taken. */
static void pack(const meshcore_wifi_memory_t *m, uint8_t *out)
{
    memset(out, 0, PLAIN);
    for (unsigned int i = 0; i < MESHCORE_WIFI_KNOWN; ++i) {
        uint8_t *r = out + i * RECORD;
        if (!m->set[i])
            continue;
        r[0] = 1;
        memcpy(r + 1, m->ssid[i], MESHCORE_WIFI_SSID_SIZE);
        memcpy(r + 1 + MESHCORE_WIFI_SSID_SIZE, m->password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    }
}

static bool unpack(const uint8_t *in, meshcore_wifi_memory_t *m)
{
    meshcore_wifi_memory_t got;
    memset(&got, 0, sizeof(got));
    for (unsigned int i = 0; i < MESHCORE_WIFI_KNOWN; ++i) {
        const uint8_t *r = in + i * RECORD;
        if (r[0] > 1)
            return false;
        if (r[0] == 0)
            continue;
        const char *ssid = (const char *)r + 1, *password = ssid + MESHCORE_WIFI_SSID_SIZE;
        size_t ssid_len = strnlen(ssid, MESHCORE_WIFI_SSID_SIZE), pass_len = strnlen(password, MESHCORE_WIFI_PASSWORD_SIZE);
        if (ssid_len == 0 || ssid_len >= MESHCORE_WIFI_SSID_SIZE || pass_len >= MESHCORE_WIFI_PASSWORD_SIZE)
            return false;
        memcpy(got.ssid[i], ssid, ssid_len + 1U);
        memcpy(got.password[i], password, pass_len + 1U);
        got.set[i] = true;
    }
    *m = got;
    meshcore_keys_wipe(&got, sizeof(got));
    return true;
}

meshcore_wifi_file_state_t meshcore_wifi_file_open(meshcore_wifi_file_t *f, const char *path,
                                                   const meshcore_wifi_cipher_t *cipher)
{
    if (f == NULL)
        return MESHCORE_WIFI_FILE_REFUSED;
    memset(f, 0, sizeof(*f));
    f->state = MESHCORE_WIFI_FILE_REFUSED;
    if (path == NULL || cipher == NULL || cipher->seal == NULL || cipher->open == NULL)
        return f->state;
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->cipher = *cipher;
    if (!meshcore_storage_is_file(f->path)) {
        f->state = MESHCORE_WIFI_FILE_EMPTY;
        return f->state;
    }
    static uint8_t raw[FILE_SIZE + 1U], plain[PLAIN];
    size_t size = 0;
    if (meshcore_storage_read(f->path, raw, sizeof(raw), &size) && size == FILE_SIZE &&
        memcmp(raw, MAGIC, 4) == 0 && raw[4] == VERSION &&
        f->cipher.open(f->cipher.context, raw + HEAD, size - HEAD, plain) && unpack(plain, &f->entries))
        f->state = MESHCORE_WIFI_FILE_READ;
    meshcore_keys_wipe(plain, sizeof(plain));
    meshcore_keys_wipe(raw, sizeof(raw));
    return f->state;
}

static bool write_out(meshcore_wifi_file_t *f)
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
    pack(&f->entries, plain);
    memcpy(raw, MAGIC, 4);
    raw[4] = VERSION;
    bool ok = f->cipher.seal(f->cipher.context, plain, PLAIN, raw + HEAD) &&
              meshcore_storage_write_atomic(f->path, raw, sizeof(raw));
    meshcore_keys_wipe(plain, sizeof(plain));
    meshcore_keys_wipe(raw, sizeof(raw));
    f->write_failed = !ok;
    if (ok)
        f->state = MESHCORE_WIFI_FILE_READ; /* a refused file is replaced only now, by a save */
    return ok;
}

bool meshcore_wifi_file_resave(meshcore_wifi_file_t *f) { return f != NULL && f->path[0] != '\0' && write_out(f); }

unsigned int meshcore_wifi_file_count(const meshcore_wifi_file_t *f)
{
    unsigned int n = 0;
    for (unsigned int i = 0; f != NULL && i < MESHCORE_WIFI_KNOWN; ++i)
        n += f->entries.set[i];
    return n;
}

static bool file_load(void *context, unsigned int i, char *ssid, char *password)
{
    meshcore_wifi_file_t *f = context;
    if (i >= MESHCORE_WIFI_KNOWN || !f->entries.set[i])
        return false;
    memcpy(ssid, f->entries.ssid[i], MESHCORE_WIFI_SSID_SIZE);
    memcpy(password, f->entries.password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    return true;
}

static bool file_save(void *context, unsigned int i, const char *ssid, const char *password)
{
    meshcore_wifi_file_t *f = context;
    if (i >= MESHCORE_WIFI_KNOWN || ssid == NULL || password == NULL || ssid[0] == '\0' ||
        strlen(ssid) >= MESHCORE_WIFI_SSID_SIZE || strlen(password) >= MESHCORE_WIFI_PASSWORD_SIZE)
        return false;
    meshcore_keys_wipe(f->entries.password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    memset(f->entries.ssid[i], 0, MESHCORE_WIFI_SSID_SIZE);
    memcpy(f->entries.ssid[i], ssid, strlen(ssid) + 1U);
    memcpy(f->entries.password[i], password, strlen(password) + 1U);
    f->entries.set[i] = true;
    return write_out(f);
}

static bool file_erase(void *context, unsigned int i)
{
    meshcore_wifi_file_t *f = context;
    if (i >= MESHCORE_WIFI_KNOWN)
        return false;
    meshcore_keys_wipe(f->entries.password[i], MESHCORE_WIFI_PASSWORD_SIZE);
    memset(f->entries.ssid[i], 0, MESHCORE_WIFI_SSID_SIZE);
    f->entries.set[i] = false;
    if (f->state != MESHCORE_WIFI_FILE_READ)
        return true; /* nothing of ours on the card to change */
    return write_out(f);
}

meshcore_wifi_store_t meshcore_wifi_file_store(meshcore_wifi_file_t *file)
{
    meshcore_wifi_store_t s = {N_("microSD card, encrypted for this Tab5"), true, file_load, file_save, file_erase,
                               file};
    return s;
}
