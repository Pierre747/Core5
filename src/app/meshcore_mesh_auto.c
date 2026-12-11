#include "meshcore_mesh_auto.h"
#include <string.h>

void meshcore_mesh_auto_init(meshcore_mesh_auto_t *s)
{
    if (s != NULL)
        memset(s, 0, sizeof(*s));
}

/* Nearest multiple of step (halves away from zero). */
static int32_t round_to(int32_t v, int32_t step)
{
    int32_t half = step / 2;
    return v >= 0 ? (v + half) / step * step : -((-v + half) / step * step);
}

bool meshcore_mesh_auto_location(const meshcore_mesh_auto_input_t *in, meshcore_advert_location_t *out)
{
    if (in == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    if (in->position == MESHCORE_ADVERT_POSITION_NONE)
        return true; /* share nothing */
    if (!in->has_point || in->latitude_e6 < -90000000L || in->latitude_e6 > 90000000L ||
        in->longitude_e6 < -180000000L || in->longitude_e6 > 180000000L)
        return false;
    out->share = true;
    out->latitude_e6 = in->latitude_e6;
    out->longitude_e6 = in->longitude_e6;
    if (in->position == MESHCORE_ADVERT_POSITION_APPROX) {
        out->latitude_e6 = round_to(in->latitude_e6, MESHCORE_MESH_AUTO_APPROX_E6);
        out->longitude_e6 = round_to(in->longitude_e6, MESHCORE_MESH_AUTO_APPROX_E6);
    }
    return true;
}

static int32_t gap(int32_t a, int32_t b) { return a > b ? a - b : b - a; }

static bool busy(meshcore_action_state_t st) { return st == MESHCORE_ACTION_QUEUED || st == MESHCORE_ACTION_RUNNING; }

/* Sends the advert position when it differs from the radio's. */
static bool step_location(meshcore_mesh_auto_t *s, meshcore_model_t *m, const meshcore_mesh_auto_input_t *in,
                          uint32_t now)
{
    const meshcore_advert_location_t *has = meshcore_model_advert_location(m);
    meshcore_advert_location_t want;
    if (has == NULL || busy(meshcore_model_advert_location_state(m)) || !meshcore_mesh_auto_location(in, &want))
        return false;
    bool send;
    if (want.share != has->share)
        send = true; /* the user changed the setting: at once */
    else if (!want.share)
        send = false; /* nothing shared: the coordinates do not matter */
    else {
        int32_t step = in->position == MESHCORE_ADVERT_POSITION_EXACT ? MESHCORE_MESH_AUTO_EXACT_STEP : 1;
        bool moved = gap(want.latitude_e6, has->latitude_e6) >= step || gap(want.longitude_e6, has->longitude_e6) >= step;
        bool rested = !s->has_location_ms || now - s->location_ms >= MESHCORE_MESH_AUTO_MOVE_MS;
        /* The first position (radio at 0,0) or a change of precision is not a move. */
        bool first = has->latitude_e6 == 0 && has->longitude_e6 == 0;
        send = moved && (rested || first || !s->has_location_ms);
    }
    if (!send || !meshcore_model_request_advert_location(m, &want))
        return false;
    s->has_location_ms = true;
    s->location_ms = now;
    return true;
}

static bool step_advert(meshcore_mesh_auto_t *s, meshcore_model_t *m, const meshcore_mesh_auto_input_t *in,
                        uint32_t now)
{
    uint32_t sent;
    if (meshcore_model_self_advert(m, &sent) && (!s->has_advert_ms || (int32_t)(sent - s->advert_ms) > 0)) {
        s->has_advert_ms = true; /* an advert by hand restarts the wait */
        s->advert_ms = sent;
    }
    if (in->advert_every_min == 0 || busy(meshcore_model_advert_state(m)) ||
        busy(meshcore_model_advert_location_state(m)))
        return false;
    uint32_t every = in->advert_every_min * 60000U;
    bool due = s->has_advert_ms && (int32_t)(s->advert_ms - s->connected_ms) >= 0
                   ? now - s->advert_ms >= every
                   : now - s->connected_ms >= MESHCORE_MESH_AUTO_FIRST_MS;
    if (!due || !meshcore_model_request_advert(m, MESHCORE_ADVERT_FLOOD))
        return false;
    s->has_advert_ms = true; /* counted from the ask: a failed send waits a whole period too */
    s->advert_ms = now;
    return true;
}

unsigned int meshcore_mesh_auto_step(meshcore_mesh_auto_t *s, meshcore_model_t *m, const meshcore_mesh_auto_input_t *in,
                                     uint32_t now)
{
    if (s == NULL || m == NULL || in == NULL)
        return 0;
    if (meshcore_model_link(m) != MESHCORE_LINK_CONNECTED) {
        s->connected = false;
        return 0;
    }
    if (!s->connected) {
        s->connected = true;
        s->connected_ms = now;
        s->has_location_ms = false; /* a radio that restarted: its settings read again */
    }
    unsigned int asked = 0;
    if (step_location(s, m, in, now))
        asked |= MESHCORE_MESH_AUTO_LOCATION;
    else if (step_advert(s, m, in, now))
        asked |= MESHCORE_MESH_AUTO_ADVERT;
    return asked;
}
