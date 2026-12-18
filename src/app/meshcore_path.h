#ifndef MESHCORE_PATH_H
#define MESHCORE_PATH_H
/* 0.9.41: the repeaters a message went through, put on the map. A MeshCore
 * path is a list of repeater identifiers (the first 1 to 3 bytes of their
 * public keys); each is looked up among the nodes heard: its name, and its
 * position when it advertises one. Pure C, no LVGL. */
#include "meshcore_geo.h"
#include "meshcore_model.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_PATH_MAX 8U

typedef struct {
    uint8_t hash[3];
    uint8_t hash_size;
    bool known;  /* a node of the model has this identifier */
    bool placed; /* ... and a position */
    meshcore_geo_point_t point;
    char name[MESHCORE_MODEL_NAME_SIZE]; /* the node's, or the identifier in hex */
} meshcore_path_hop_t;

typedef struct {
    size_t count;  /* hops, in order (first: the first repeater) */
    size_t placed; /* hops with a position */
    meshcore_path_hop_t hops[MESHCORE_PATH_MAX];
    /* A contact's route: the contact itself, at the end, when placed. */
    bool has_end;
    meshcore_geo_point_t end;
    char end_name[MESHCORE_MODEL_NAME_SIZE];
    bool has_snr; /* the SNR of the last reception (relay heard back) */
    int8_t snr_quarter_db;
} meshcore_path_t;

/* Builds the path from count identifiers of hash_size bytes each (hashes
 * back to back). A repeater is preferred when several nodes share the
 * identifier, then a node with a position, then the most recently heard.
 * Returns the hops kept (at most MESHCORE_PATH_MAX). */
size_t meshcore_path_resolve(const meshcore_model_t *model, const uint8_t *hashes, uint8_t hash_size, uint8_t count,
                             meshcore_path_t *out);
#endif
