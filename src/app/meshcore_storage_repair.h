#ifndef MESHCORE_STORAGE_REPAIR_H
#define MESHCORE_STORAGE_REPAIR_H

/* 1.0.3 (issue #6, ArtGateOne's 1.0.2 log): the Tab5's internal FAT can keep
 * clusters no file uses (2.4 MB of 4 after the forced restarts of 0.9.52).
 * FatFs has no check-disk: the files are kept in memory, the volume is
 * formatted, the files are written back. This module keeps and writes the
 * files; the firmware formats. Map tiles (core5/cache) are not kept: they
 * come back from the Internet. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_REPAIR_MAX_FILES 256U
#define MESHCORE_REPAIR_CLUSTER 4096U

typedef struct meshcore_repair meshcore_repair_t;

/* What the files below root take on a FAT of 4 KB clusters: each file
 * rounded up to a cluster, one cluster per folder below root. */
uint64_t meshcore_repair_disk_use(const char *root);

/* Keeps up to cap bytes of file contents; NULL without memory. */
meshcore_repair_t *meshcore_repair_new(size_t cap);
void meshcore_repair_free(meshcore_repair_t *repair);

/* Reads every file below root (core5/cache aside) into memory. False when
 * they do not fit (cap or MESHCORE_REPAIR_MAX_FILES): nothing may be
 * formatted then. A file that cannot be read whole is left out and
 * counted (meshcore_repair_unreadable). yield, when given, runs between
 * files (the watchdog). */
bool meshcore_repair_collect(meshcore_repair_t *repair, const char *root, void (*yield)(void));

/* Writes the kept files below root, folders made as needed; true when every
 * one was written. */
bool meshcore_repair_write(const meshcore_repair_t *repair, const char *root, void (*yield)(void));

size_t meshcore_repair_files(const meshcore_repair_t *repair);
size_t meshcore_repair_bytes(const meshcore_repair_t *repair);
size_t meshcore_repair_unreadable(const meshcore_repair_t *repair);

#endif
