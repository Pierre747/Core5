#ifndef MESHCORE_MESH_AUTO_H
#define MESHCORE_MESH_AUTO_H
/* Automatic MeshCore actions of CORE5 (0.8.0), each through an official
 * companion command:
 * - the position in this node's adverts (CMD_SET_ADVERT_LATLON, then the
 *   advert_loc_policy of CMD_SET_OTHER_PARAMS): none, rounded to 0.01°
 *   (about 1 km) or exact. The companion firmware only knows "none" and
 *   "share": the rounding is done here, before anything leaves the Tab5.
 *   The radio writes its settings to flash on each command, so a moving
 *   position is sent at most every MESHCORE_MESH_AUTO_MOVE_MS, and only
 *   after a real move; a change of policy goes at once.
 * - an automatic flood advert (CMD_SEND_SELF_ADVERT, 1) every N minutes,
 *   the first one MESHCORE_MESH_AUTO_FIRST_MS after the radio is ready; an
 *   advert sent by hand restarts the wait. It waits for a position being
 *   sent, so the advert carries the new one.
 * Pure logic over the model: called about once a second by the UI. */
#include "meshcore_model.h"
#include "meshcore_prefs.h"
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_MESH_AUTO_FIRST_MS 120000U  /* first automatic advert after the radio is ready */
#define MESHCORE_MESH_AUTO_MOVE_MS 600000U   /* a moving position: at most every 10 min */
#define MESHCORE_MESH_AUTO_EXACT_STEP 500    /* exact: sent again after ~50 m (0.0005°) */
#define MESHCORE_MESH_AUTO_APPROX_E6 10000   /* approximate: 0.01° grid */

typedef struct {
    bool connected;          /* link seen up */
    uint32_t connected_ms;
    bool has_advert_ms;      /* time of the last advert, automatic or by hand */
    uint32_t advert_ms;
    bool has_location_ms;    /* last position sent */
    uint32_t location_ms;
} meshcore_mesh_auto_t;

typedef struct {
    unsigned int advert_every_min;       /* 0: no automatic advert */
    meshcore_advert_position_t position; /* what goes in adverts */
    bool has_point;                      /* GPS fix or fixed position */
    int32_t latitude_e6, longitude_e6;
} meshcore_mesh_auto_input_t;

/* What a step asked the model for. */
#define MESHCORE_MESH_AUTO_LOCATION 0x01U
#define MESHCORE_MESH_AUTO_ADVERT 0x02U

void meshcore_mesh_auto_init(meshcore_mesh_auto_t *state);
unsigned int meshcore_mesh_auto_step(meshcore_mesh_auto_t *state, meshcore_model_t *model,
                                     const meshcore_mesh_auto_input_t *input, uint32_t now_ms);
/* The advert position wanted for input; false: none can be given yet
 * (a position is asked for but none is known). */
bool meshcore_mesh_auto_location(const meshcore_mesh_auto_input_t *input, meshcore_advert_location_t *out);
#endif
