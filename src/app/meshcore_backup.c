#include "meshcore_backup.h"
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

bool meshcore_backup_parse(const char *text, meshcore_backup_t *b, unsigned int *sections)
{
    if (sections != NULL)
        *sections = 0;
    if (text == NULL || b == NULL || strncmp(text, MAGIC, strlen(MAGIC)) != 0 || strlen(text) > MESHCORE_BACKUP_MAX)
        return false;
    enum { NONE, PREFS, MAP, MESH } section = NONE;
    char prefs[MESHCORE_BACKUP_MAX + 1];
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

bool meshcore_backup_next_path(const char *dir, char *out, size_t size)
{
    if (dir == NULL || out == NULL)
        return false;
    for (unsigned int n = 1; n <= 999; ++n)
        if (path_of(dir, n, true, out, size) && !meshcore_storage_is_file(out) && path_of(dir, n, false, out, size) &&
            !meshcore_storage_is_file(out))
            return true;
    return false;
}

bool meshcore_backup_latest_path(const char *dir, char *out, size_t size)
{
    if (dir == NULL || out == NULL)
        return false;
    for (unsigned int n = 999; n >= 1; --n)
        for (int older = 0; older <= 1; ++older)
            if (path_of(dir, n, older != 0, out, size) && meshcore_storage_is_file(out))
                return true;
    return false;
}
