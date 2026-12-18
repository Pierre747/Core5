#ifndef MESHCORE_NAMES_H
#define MESHCORE_NAMES_H
/* Names given by the user to nodes (0.9.44), kept by CORE5 in
 * core5/config/names.txt on the microSD, or in the Tab5's own memory
 * without a card: they survive restarts and updates over Wi-Fi. Never on
 * the radio, which rewrites a contact's name at each of its adverts.
 *
 * One line per node: its public-key prefix (12 hex digits), a tab, the
 * name (UTF-8, at most 32 bytes). Lines starting with '#' are comments.
 * No LVGL. */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_NAMES_PATH "core5/config/names.txt"
/* Room for every alias: key, tab, name, newline, plus the header. */
#define MESHCORE_NAMES_MAX (MESHCORE_MODEL_MAX_ALIASES * (2U * MESHCORE_MODEL_KEY_PREFIX + MESHCORE_MODEL_NAME_SIZE + 1U) + 160U)

/* The file's text for the model's aliases; its length, 0 when it does not
 * fit (never with size >= MESHCORE_NAMES_MAX). */
size_t meshcore_names_compose(const meshcore_model_t *model, char *out, size_t size);
/* Adds the names of text to the model (an existing one is replaced);
 * invalid lines are skipped. How many were taken. */
size_t meshcore_names_parse(meshcore_model_t *model, const char *text);
/* Reads <root>/core5/config/names.txt into the model; false when there is
 * no file (nothing changed). */
bool meshcore_names_load(meshcore_model_t *model, const char *root);
/* Writes the model's aliases there (atomic); with none, the file is
 * removed. False on a write error or without root. */
bool meshcore_names_save(const meshcore_model_t *model, const char *root);
#endif
