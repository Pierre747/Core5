#include "meshcore_backup.h"
#include <dirent.h>
#include "meshcore_storage.h"
#include "meshcore_version.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAGIC "# CORE5 sauvegarde v1"

size_t meshcore_backup_compose(const meshcore_backup_t *b, char *out, size_t size)
{
    if (b == NULL || out == NULL || size == 0)
        return 0;
    char prefs[1024];
    if (meshcore_prefs_write(&b->prefs, prefs, sizeof(prefs)) == 0)
        return 0;
    char map[512];
    if (meshcore_map_config_write(&b->map, map, sizeof(map)) == 0)
        return 0;
    int n = snprintf(out, size,
                     ""
                     MAGIC
                     " (CORE5 %s)\n# No API key, no Wi-Fi password, no channel key in this file.\n[prefs]\n%s[map]\n%s",
                     MESHCORE_CORE5_VERSION, prefs, map);
    if (n < 0 || (size_t)n >= size)
        goto full;
    if (b->has_autoadd) {
        int k = snprintf(out + n, size - (size_t)n, "[mesh]\nautoadd_manual=%d\nautoadd_config=%u\nautoadd_max_hops=%u\n",
                         b->autoadd.manual, b->autoadd.config, b->autoadd.max_hops);
        if (k < 0 || (size_t)k >= size - (size_t)n)
            goto full;
        n += k;
    }
    if (b->has_names) { /* 0.9.44 */
        int k = snprintf(out + n, size - (size_t)n, "[names]\n");
        if (k < 0 || (size_t)k >= size - (size_t)n)
            goto full;
        n += k;
        for (size_t i = 0; i < b->name_count && i < MESHCORE_MODEL_MAX_ALIASES; ++i) {
            const meshcore_alias_t *a = &b->names[i];
            k = snprintf(out + n, size - (size_t)n, "name=%02x%02x%02x%02x%02x%02x %s\n", a->key[0], a->key[1], a->key[2],
                         a->key[3], a->key[4], a->key[5], a->name);
            if (k < 0 || (size_t)k >= size - (size_t)n)
                goto full;
            n += k;
        }
    }
    if (b->has_replies) { /* 0.9.44 */
        int k = snprintf(out + n, size - (size_t)n, "[replies]\n");
        if (k < 0 || (size_t)k >= size - (size_t)n)
            goto full;
        n += k;
        for (size_t i = 0; i < b->reply_count && i < MESHCORE_QUICK_REPLIES_MAX; ++i) {
            k = snprintf(out + n, size - (size_t)n, "reply=%s\n", b->replies[i]);
            if (k < 0 || (size_t)k >= size - (size_t)n)
                goto full;
            n += k;
        }
    }
    return (size_t)n;
full:
    out[0] = '\0';
    return 0;
}

static bool uint_value(const char *v, unsigned int max, unsigned int *out)
{
    if (v[0] < '0' || v[0] > '9' || strlen(v) > 6)
        return false;
    char *end = NULL;
    unsigned long x = strtoul(v, &end, 10);
    if (*end != '\0' || x > max)
        return false;
    *out = (unsigned int)x;
    return true;
}

static bool flag_value(const char *v, bool *out)
{
    if (strcmp(v, "0") != 0 && strcmp(v, "1") != 0)
        return false;
    *out = v[0] == '1';
    return true;
}

static void mesh_line(meshcore_backup_t *b, const char *k, const char *v)
{
    unsigned int u;
    bool f;
    if (strcmp(k, "autoadd_manual") == 0 && flag_value(v, &f)) {
        b->autoadd.manual = f;
        b->has_autoadd = true;
    } else if (strcmp(k, "autoadd_config") == 0 && uint_value(v, 255, &u) &&
               (u & ~(unsigned int)(MESHCORE_AUTOADD_OVERWRITE_OLDEST | MESHCORE_AUTOADD_ALL_TYPES)) == 0) {
        b->autoadd.config = (uint8_t)u;
        b->has_autoadd = true;
    } else if (strcmp(k, "autoadd_max_hops") == 0 && uint_value(v, 64, &u)) {
        b->autoadd.max_hops = (uint8_t)u;
        b->has_autoadd = true;
    }
}

static int hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* "name=<12 hex> <name>": a name given by the user (0.9.44). */
static void name_line(meshcore_backup_t *b, const char *k, const char *v)
{
    if (strcmp(k, "name") != 0 || b->name_count >= MESHCORE_MODEL_MAX_ALIASES ||
        strlen(v) < 2U * MESHCORE_MODEL_KEY_PREFIX + 2U || v[2U * MESHCORE_MODEL_KEY_PREFIX] != ' ')
        return;
    meshcore_alias_t a;
    memset(&a, 0, sizeof(a));
    for (size_t i = 0; i < MESHCORE_MODEL_KEY_PREFIX; ++i) {
        int hi = hex_digit(v[2 * i]), lo = hex_digit(v[2 * i + 1]);
        if (hi < 0 || lo < 0)
            return;
        a.key[i] = (uint8_t)(hi * 16 + lo);
    }
    const char *name = v + 2U * MESHCORE_MODEL_KEY_PREFIX + 1U;
    size_t len = strlen(name);
    if (len == 0 || len >= sizeof(a.name) || !meshcore_model_name_valid(name))
        return;
    for (const unsigned char *p = (const unsigned char *)name; *p != '\0'; ++p)
        if (*p < 0x20U || *p == 0x7FU)
            return;
    memcpy(a.name, name, len + 1U);
    b->names[b->name_count++] = a;
}

