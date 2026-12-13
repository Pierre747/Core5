#include "simulator_keys.h"
#include "app/meshcore_channel.h"
#include "app/meshcore_sha256.h"
#include "ui/meshcore_scanner.h"
#include <stdio.h>
#include <string.h>

#define WINDOW_TITLE "MeshCore T5 • CORE5"

static meshcore_sim_t *bound;
static bool title_dirty, watching, demo_pending;
static unsigned int demo_next;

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
    puts("Simulateur MeshCore T5 : F2 bascule la perte des accusés des messages directs ; "
         "F3 présente un QR de démo au scanner (Contacts).");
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
    if (bound == NULL || event == NULL || event->type != SDL_KEYDOWN || event->key.repeat != 0)
        return false;
    if (event->key.keysym.sym == SDLK_F3) {
        /* Only flags it: the scanner is fed from the main loop. */
        if (meshcore_scanner_active() == NULL)
            return false;
        demo_pending = true;
        return true;
    }
    if (event->key.keysym.sym != SDLK_F2)
        return false;
    bool lost = !meshcore_sim_ack_loss(bound);
    meshcore_sim_set_ack_loss(bound, lost);
    printf("F2 : accusés des messages directs %s\n", lost ? "PERDUS (Renvoyer à tester)" : "rétablis");
    fflush(stdout);
    title_dirty = true;
    return true;
}

bool meshcore_simulator_keys_demo_code(unsigned int index, char *url, size_t size)
{
    if (url == NULL || size < MESHCORE_SHARE_URL_SIZE)
        return false;
    if (index == 0) {
        static const char name[] = "Portable Delta";
        uint8_t key[32];
        meshcore_sha256((const uint8_t *)name, sizeof(name) - 1U, key); /* stable, unlike any sim node */
        return meshcore_contact_share_url(name, key, MESHCORE_NODE_CHAT, url, size);
    }
    uint8_t secret[MESHCORE_CHANNEL_SECRET_SIZE];
    return index == 1 && meshcore_channel_hashtag_secret("#marmande", secret) &&
           meshcore_channel_share_url("#marmande", secret, url, size);
}

bool meshcore_simulator_keys_service(void)
{
    if (!demo_pending)
        return false;
    demo_pending = false;
    char url[MESHCORE_SHARE_URL_SIZE];
    if (!meshcore_simulator_keys_demo_code(demo_next, url, sizeof(url)))
        return false;
    demo_next = (demo_next + 1U) % 2U;
    bool fed = meshcore_scanner_feed(meshcore_scanner_active(), url);
    printf("F3 : QR de démo %s\n", fed ? "présenté au scanner" : "ignoré (scanner occupé ou fermé)");
    fflush(stdout);
    return fed;
}

const char *meshcore_simulator_keys_title(void)
{
    if (!title_dirty)
        return NULL;
    title_dirty = false;
    return meshcore_sim_ack_loss(bound) ? WINDOW_TITLE " — ACCUSÉS DM PERDUS (F2 pour rétablir) — F3 : QR de démo"
                                        : WINDOW_TITLE " — F2 : perdre les accusés DM — F3 : QR de démo";
}
