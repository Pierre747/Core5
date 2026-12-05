#include "simulator_keys.h"
#include <stdio.h>

#define WINDOW_TITLE "MeshCore T5 • CORE5"

static meshcore_sim_t *bound;
static bool title_dirty, watching;

void meshcore_simulator_keys_bind(meshcore_sim_t *sim)
{
    bound = sim;
    title_dirty = true;
}

static int watch(void *user_data, SDL_Event *event)
{
    (void)user_data;
    meshcore_simulator_keys_handle(event);
    return 0; /* observers return value is ignored by SDL */
}

bool meshcore_simulator_keys_attach(meshcore_sim_t *sim)
{
    meshcore_simulator_keys_bind(sim);
    if (!watching)
        SDL_AddEventWatch(watch, NULL);
    watching = true;
    puts("Simulateur MeshCore T5 : F2 bascule la perte des accusés des messages directs.");
    fflush(stdout);
    return sim != NULL;
}

void meshcore_simulator_keys_detach(void)
{
    if (watching)
        SDL_DelEventWatch(watch, NULL);
    watching = false;
    bound = NULL;
}

bool meshcore_simulator_keys_handle(const SDL_Event *event)
{
    if (bound == NULL || event == NULL || event->type != SDL_KEYDOWN || event->key.repeat != 0 ||
        event->key.keysym.sym != SDLK_F2)
        return false;
    bool lost = !meshcore_sim_ack_loss(bound);
    meshcore_sim_set_ack_loss(bound, lost);
    printf("F2 : accusés des messages directs %s\n", lost ? "PERDUS (Renvoyer à tester)" : "rétablis");
    fflush(stdout);
    title_dirty = true;
    return true;
}

const char *meshcore_simulator_keys_title(void)
{
    if (!title_dirty)
        return NULL;
    title_dirty = false;
    return meshcore_sim_ack_loss(bound) ? WINDOW_TITLE " — ACCUSÉS DM PERDUS (F2 pour rétablir)"
                                        : WINDOW_TITLE " — F2 : perdre les accusés DM";
}
