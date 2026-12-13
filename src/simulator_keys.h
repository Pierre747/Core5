#ifndef MESHCORE_SIMULATOR_KEYS_H
#define MESHCORE_SIMULATOR_KEYS_H
/* Developer keys of the SDL simulator (the device has none).
 *   F2: direct messages lose their acknowledgements (meshcore_sim_set_ack_loss),
 *       to try "Renvoyer"; press again to restore them.
 *   F3: while the QR scanner is shown, presents a demo code to it, in turn
 *       a contact ("Portable Delta") and the #marmande channel, as the
 *       camera driver will (the simulator has no camera).
 * One simulator per process: the state is module-wide. */
#include <stdbool.h>
#include <SDL.h>
#include "app/meshcore_sim.h"

/* Uses sim (borrowed, must outlive the binding) without watching SDL. */
void meshcore_simulator_keys_bind(meshcore_sim_t *sim);
/* bind + SDL event watch. The watch runs inside SDL_PollEvent (called by the
 * LVGL SDL driver on the LVGL thread) and only flips flags. */
bool meshcore_simulator_keys_attach(meshcore_sim_t *sim);
void meshcore_simulator_keys_detach(void);
/* Handles one event; true when it was a developer key. */
bool meshcore_simulator_keys_handle(const SDL_Event *event);
/* Hands a pending F3 code to the shown scanner; true when one was fed.
 * Call from the main loop, outside SDL event processing (LVGL objects). */
bool meshcore_simulator_keys_service(void);
/* Demo code number index (0: contact, 1: channel) into url; false if none. */
bool meshcore_simulator_keys_demo_code(unsigned int index, char *url, size_t size);
/* Window title when it changed since the last call (first call included),
 * NULL otherwise. Call from the main loop, outside SDL event processing. */
const char *meshcore_simulator_keys_title(void);
#endif
