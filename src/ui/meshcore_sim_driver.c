#include "meshcore_sim_driver.h"

static void tick(lv_timer_t *timer)
{
    meshcore_sim_driver_t *d = lv_timer_get_user_data(timer);
    uint32_t now = lv_tick_get();
    uint32_t elapsed = now - d->last_tick; /* wrap-safe */
    d->last_tick = now;
    meshcore_sim_advance(d->sim, elapsed);
}

bool meshcore_sim_driver_start(meshcore_sim_driver_t *d, meshcore_sim_t *sim)
{
    if (d == NULL || sim == NULL || d->timer != NULL)
        return false;
    d->sim = sim;
    d->last_tick = lv_tick_get();
    d->timer = lv_timer_create(tick, MESHCORE_SIM_DRIVER_PERIOD_MS, d);
    return d->timer != NULL;
}

void meshcore_sim_driver_stop(meshcore_sim_driver_t *d)
{
    if (d == NULL || d->timer == NULL)
        return;
    lv_timer_delete(d->timer);
    d->timer = NULL;
}
