#include "meshcore_names.h"
#include "meshcore_attr.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <string.h>

/* The file's text: statics live in the scarce internal RAM on the Tab5. */
static char buffer[MESHCORE_NAMES_MAX + 1] MESHCORE_PSRAM_BSS;

static int hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static bool path_of(const char *root, char *out, size_t size)
{
    if (root == NULL || root[0] == '\0')
        return false;
    int n = snprintf(out, size, "%s/%s", root, MESHCORE_NAMES_PATH);
    return n > 0 && (size_t)n < size;
}

size_t meshcore_names_compose(const meshcore_model_t *m, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return 0;
    int n = snprintf(out, size, "# CORE5: names given to nodes on this Tab5 (never sent).\n"
                                "# key prefix<TAB>name\n");
    if (n < 0 || (size_t)n >= size) {
        out[0] = '\0';
        return 0;
    }
    size_t used = (size_t)n;
    for (size_t i = 0; i < meshcore_model_alias_count(m); ++i) {
        const meshcore_alias_t *a = meshcore_model_alias_at(m, i);
        n = snprintf(out + used, size - used, "%02x%02x%02x%02x%02x%02x\t%s\n", a->key[0], a->key[1], a->key[2],
                     a->key[3], a->key[4], a->key[5], a->name);
        if (n < 0 || (size_t)n >= size - used) {
            out[0] = '\0'; /* nothing half written */
            return 0;
        }
        used += (size_t)n;
    }
    return used;
}

size_t meshcore_names_parse(meshcore_model_t *m, const char *text)
{
    size_t taken = 0;
    for (const char *line = text; line != NULL && *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t len = end != NULL ? (size_t)(end - line) : strlen(line);
        if (len > 0 && line[len - 1] == '\r')
            --len;
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
        bool ok = line[0] != '#' && len > 2U * MESHCORE_MODEL_KEY_PREFIX + 1U &&
                  line[2U * MESHCORE_MODEL_KEY_PREFIX] == '\t';
        for (size_t k = 0; ok && k < MESHCORE_MODEL_KEY_PREFIX; ++k) {
            int hi = hex(line[2 * k]), lo = hex(line[2 * k + 1]);
            ok = hi >= 0 && lo >= 0;
            key[k] = (uint8_t)(hi * 16 + lo);
        }
        size_t name_len = ok ? len - 2U * MESHCORE_MODEL_KEY_PREFIX - 1U : 0;
        if (ok && name_len < MESHCORE_MODEL_NAME_SIZE) {
            char name[MESHCORE_MODEL_NAME_SIZE];
            memcpy(name, line + 2U * MESHCORE_MODEL_KEY_PREFIX + 1U, name_len);
            name[name_len] = '\0';
            /* set_alias validates the name; an unchanged one counts too. */
            const char *had = meshcore_model_alias(m, key);
            if (meshcore_model_set_alias(m, key, name) || (had != NULL && strcmp(had, name) == 0))
                ++taken;
        }
        line = end != NULL ? end + 1 : NULL;
    }
    return taken;
}

bool meshcore_names_load(meshcore_model_t *m, const char *root)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    size_t size = 0;
    if (m == NULL || !path_of(root, path, sizeof(path)) ||
        !meshcore_storage_read(path, (uint8_t *)buffer, MESHCORE_NAMES_MAX, &size))
        return false;
    buffer[size] = '\0';
    (void)meshcore_names_parse(m, buffer);
    return true;
}

bool meshcore_names_save(const meshcore_model_t *m, const char *root)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    if (m == NULL || !path_of(root, path, sizeof(path)))
        return false;
    if (meshcore_model_alias_count(m) == 0)
        return remove(path) == 0 || !meshcore_storage_is_file(path);
    size_t n = meshcore_names_compose(m, buffer, sizeof(buffer));
    return n > 0 && meshcore_storage_write_atomic(path, buffer, n);
}
