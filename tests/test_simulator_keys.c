/* Simulator developer keys: F2 toggles lost acknowledgements of DMs, F3
 * presents demo QR codes to the scanner. */
#include "simulator_keys.h"
#include "ui/meshcore_scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                                   \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                \
            exit(EXIT_FAILURE);                                                                            \
        }                                                                                                  \
    } while (0)

static SDL_Event key(SDL_EventType type, SDL_Keycode sym, Uint8 repeat)
{
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = type;
    e.key.type = type;
    e.key.repeat = repeat;
    e.key.keysym.sym = sym;
    return e;
}

int main(void)
{
    static meshcore_model_t model;
    static meshcore_sim_t sim;
    meshcore_model_init(&model);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 1));
    SDL_Event f2 = key(SDL_KEYDOWN, SDLK_F2, 0);

    /* Nothing bound: ignored. */
    CHECK(!meshcore_simulator_keys_handle(&f2));
    meshcore_simulator_keys_bind(&sim);
    const char *title = meshcore_simulator_keys_title();
    CHECK(title && strstr(title, "F2 : perdre les accusés DM"));
    CHECK(meshcore_simulator_keys_title() == NULL); /* unchanged */

    /* F2 down toggles; repeats, releases and other keys do nothing. */
    CHECK(meshcore_simulator_keys_handle(&f2) && meshcore_sim_ack_loss(&sim));
    title = meshcore_simulator_keys_title();
    CHECK(title && strstr(title, "ACCUSÉS DM PERDUS"));
    SDL_Event repeat = key(SDL_KEYDOWN, SDLK_F2, 1), up = key(SDL_KEYUP, SDLK_F2, 0), f3 = key(SDL_KEYDOWN, SDLK_F3, 0);
    CHECK(!meshcore_simulator_keys_handle(&repeat) && !meshcore_simulator_keys_handle(&up));
    CHECK(!meshcore_simulator_keys_handle(&f3) && !meshcore_simulator_keys_handle(NULL));
    CHECK(meshcore_sim_ack_loss(&sim) && meshcore_simulator_keys_title() == NULL);

    /* Effect: a DM sent now ends as not received. */
    size_t alpha = SIZE_MAX;
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i)
        if (meshcore_model_conversation(&model, i)->type == MESHCORE_CONVERSATION_DIRECT)
            alpha = i;
    uint32_t id = 0;
    CHECK(alpha != SIZE_MAX && meshcore_model_send_message(&model, alpha, "Test F2", 0, &id));
    for (unsigned int k = 0; k < MESHCORE_MODEL_DM_ATTEMPTS; ++k) /* tried again by itself (0.9.14) */
        meshcore_sim_advance(&sim, MESHCORE_SIM_ACK_MS + 250U);
    CHECK(meshcore_model_find_message(&model, id, NULL)->status == MESHCORE_MESSAGE_FAILED);

    /* F3: a demo code, only while the scanner is shown, fed from the loop. */
    char demo[MESHCORE_SHARE_URL_SIZE];
    meshcore_share_link_t link;
    CHECK(meshcore_simulator_keys_demo_code(0, demo, sizeof(demo)) && meshcore_share_parse(demo, &link));
    CHECK(link.kind == MESHCORE_SHARE_CONTACT && strcmp(link.name, "Portable Delta") == 0);
    CHECK(meshcore_simulator_keys_demo_code(1, demo, sizeof(demo)) && meshcore_share_parse(demo, &link));
    CHECK(link.kind == MESHCORE_SHARE_CHANNEL && strcmp(link.name, "#marmande") == 0);
    CHECK(!meshcore_simulator_keys_demo_code(2, demo, sizeof(demo)) && !meshcore_simulator_keys_demo_code(0, demo, 8));
    lv_init();
    lv_display_t *display = lv_display_create(1280, 720);
    lv_obj_t *scanner = display ? meshcore_scanner_create(lv_display_get_screen_active(display), false) : NULL;
    CHECK(scanner != NULL);
    meshcore_scanner_bind_model(scanner, &model);
    CHECK(!meshcore_simulator_keys_service()); /* nothing pending */
    meshcore_scanner_open(scanner);
    CHECK(meshcore_simulator_keys_handle(&f3) && meshcore_simulator_keys_service());
    meshcore_scanner_snapshot_t scan;
    CHECK(meshcore_scanner_snapshot(scanner, &scan) && scan.phase == MESHCORE_SCANNER_FOUND);
    CHECK(scan.link.kind == MESHCORE_SHARE_CONTACT);
    meshcore_scanner_close(scanner);
    meshcore_scanner_open(scanner);
    CHECK(meshcore_simulator_keys_handle(&f3) && meshcore_simulator_keys_service());
    CHECK(meshcore_scanner_snapshot(scanner, &scan) && scan.link.kind == MESHCORE_SHARE_CHANNEL); /* in turn */
    meshcore_scanner_close(scanner);
    CHECK(!meshcore_simulator_keys_handle(&f3)); /* closed: not a key any more */
    lv_obj_delete(scanner);
    CHECK(meshcore_scanner_active() == NULL);
    lv_display_delete(display);
    lv_deinit();

    /* Through SDL: the watch sees pushed events. */
    CHECK(SDL_Init(SDL_INIT_EVENTS) == 0);
    CHECK(meshcore_simulator_keys_attach(&sim));
    (void)meshcore_simulator_keys_title();
    CHECK(SDL_PushEvent(&f2) == 1);
    CHECK(!meshcore_sim_ack_loss(&sim)); /* restored */
    title = meshcore_simulator_keys_title();
    CHECK(title && strstr(title, "F2 : perdre les accusés DM"));
    meshcore_simulator_keys_detach();
    CHECK(SDL_PushEvent(&f2) == 1);
    CHECK(!meshcore_sim_ack_loss(&sim)); /* no longer watched */
    SDL_Quit();
    puts("Simulator keys: F2 toggles lost DM acknowledgements, F3 feeds demo QR codes, title follows");
    return EXIT_SUCCESS;
}
