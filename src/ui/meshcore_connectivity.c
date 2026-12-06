#include "meshcore_connectivity.h"
#include "meshcore_map.h"

#define STEP_MS 200U

static struct {
    meshcore_wifi_t *wifi;
    meshcore_model_t *model;
    lv_timer_t *timer;
    uint32_t generation;
    bool online, primed;
} c;

void meshcore_connectivity_step(void)
{
    if (c.wifi == NULL)
        return;
    meshcore_wifi_step(c.wifi, lv_tick_get());
    const meshcore_wifi_status_t *s = meshcore_wifi_status(c.wifi);
    bool online = meshcore_wifi_online(c.wifi);
    if (!c.primed || online != c.online) {
        c.online = online;
        meshcore_map_set_network(online); /* the downloader follows Internet, not the link */
    }
    if (!c.primed || s->generation != c.generation) {
        c.generation = s->generation;
        if (c.model != NULL) {
            static const meshcore_wifi_state_t states[] = {MESHCORE_WIFI_OFF, MESHCORE_WIFI_DISCONNECTED,
                                                           MESHCORE_WIFI_CONNECTING, MESHCORE_WIFI_CONNECTED};
            meshcore_model_set_wifi(c.model, states[s->link], s->link == MESHCORE_WIFI_LINK_CONNECTED, s->rssi);
        }
    }
    c.primed = true;
}

static void tick(lv_timer_t *timer)
{
    (void)timer;
    meshcore_connectivity_step();
}

bool meshcore_connectivity_start(meshcore_wifi_t *wifi, meshcore_model_t *model)
{
    if (wifi == NULL || c.timer != NULL)
        return false;
    c.wifi = wifi;
    c.model = model;
    c.primed = false;
    c.timer = lv_timer_create(tick, STEP_MS, NULL);
    if (c.timer == NULL) {
        c.wifi = NULL;
        return false;
    }
    meshcore_connectivity_step();
    return true;
}

void meshcore_connectivity_set_model(meshcore_model_t *model)
{
    c.model = model;
    c.primed = false;
}

void meshcore_connectivity_stop(void)
{
    if (c.timer != NULL)
        lv_timer_delete(c.timer);
    c.timer = NULL;
    c.wifi = NULL;
    c.model = NULL;
    c.primed = false;
}

meshcore_wifi_t *meshcore_connectivity_wifi(void) { return c.wifi; }
