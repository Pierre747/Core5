#ifndef MESHCORE_STORAGE_H
#define MESHCORE_STORAGE_H
/* microSD helpers shared by the maps (and later the history, GPS tracks,
 * settings and logs): presence of the card, free space, atomic writes,
 * folder creation and removal.
 *
 * Paths are plain POSIX paths: a folder of the host in the simulator
 * (MESHCORE_SD or ./sdcard), the FAT mount point on the Tab5 (/sdcard),
 * where ESP-IDF's VFS gives the same stdio, stat, mkdir, rename, opendir. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_STORAGE_PATH_SIZE 256

typedef struct {
    char root[MESHCORE_STORAGE_PATH_SIZE]; /* mount point of the card */
    bool present;
    /* Changes at every insertion or removal seen by meshcore_storage_poll():
     * whoever caches anything read from the card compares it. */
    uint32_t generation;
} meshcore_storage_t;

/* Records the root and looks once; false when root is too long. */
bool meshcore_storage_init(meshcore_storage_t *storage, const char *root);
/* Looks again (a timer every second or two); true when presence changed. */
bool meshcore_storage_poll(meshcore_storage_t *storage);

/* Free bytes on the file system holding path; 0 when unknown. Tests can
 * replace the measure (full card) with meshcore_storage_set_free_hook. */
uint64_t meshcore_storage_free_bytes(const char *path);
typedef uint64_t (*meshcore_storage_free_hook_t)(const char *path);
void meshcore_storage_set_free_hook(meshcore_storage_free_hook_t hook);

/* Size and free bytes of the file system holding path (statvfs; 0.9.15);
 * false (zeros) when unknown, and always on the Tab5 (FAT: esp_vfs_fat_info). */
bool meshcore_storage_space(const char *path, uint64_t *total, uint64_t *free_bytes);

/* mkdir -p; true when the folder exists afterwards. */
bool meshcore_storage_make_dirs(const char *dir);
/* Writes the whole file under "<path>.part", flushes it to the card, then
 * renames it over path: a reader sees the old file or the new one, never a
 * half-written one, even if the power goes. Parent folders are created.
 * False (and no file left behind) on any error, including a full card. */
bool meshcore_storage_write_atomic(const char *path, const void *data, size_t size);
/* Reads at most capacity bytes; false if missing, unreadable or larger. */
bool meshcore_storage_read(const char *path, uint8_t *buffer, size_t capacity, size_t *size);
/* Removes a folder and everything in it; true when nothing is left. */
bool meshcore_storage_remove_tree(const char *dir);
/* Whether path is an existing folder / regular file. */
bool meshcore_storage_is_dir(const char *path);
bool meshcore_storage_is_file(const char *path);
#endif
