#define _POSIX_C_SOURCE 200809L
#include "meshcore_storage_repair.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define REL_SIZE 160U
#define PATH_SIZE 320U
#define MAX_DEPTH 8

typedef struct {
    char rel[REL_SIZE]; /* below root, without a leading slash */
    size_t offset;
    size_t size;
} kept_t;

struct meshcore_repair {
    kept_t items[MESHCORE_REPAIR_MAX_FILES];
    size_t count;
    size_t unreadable;
    uint8_t *data;
    size_t used;
    size_t cap;
};

static bool skip_name(const char *name) { return strcmp(name, ".") == 0 || strcmp(name, "..") == 0; }

static bool join(char *out, size_t size, const char *a, const char *b)
{
    int n = b[0] != '\0' ? snprintf(out, size, "%s/%s", a, b) : snprintf(out, size, "%s", a);
    return n > 0 && (size_t)n < size;
}

static uint64_t use_below(const char *dir, int depth)
{
    DIR *d = depth <= MAX_DEPTH ? opendir(dir) : NULL;
    if (d == NULL)
        return 0;
    uint64_t bytes = 0;
    struct dirent *e;
    char path[PATH_SIZE];
    while ((e = readdir(d)) != NULL) {
        struct stat st;
        if (skip_name(e->d_name) || !join(path, sizeof(path), dir, e->d_name) || stat(path, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode))
            bytes += MESHCORE_REPAIR_CLUSTER + use_below(path, depth + 1);
        else if (st.st_size > 0)
            bytes += ((uint64_t)st.st_size + MESHCORE_REPAIR_CLUSTER - 1U) / MESHCORE_REPAIR_CLUSTER *
                     MESHCORE_REPAIR_CLUSTER;
    }
    closedir(d);
    return bytes;
}

uint64_t meshcore_repair_disk_use(const char *root) { return root != NULL ? use_below(root, 0) : 0; }

meshcore_repair_t *meshcore_repair_new(size_t cap)
{
    meshcore_repair_t *repair = calloc(1, sizeof(*repair));
    if (repair == NULL)
        return NULL;
    repair->data = cap > 0 ? malloc(cap) : NULL;
    if (cap > 0 && repair->data == NULL) {
        free(repair);
        return NULL;
    }
    repair->cap = cap;
    return repair;
}

void meshcore_repair_free(meshcore_repair_t *repair)
{
    if (repair == NULL)
        return;
    free(repair->data);
    free(repair);
}

/* Reads one file whole into the buffer; false when it does not fit. */
static bool keep(meshcore_repair_t *repair, const char *path, const char *rel, size_t size)
{
    if (repair->count >= MESHCORE_REPAIR_MAX_FILES || size > repair->cap - repair->used)
        return false;
    FILE *f = fopen(path, "rb");
    size_t got = 0;
    if (f != NULL) {
        got = size > 0 ? fread(repair->data + repair->used, 1, size, f) : 0;
        fclose(f);
    }
    if (f == NULL || got != size) {
        ++repair->unreadable; /* a broken chain: left out, the rest goes on */
        return true;
    }
    kept_t *item = &repair->items[repair->count++];
    snprintf(item->rel, sizeof(item->rel), "%s", rel);
    item->offset = repair->used;
    item->size = size;
    repair->used += size;
    return true;
}

static bool collect(meshcore_repair_t *repair, const char *root, const char *rel, int depth, void (*yield)(void))
{
    char dir[PATH_SIZE];
    if (!join(dir, sizeof(dir), root, rel))
        return false;
    DIR *d = opendir(dir);
    if (d == NULL)
        return depth == 0 ? false : (++repair->unreadable, true);
    bool ok = true;
    struct dirent *e;
    while (ok && (e = readdir(d)) != NULL) {
        char sub[REL_SIZE], path[PATH_SIZE];
        struct stat st;
        if (skip_name(e->d_name))
            continue;
        if (!join(sub, sizeof(sub), rel[0] != '\0' ? rel : e->d_name, rel[0] != '\0' ? e->d_name : "") ||
            !join(path, sizeof(path), root, sub)) {
            ok = false; /* a name too long to put back */
            break;
        }
        if (stat(path, &st) != 0) {
            ++repair->unreadable;
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            if (strcmp(sub, "core5/cache") == 0)
                continue; /* map tiles: downloaded again */
            ok = depth < MAX_DEPTH && collect(repair, root, sub, depth + 1, yield);
        } else {
            ok = keep(repair, path, sub, st.st_size > 0 ? (size_t)st.st_size : 0U);
            if (yield != NULL)
                yield();
        }
    }
    closedir(d);
    return ok;
}

bool meshcore_repair_collect(meshcore_repair_t *repair, const char *root, void (*yield)(void))
{
    if (repair == NULL || root == NULL)
        return false;
    repair->count = 0;
    repair->unreadable = 0;
    repair->used = 0;
    return collect(repair, root, "", 0, yield);
}

bool meshcore_repair_write(const meshcore_repair_t *repair, const char *root, void (*yield)(void))
{
    if (repair == NULL || root == NULL)
        return false;
    bool all = true;
    for (size_t i = 0; i < repair->count; ++i) {
        const kept_t *item = &repair->items[i];
        char path[PATH_SIZE], dir[PATH_SIZE];
        if (!join(path, sizeof(path), root, item->rel)) {
            all = false;
            continue;
        }
        snprintf(dir, sizeof(dir), "%s", path);
        char *slash = strrchr(dir, '/');
        if (slash != NULL) {
            *slash = '\0';
            (void)meshcore_storage_make_dirs(dir);
        }
        FILE *f = fopen(path, "wb");
        bool ok = f != NULL;
        if (ok && item->size > 0)
            ok = fwrite(repair->data + item->offset, 1, item->size, f) == item->size;
        if (f != NULL)
            ok = fclose(f) == 0 && ok;
        all = all && ok;
        if (yield != NULL)
            yield();
    }
    return all;
}

size_t meshcore_repair_files(const meshcore_repair_t *repair) { return repair != NULL ? repair->count : 0; }
size_t meshcore_repair_bytes(const meshcore_repair_t *repair) { return repair != NULL ? repair->used : 0; }
size_t meshcore_repair_unreadable(const meshcore_repair_t *repair) { return repair != NULL ? repair->unreadable : 0; }
