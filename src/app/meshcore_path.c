#include "meshcore_path.h"
#include <stdio.h>
#include <string.h>

size_t meshcore_path_resolve(const meshcore_model_t *model, const uint8_t *hashes, uint8_t hash_size, uint8_t count,
                             meshcore_path_t *out)
{
    if (out == NULL)
        return 0;
    memset(out, 0, sizeof(*out));
    if (hashes == NULL || hash_size < 1 || hash_size > 3)
        return 0;
    size_t nodes = model != NULL ? meshcore_model_node_count(model) : 0;
    for (uint8_t i = 0; i < count && out->count < MESHCORE_PATH_MAX; ++i) {
        const uint8_t *h = hashes + (size_t)i * hash_size;
        meshcore_path_hop_t *hop = &out->hops[out->count++];
        memcpy(hop->hash, h, hash_size);
        hop->hash_size = hash_size;
        const meshcore_node_t *best = NULL;
        int best_score = -1;
        for (size_t k = 0; k < nodes; ++k) {
            const meshcore_node_t *n = meshcore_model_node(model, k);
            if (n == NULL || memcmp(n->key, h, hash_size) != 0)
                continue;
            int score = (n->type == MESHCORE_NODE_REPEATER ? 4 : 0) + (n->has_location ? 2 : 0);
            if (score > best_score || (score == best_score && best != NULL && n->last_heard_ms > best->last_heard_ms)) {
                best = n;
                best_score = score;
            }
        }
        if (best != NULL) {
            hop->known = true;
            snprintf(hop->name, sizeof(hop->name), "%s", meshcore_model_node_name(model, best)); /* 0.9.44 */
            if (best->has_location) {
                hop->placed = true;
                hop->point.latitude = best->latitude_e6 / 1e6;
                hop->point.longitude = best->longitude_e6 / 1e6;
                ++out->placed;
            }
        }
        if (!hop->placed && model != NULL) {
            /* 0.9.49: a repeater not heard since the start, or heard without
             * its position: the one it advertised before, kept in its details. */
            const meshcore_node_details_t *pick = NULL;
            for (size_t k = 0; k < meshcore_model_detail_count(model); ++k) {
                const meshcore_node_details_t *e = meshcore_model_detail_at(model, k);
                if (e == NULL || !e->has_location || memcmp(e->key, h, hash_size) != 0)
                    continue;
                if (best != NULL && memcmp(e->key, best->key, MESHCORE_MODEL_KEY_PREFIX) != 0)
                    continue; /* another node shares the identifier: only the one chosen */
                if (pick == NULL || (e->type == MESHCORE_NODE_REPEATER && pick->type != MESHCORE_NODE_REPEATER) ||
                    (e->type == pick->type && e->learned_epoch > pick->learned_epoch))
                    pick = e;
            }
            if (pick != NULL) {
                hop->known = true;
                hop->placed = true;
                hop->point.latitude = pick->latitude_e6 / 1e6;
                hop->point.longitude = pick->longitude_e6 / 1e6;
                ++out->placed;
                if (best == NULL) {
                    const char *alias = meshcore_model_alias(model, pick->key);
                    snprintf(hop->name, sizeof(hop->name), "%s", alias != NULL ? alias : pick->name);
                }
            }
        }
        if (hop->name[0] == '\0') {
            char hex[8] = "";
            for (uint8_t b = 0; b < hash_size; ++b)
                snprintf(hex + 2 * b, sizeof(hex) - 2 * b, "%02X", h[b]);
            snprintf(hop->name, sizeof(hop->name), "%s", hex);
        }
    }
    return out->count;
}
