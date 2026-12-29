#ifndef MESHCORE_SEEN_H
#define MESHCORE_SEEN_H
/* Nodes already announced by the "Nouveau contact" banner (0.8.2), kept in
 * core5/config/seen_nodes.txt on the microSD so a restart, or a new
 * firmware, does not announce them again. One public-key prefix per line
 * (12 hex digits), nothing else: no name, no position. At most
 * MESHCORE_SEEN_MAX; the oldest goes when it is full.
 *
 * One list for the program; UI thread only. */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_SEEN_MAX 256U

/* Microsd root (NULL or "": in memory only); the file is read now. */
void meshcore_seen_set_storage(const char *root);
/* True when key was already seen; otherwise it is added and false is
 * returned. NULL: true (nothing to announce). 0.9.53 (issue #6): written by
 * meshcore_seen_flush, no longer at each new node (the internal flash is
 * slow); true from the flush when something was to be written. */
bool meshcore_seen_check_and_add(const uint8_t key[MESHCORE_MODEL_KEY_PREFIX]);
bool meshcore_seen_flush(void);
size_t meshcore_seen_count(void);
/* Forgets everything, in memory only (tests). */
void meshcore_seen_reset(void);
#endif