bool meshcore_backup_parse(const char *text, meshcore_backup_t *b, unsigned int *sections)
{
    if (sections != NULL)
        *sections = 0;
    if (text == NULL || b == NULL || strncmp(text, MAGIC, strlen(MAGIC)) != 0 || strlen(text) > MESHCORE_BACKUP_MAX)
        return false;
    enum { NONE, PREFS, MAP, MESH, NAMES, REPLIES } section = NONE;
    char prefs[2048]; /* the [prefs] lines (about 1 KB written) */
    size_t prefs_len = 0;
    unsigned int found = 0;
    while (*text != '\0') {
        const char *eol = strchr(text, '\n');
        size_t len = eol ? (size_t)(eol - text) : strlen(text);
        char line[160];
        if (len < sizeof(line)) {
            memcpy(line, text, len);
            line[len] = '\0';
            if (len > 0 && line[len - 1] == '\r')
                line[--len] = '\0';
            if (strcmp(line, "[prefs]") == 0)
                section = PREFS, ++found;
            else if (strcmp(line, "[map]") == 0)
                section = MAP, ++found;
            else if (strcmp(line, "[mesh]") == 0)
                section = MESH, ++found;
            else if (strcmp(line, "[replies]") == 0) {
                section = REPLIES, ++found;
                b->has_replies = true;
                b->reply_count = 0;
            } else if (strcmp(line, "[names]") == 0) {
                section = NAMES, ++found;
                b->has_names = true;
                b->name_count = 0;
            }
            else if (line[0] != '#' && line[0] != '\0') {
                char *eq = strchr(line, '=');
                if (section == PREFS && prefs_len + len + 2 < sizeof(prefs)) {
                    memcpy(prefs + prefs_len, line, len);
                    prefs_len += len;
                    prefs[prefs_len++] = '\n';
                } else if (eq != NULL) {
                    *eq = '\0';
                    if (section == MAP)
                        (void)meshcore_map_config_set(&b->map, line, eq + 1);
                    else if (section == MESH)
                        mesh_line(b, line, eq + 1);
                    else if (section == NAMES)
                        name_line(b, line, eq + 1);
                    else if (section == REPLIES && strcmp(line, "reply") == 0 &&
                             b->reply_count < MESHCORE_QUICK_REPLIES_MAX &&
                             meshcore_quick_replies_clean(eq + 1, b->replies[b->reply_count]))
                        ++b->reply_count;
                }
            }
        }
        text += len;
        if (*text == '\r')
            ++text;
        if (*text == '\n')
            ++text;
    }
    prefs[prefs_len] = '\0';
    meshcore_prefs_read(&b->prefs, prefs);
    meshcore_map_config_sanitize(&b->map);
    if (sections != NULL)
        *sections = found;
    return true;
}

/* core5-backup-NNN.txt since 0.9.9; core5-sauvegarde-NNN.txt before, still
 * read and counted (one numbering for both). */
static bool path_of(const char *dir, unsigned int n, bool older, char *out, size_t size)
{
    int k = snprintf(out, size, older ? "%s/core5-sauvegarde-%03u.txt" : "%s/core5-backup-%03u.txt", dir, n);
    return k > 0 && (size_t)k < size;
}

/* One listing of the folder, not up to 1998 stat() calls (0.9.12: with the
 * microSD pulled out, each failed after a timeout and Options froze for a
 * minute). The highest NNN of either name; 0: none; -1: no folder. */
static int highest(const char *dir, bool *older)
{
    DIR *d = opendir(dir);
    if (d == NULL)
        return -1;
    int best = 0;
    *older = false;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        unsigned int n = 0;
        char tail[8];
        bool old = false;
        if (sscanf(e->d_name, "core5-backup-%3u%7s", &n, tail) != 2 &&
            !(old = sscanf(e->d_name, "core5-sauvegarde-%3u%7s", &n, tail) == 2))
            continue;
        if (strcmp(tail, ".txt") != 0 || n < 1 || n > 999)
            continue;
        if ((int)n > best || ((int)n == best && !old)) {
            best = (int)n;
            *older = old;
        }
    }
    closedir(d);
    return best;
}

bool meshcore_backup_next_path(const char *dir, char *out, size_t size)
{
    if (dir == NULL || out == NULL)
        return false;
    bool older = false;
    int n = highest(dir, &older);
    n = n < 0 ? 1 : n + 1; /* no folder yet: it is made on writing */
    return n <= 999 && path_of(dir, (unsigned int)n, false, out, size);
}

bool meshcore_backup_latest_path(const char *dir, char *out, size_t size)
{
    if (dir == NULL || out == NULL)
        return false;
    bool older = false;
    int n = highest(dir, &older);
    return n > 0 && path_of(dir, (unsigned int)n, older, out, size) && meshcore_storage_is_file(out);
}
