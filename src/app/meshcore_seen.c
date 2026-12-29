#include "meshcore_seen.h"
#include "meshcore_attr.h"
#include "meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE (MESHCORE_MODEL_KEY_PREFIX * 2U + 1U) /* hex + '\n' */
/* File text, read or written: on the heap for the moment it is used, not a
 * static (on the Tab5, statics live in the scarce internal RAM; a block over
 * 4 KB comes from the PSRAM). Room for a file with CRLF and stray lines. */
#define TEXT_SIZE (MESHCORE_SEEN_MAX * LINE * 2U)

static struct {
    uint8_t keys[MESHCORE_SEEN_MAX][MESHCORE_MODEL_KEY_PREFIX];
    size_t count;
    bool dirty; /* 0.9.53: added since the last write */
    char root[MESHCORE_STORAGE_PATH_SIZE];
} seen MESHCORE_PSRAM_BSS;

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

static bool path(char *out, size_t size, bool dir)
{
    int n = snprintf(out, size, dir ? "%s/core5/config" : "%s/core5/config/seen_nodes.txt", seen.root);
    return seen.root[0] != '\0' && n > 0 && (size_t)n < size;
}

static bool find(const uint8_t *key)
{
    for (size_t i = 0; i < seen.count; ++i)
        if (memcmp(seen.keys[i], key, MESHCORE_MODEL_KEY_PREFIX) == 0)
            return true;
    return false;
}

static void add(const uint8_t *key)
{
    if (seen.count == MESHCORE_SEEN_MAX) { /* full: the oldest goes */
        memmove(seen.keys[0], seen.keys[1], (MESHCORE_SEEN_MAX - 1U) * sizeof(seen.keys[0]));
        --seen.count;
    }
    memcpy(seen.keys[seen.count++], key, MESHCORE_MODEL_KEY_PREFIX);
}

static void save(void)
{
    char file[MESHCORE_STORAGE_PATH_SIZE + 40], dir[MESHCORE_STORAGE_PATH_SIZE + 40];
    if (!path(file, sizeof(file), false) || !path(dir, sizeof(dir), true) || !meshcore_storage_is_dir(seen.root))
        return;
    char *text = malloc(TEXT_SIZE);
    if (text == NULL) {
        fprintf(stderr, "seen nodes: no memory to write the list\n");
        return;
    }
    size_t n = 0;
    for (size_t i = 0; i < seen.count; ++i) {
        for (size_t b = 0; b < MESHCORE_MODEL_KEY_PREFIX; ++b)
            n += (size_t)snprintf(text + n, TEXT_SIZE - n, "%02x", seen.keys[i][b]);
        text[n++] = '\n';
    }
    if (!meshcore_storage_make_dirs(dir) || !meshcore_storage_write_atomic(file, text, n))
        fprintf(stderr, "seen nodes: not written to the microSD\n");
    free(text);
}

void meshcore_seen_reset(void)
{
    seen.count = 0;
    seen.dirty = false;
}

void meshcore_seen_set_storage(const char *root)
{
    snprintf(seen.root, sizeof(seen.root), "%s", root != NULL ? root : "");
    char file[MESHCORE_STORAGE_PATH_SIZE + 40];
    size_t size = 0;
    if (!path(file, sizeof(file), false) || !meshcore_storage_is_file(file))
        return;
    uint8_t *text = malloc(TEXT_SIZE);
    if (text == NULL || !meshcore_storage_read(file, text, TEXT_SIZE, &size)) {
        free(text);
        return;
    }
    /* Lines of exactly 12 hex digits; anything else is skipped. */
    size_t start = 0;
    for (size_t i = 0; i <= size; ++i) {
        if (i < size && text[i] != '\n')
            continue;
        size_t len = i - start;
        if (len > 0 && text[start + len - 1] == '\r')
            --len;
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
        bool ok = len == MESHCORE_MODEL_KEY_PREFIX * 2U;
        for (size_t b = 0; ok && b < MESHCORE_MODEL_KEY_PREFIX; ++b) {
            int hi = hex((char)text[start + 2 * b]), lo = hex((char)text[start + 2 * b + 1]);
            ok = hi >= 0 && lo >= 0;
            key[b] = (uint8_t)(hi << 4 | lo);
        }
        if (ok && !find(key))
            add(key);
        start = i + 1;
    }
    free(text);
}

bool meshcore_seen_check_and_add(const uint8_t key[MESHCORE_MODEL_KEY_PREFIX])
{
    if (key == NULL || find(key))
        return true;
    add(key);
    seen.dirty = true; /* 0.9.53 (issue #6): written by meshcore_seen_flush, not at once */
    return false;
}

bool meshcore_seen_flush(void)
{
    if (!seen.dirty)
        return false;
    seen.dirty = false;
    save();
    return true;
}

size_t meshcore_seen_count(void) { return seen.count; }
