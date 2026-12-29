#ifndef MESHCORE_NODES_FILE_H
#define MESHCORE_NODES_FILE_H
/* What CORE5 learned of repeaters, rooms and sensors (0.9.49,
 * meshcore_node_details_t): their names and advertised positions, owner,
 * firmware, clock, last advert, guest login, status and neighbours. Kept in
 * core5/config/nodes.txt in the Tab5's own memory (with or without a
 * microSD), read back at start: a repeater keeps its place on the map and
 * in a path even before its next advert. People's positions are not kept.
 *
 * One block per node, "key=value" lines:
 *   [node 86fe2e0a0b0c]
 *   type=2
 *   name=Relais Gaujac
 *   position=44489500 102500        (microdegrees)
 *   ...
 * Unknown keys are skipped (a newer file read by an older CORE5). No LVGL. */
#include "meshcore_model.h"
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_NODES_PATH "core5/config/nodes.txt"
/* Room for every entry: about 900 bytes each at most, plus the header. */
#define MESHCORE_NODES_MAX (MESHCORE_MODEL_MAX_DETAILS * 1000U + 200U)

/* The file's text for the model's details; its length, 0 when it does not
 * fit (never with size >= MESHCORE_NODES_MAX). */
size_t meshcore_nodes_compose(const meshcore_model_t *model, char *out, size_t size);
/* Adds the entries of text to the model (an existing one is replaced),
 * then one notify. How many were taken. */
size_t meshcore_nodes_parse(meshcore_model_t *model, const char *text);
/* Reads <root>/core5/config/nodes.txt; false without a file. */
bool meshcore_nodes_load(meshcore_model_t *model, const char *root);
/* Writes the details there (atomic); with none, the file is removed. */
bool meshcore_nodes_save(const meshcore_model_t *model, const char *root);
#endif
