#ifndef MESHCORE_SIM_DRIVER_H
#define MESHCORE_SIM_DRIVER_H
/* Advances a simulation from an LVGL timer, with the elapsed LVGL ticks.
 * Caller-owned storage, no allocation by this module besides the timer. */
#include "lvgl/lvgl.h"
#include "app/meshcore_sim.h"

#define MESHCORE_SIM_DRIVER_PERIOD_MS 250U

typedef struct {
    meshcore_sim_t *sim;
    lv_timer_t *timer;
    uint32_t last_tick;
} meshcore_sim_driver_t;

/* LVGL thread only. driver must be zero-initialized (static storage is);
 * sim must be started and outlive the driver. */
bool meshcore_sim_driver_start(meshcore_sim_driver_t *driver, meshcore_sim_t *sim);
void meshcore_sim_driver_stop(meshcore_sim_driver_t *driver);
#endif
