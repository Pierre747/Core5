#define _POSIX_C_SOURCE 200809L
#include "meshcore_storage.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifndef ESP_PLATFORM
#include <sys/statvfs.h> /* ESP-IDF has none: the firmware sets the free-space hook */
#endif
#include <unistd.h>

static meshcore_storage_free_hook_t free_hook;

bool meshcore_storage_is_dir(const char *path)
{
    struct stat st;
    return path != NULL && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

bool meshcore_storage_is_file(const char *path)
{
    struct stat st;
    return path != NULL && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

bool meshcore_storage_init(meshcore_storage_t *s, const char *root)
{
    if (s == NULL || root == NULL || strlen(root) >= sizeof(s->root))
        return false;
    memset(s, 0, sizeof(*s));
    memcpy(s->root, root, strlen(root) + 1U);
    s->present = meshcore_storage_is_dir(root);
    s->generation = 1;
    return true;
}

bool meshcore_storage_poll(meshcore_storage_t *s)
{
    if (s == NULL)
        return false;
    bool present = meshcore_storage_is_dir(s->root);
    if (present == s->present)
        return false;
    s->present = present;
    ++s->generation;
    return true;
}

void meshcore_storage_set_free_hook(meshcore_storage_free_hook_t hook) { free_hook = hook; }

bool meshcore_storage_space(const char *path, uint64_t *total, uint64_t *free_bytes)
{
    if (total != NULL)
        *total = 0;
    if (free_bytes != NULL)
        *free_bytes = 0;
#ifdef ESP_PLATFORM
    (void)path;
    return false;
#else
    struct statvfs st;
    if (path == NULL || statvfs(path, &st) != 0)
        return false;
    if (total != NULL)
        *total = (uint64_t)st.f_blocks * (uint64_t)st.f_frsize;
    if (free_bytes != NULL)
        *free_bytes = (uint64_t)st.f_bavail * (uint64_t)st.f_frsize;
    return true;
#endif
}

uint64_t meshcore_storage_free_bytes(const char *path)
{
    if (path == NULL)
        return 0;
    if (free_hook != NULL)
        return free_hook(path);
#ifdef ESP_PLATFORM
    return 0; /* unknown without the hook */
#else
    struct statvfs st;
    if (statvfs(path, &st) != 0)
        return 0;
    return (uint64_t)st.f_bavail * (uint64_t)st.f_frsize;
#endif
}

bool meshcore_storage_make_dirs(const char *dir)
{
    char path[MESHCORE_STORAGE_PATH_SIZE];
    if (dir == NULL || dir[0] == '\0' || strlen(dir) >= sizeof(path))
        return false;
    memcpy(path, dir, strlen(dir) + 1U);
    for (char *p = path + 1; *p != '\0'; ++p) {
        if (*p != '/')
            continue;
        *p = '\0';
        if (mkdir(path, 0775) != 0 && errno != EEXIST)
            return false;
        *p = '/';
    }
    return (mkdir(path, 0775) == 0 || errno == EEXIST) && meshcore_storage_is_dir(path);
}

static bool parent_dirs(const char *path)
{
    char dir[MESHCORE_STORAGE_PATH_SIZE];
    const char *slash = strrchr(path, '/');
    if (slash == NULL || slash == path)
        return true;
    size_t n = (size_t)(slash - path);
    if (n >= sizeof(dir))
        return false;
    memcpy(dir, path, n);
    dir[n] = '\0';
    return meshcore_storage_make_dirs(dir);
}

bool meshcore_storage_write_atomic(const char *path, const void *data, size_t size)
{
    char part[MESHCORE_STORAGE_PATH_SIZE + 8];
    if (path == NULL || (data == NULL && size > 0) || snprintf(part, sizeof(part), "%s.part", path) >= (int)sizeof(part))
        return false;
    if (!parent_dirs(path))
        return false;
    FILE *f = fopen(part, "wb");
    if (f == NULL)
        return false;
    bool ok = fwrite(data, 1, size, f) == size;
    ok = fflush(f) == 0 && ok;
    ok = fsync(fileno(f)) == 0 && ok; /* on the card before the rename */
    ok = fclose(f) == 0 && ok;
    /* FAT (ESP-IDF) does not replace an existing file on rename. */
    if (ok && meshcore_storage_is_file(path))
        ok = remove(path) == 0;
    ok = ok && rename(part, path) == 0;
    if (!ok)
        remove(part);
    return ok;
}

bool meshcore_storage_read(const char *path, uint8_t *buffer, size_t capacity, size_t *size)
{
    if (path == NULL || buffer == NULL || size == NULL)
        return false;
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    size_t n = fread(buffer, 1, capacity, f);
    /* Short read: end of file (or an error, told by ferror). Full buffer:
     * the file must end exactly there. */
    bool ok = !ferror(f) && (n < capacity || fgetc(f) == EOF) && !ferror(f);
    fclose(f);
    if (ok)
        *size = n;
    return ok;
}

bool meshcore_storage_remove_tree(const char *dir)
{
    if (dir == NULL || dir[0] == '\0' || strcmp(dir, "/") == 0)
        return false;
    if (!meshcore_storage_is_dir(dir))
        return !meshcore_storage_is_file(dir) || remove(dir) == 0;
    DIR *d = opendir(dir);
    if (d == NULL)
        return false;
    bool ok = true;
    struct dirent *e;
    char path[MESHCORE_STORAGE_PATH_SIZE];
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path)) {
            ok = false;
            continue;
        }
        ok = (meshcore_storage_is_dir(path) ? meshcore_storage_remove_tree(path) : remove(path) == 0) && ok;
    }
    closedir(d);
    return rmdir(dir) == 0 && ok;
}
