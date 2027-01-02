/* The pictures of the documentation and of the README (0.9.43): every
 * screen of CORE5 as it is now, drawn by the same UI code as the Tab5, with
 * the simulator's invented mesh (no real name, network or position).
 *
 *     build/tests/capture_docs <folder>                 (French)
 *     CORE5_TEST_LANG=en build/tests/capture_docs <folder>
 *
 * Writes <folder>/<name>.bmp (1280 x 720); scripts/docs_images.py turns
 * them into the WebP pictures and animations of docs/images/. */
#define _POSIX_C_SOURCE 200809L
#include "simulator.h"
#include "ui/meshcore_boot_screen.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_workspace.h"
#include "ui/meshcore_messages.h"
#include "ui/meshcore_contacts.h"
#include "ui/meshcore_settings.h"
#include "ui/meshcore_wifi_settings.h"
#include "ui/meshcore_connectivity.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_node_sheet.h"
#include "ui/meshcore_admin_sheet.h"
#include "ui/meshcore_pointing_sheet.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_radio_sheet.h"
#include "ui/meshcore_setup.h"
#include "ui/meshcore_wipe_sheet.h"
#include "ui/meshcore_motion.h"
#include "ui/meshcore_ble_panel.h"
#include "ui/meshcore_pinpad.h"
#include "ui/meshcore_notify.h"
#include "ui/meshcore_message_info.h"
#include "ui/meshcore_text_prompt.h"
#include "ui/meshcore_theme.h"
#include "ui/meshcore_night.h"
#include "app/meshcore_sim.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_version.h"
#include "app/meshcore_path.h"
#include "app/meshcore_ble_link.h"
#include "app/meshcore_radio_link.h"
#include "ui_test_helpers.h"
#include <SDL.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }
static lv_display_t *display;
static const char *folder;

static void advance(uint32_t target)
{
    while (now < target) {
        now += LV_MIN(8U, target - now);
        lv_timer_handler();
    }
}

/* 1.0.12: the same screen through the night vision filter, as the Tab5's
 * flush draws it (with the DAY theme, turned over first). */
static void save_night(const char *name)
{
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/%s.bmp", folder, name);
    CHECK(n > 0 && (size_t)n < sizeof(path));
    lv_refr_now(display);
    lv_draw_buf_t *b = lv_display_get_buf_active(display);
    CHECK(b && b->header.cf == LV_COLOR_FORMAT_RGB565);
    size_t bytes = (size_t)b->header.stride * 720U;
    uint8_t *copy = malloc(bytes);
    CHECK(copy != NULL);
    memcpy(copy, b->data, bytes);
    meshcore_night_set_light(meshcore_theme_used() == MESHCORE_PALETTE_DAY);
    meshcore_night_rgb565(copy, 1280, 720, b->header.stride);
    meshcore_night_set_light(false);
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(copy, 1280, 720, 16, (int)b->header.stride,
                                                              SDL_PIXELFORMAT_RGB565);
    CHECK(surface);
    CHECK(SDL_SaveBMP(surface, path) == 0);
    SDL_FreeSurface(surface);
    free(copy);
}

static void save(const char *name)
{
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/%s.bmp", folder, name);
    CHECK(n > 0 && (size_t)n < sizeof(path));
    lv_refr_now(display);
    lv_draw_buf_t *b = lv_display_get_buf_active(display);
    CHECK(b && b->header.cf == LV_COLOR_FORMAT_RGB565);
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(b->data, 1280, 720, 16, (int)b->header.stride,
                                                              SDL_PIXELFORMAT_RGB565);
    CHECK(surface);
    CHECK(SDL_SaveBMP(surface, path) == 0);
    SDL_FreeSurface(surface);
}

/* Animations: frames <anim>-NN.bmp and <anim>.txt (one "name ms" per
 * frame: how long it stays), put together by scripts/docs_images.py. */
static struct {
    FILE *list;
    char name[32];
    unsigned int count;
} anim;

static void anim_begin(const char *name)
{
    char path[512];
    snprintf(anim.name, sizeof(anim.name), "%s", name);
    anim.count = 0;
    snprintf(path, sizeof(path), "%s/%s.txt", folder, name);
    anim.list = fopen(path, "w");
    CHECK(anim.list != NULL);
}

static void frame(unsigned int ms)
{
    char name[48];
    snprintf(name, sizeof(name), "%s-%02u", anim.name, anim.count++);
    save(name);
    fprintf(anim.list, "%s %u\n", name, ms);
}

static void anim_end(void)
{
    fclose(anim.list);
    anim.list = NULL;
}

static void tap(lv_obj_t *obj)
{
    CHECK(obj != NULL);
    lv_obj_send_event(obj, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(obj, LV_EVENT_RELEASED, NULL);
    lv_obj_send_event(obj, LV_EVENT_CLICKED, NULL);
}

static lv_obj_t *find_class(lv_obj_t *root, const lv_obj_class_t *cls)
{
    if (lv_obj_check_type(root, cls))
        return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t *found = find_class(lv_obj_get_child(root, (int32_t)i), cls);
        if (found)
            return found;
    }
    return NULL;
}

static size_t conversation_named(const meshcore_model_t *model, const char *name)
{
    for (size_t i = 0; i < meshcore_model_conversation_count(model); ++i)
        if (strcmp(meshcore_model_conversation(model, i)->name, name) == 0)
            return i;
    return SIZE_MAX;
}

static bool capture_memory(meshcore_device_memory_t *out)
{ /* as in a Tab5 log of 0.9.43 */
    out->ram = (meshcore_space_t){142U * 1024U, 512U * 1024U};
    out->ram_lowest = 59U * 1024U;
    out->psram = (meshcore_space_t){18057ULL * 1024U, 32533ULL * 1024U};
    out->card = (meshcore_space_t){58120ULL << 20, 60906ULL << 20};
    return true;
}

/* A companion paired over Bluetooth, as the Tab5's firmware publishes it. */
static void bluetooth_companion(void)
{
    static meshcore_ble_status_t ble;
    memset(&ble, 0, sizeof(ble));
    ble.available = true;
    ble.state = MESHCORE_BLE_READY;
    ble.has_peer_rssi = true;
    ble.peer_rssi = -61;
    snprintf(ble.peer_name, sizeof(ble.peer_name), "MeshCore-T5 Demo");
    snprintf(ble.peer_address, sizeof(ble.peer_address), "C0:FF:EE:00:05:43");
    ble.found_count = 1;
    snprintf(ble.found[0].name, sizeof(ble.found[0].name), "MeshCore-T5 Demo");
    snprintf(ble.found[0].address, sizeof(ble.found[0].address), "C0:FF:EE:00:05:43");
    ble.found[0].rssi = -61;
    ble.searches = 1;
    meshcore_ble_publish(&ble);
    static meshcore_radio_link_status_t link;
    memset(&link, 0, sizeof(link));
    link.available = true;
    link.port = MESHCORE_RADIO_PORT_BLE;
    link.ready = true;
    link.mode = MESHCORE_RADIO_LINK_BLUETOOTH;
    snprintf(link.device, sizeof(link.device), "MeshCore-T5 Demo");
    link.battery_mv = 3920;
    meshcore_radio_link_publish(&link);
    meshcore_prefs_t p = *meshcore_device_prefs();
    p.radio_link = MESHCORE_RADIO_LINK_BLUETOOTH;
    meshcore_device_set_prefs(&p);
}

static uint32_t banner_id; /* 0.9.44: the message whose Info is shown */

static lv_obj_t *find_bubble(lv_obj_t *root, uint32_t id)
{
    if (lv_obj_is_clickable(root) && (uint32_t)(uintptr_t)lv_obj_get_user_data(root) == id &&
        lv_obj_get_child_count(root) >= 1 && lv_obj_check_type(lv_obj_get_child(root, 0), &lv_label_class))
        return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t *found = find_bubble(lv_obj_get_child(root, (int32_t)i), id);
        if (found)
            return found;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    folder = argv[1];
    const char *lang = getenv("CORE5_TEST_LANG");
    bool english = lang != NULL && strcmp(lang, "en") == 0;
    lv_init();
    /* As on the Tab5 (tab5_main.c): no continuous animation, the Home
     * scope a still cloud of dots, no sweep. */
    meshcore_motion_set_animated(false);
    display = meshcore_simulator_create(1);
    CHECK(display);
    lv_tick_set_cb(clock_now);
    /* 1.0.7: CORE5_PALETTE=amber|glacier|day, the pictures of a theme. */
    const char *palette = getenv("CORE5_PALETTE");
    static const char *const palettes[] = {"violet", "amber", "glacier", "day"};
    for (unsigned int i = 0; palette != NULL && i < MESHCORE_PALETTE_COUNT; ++i)
        if (strcmp(palette, palettes[i]) == 0)
            meshcore_theme_use((meshcore_palette_t)i);
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(nav);
    static meshcore_model_t model;
    static meshcore_sim_t sim;
    meshcore_model_init(&model);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 1));
    CHECK(meshcore_sim_set_wall_clock(&sim, 14 * 60 + 32));
    /* Drawn as on the Tab5: no "SIMULATION" tag (the data stays invented). */
    meshcore_model_set_simulated(&model, false);
    CHECK(meshcore_navigation_bind_model(nav, &model));
    for (lv_indev_t *input = lv_indev_get_next(NULL); input; input = lv_indev_get_next(input))
        if (lv_indev_get_type(input) == LV_INDEV_TYPE_POINTER) {
            lv_obj_t *cursor = lv_indev_get_cursor(input);
            if (cursor)
                lv_obj_set_hidden(cursor, true);
            lv_indev_set_cursor(input, NULL);
        }
    lv_obj_t *screen = lv_display_get_screen_active(display);
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t *child = lv_obj_get_child(screen, (int32_t)i);
        if (child != nav)
            lv_obj_set_hidden(child, true);
    }
    {
        meshcore_prefs_t p = *meshcore_device_prefs();
        snprintf(p.language, sizeof(p.language), "%s", english ? "en" : lang != NULL && strlen(lang) == 2 ? lang : "fr");
        p.clock_24h = !english;
        meshcore_device_set_prefs(&p);
    }
    /* A fixed position among the simulated nodes (never on the mesh). */
    {
        meshcore_map_config_t c = *meshcore_map_config();
        c.fixed_set = true;
        c.fixed = (meshcore_geo_point_t){44.9930, 4.9890};
        meshcore_map_set_config(&c);
    }
    /* Wi-Fi joined first: the status bar and the Options show it. */
    static meshcore_wifi_sim_t wsim;
    static meshcore_wifi_memory_t wmem;
    static meshcore_wifi_t wifi;
    meshcore_wifi_backend_t wb = meshcore_wifi_sim_backend(&wsim);
    meshcore_wifi_store_t wst = meshcore_wifi_memory_store(&wmem);
    meshcore_wifi_init(&wifi, &wb, &wst, NULL);
    CHECK(meshcore_connectivity_start(&wifi, &model));
    meshcore_wifi_enable(&wifi, true);
    meshcore_wifi_scan(&wifi);
    advance(now + 1200);
    meshcore_wifi_connect(&wifi, "Core5-Atelier", MESHCORE_WIFI_SIM_PASSWORD);
    advance(now + 1800);
    /* Animation: pairing a Bluetooth companion from the RADIO window. */
    {
        meshcore_prefs_t p = *meshcore_device_prefs();
        p.radio_link = MESHCORE_RADIO_LINK_AUTO;
        meshcore_device_set_prefs(&p);
        CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
        advance(now + 1200);
        CHECK(meshcore_radio_sheet_open(false) != NULL);
        advance(now + 400);
        anim_begin("anim-bluetooth");
        frame(1400);
        meshcore_radio_sheet_snapshot_t rs;
        CHECK(meshcore_radio_sheet_snapshot(&rs));
        meshcore_ble_status_t bs = {.available = true, .state = MESHCORE_BLE_SCANNING};
        meshcore_ble_publish(&bs);
        tap(rs.modes[MESHCORE_RADIO_LINK_BLUETOOTH]);
        advance(now + 400);
        CHECK(meshcore_radio_sheet_snapshot(&rs));
        meshcore_ble_panel_update(rs.ble);
        advance(now + 200);
        frame(900);
        static const struct {
            const char *name, *address;
            int8_t rssi;
        } seen[] = {{"MeshCore-T5 Demo", "C0:FF:EE:00:05:43", -61}, {"MeshCore-Atelier", "C0:FF:EE:00:07:12", -78}};
        for (size_t i = 0; i < 2; ++i) {
            snprintf(bs.found[i].name, sizeof(bs.found[i].name), "%s", seen[i].name);
            snprintf(bs.found[i].address, sizeof(bs.found[i].address), "%s", seen[i].address);
            bs.found[i].rssi = seen[i].rssi;
            bs.found_count = i + 1;
            meshcore_ble_publish(&bs);
            meshcore_ble_panel_update(rs.ble);
            advance(now + 300);
            frame(800);
        }
        bs.state = MESHCORE_BLE_IDLE;
        bs.searches = 1;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(rs.ble);
        advance(now + 300);
        frame(1200);
        meshcore_ble_panel_snapshot_t b;
        CHECK(meshcore_ble_panel_snapshot(rs.ble, &b) && b.found[0] != NULL);
        tap(b.found[0]);
        advance(now + 300);
        frame(1000);
        CHECK(meshcore_ble_panel_snapshot(rs.ble, &b) && b.pin_shown);
        for (const char *d = "123456"; *d != '\0'; ++d) {
            tap(meshcore_pinpad_key(b.pad, *d));
            advance(now + 120);
            frame(*(d + 1) == '\0' ? 700 : 260);
        }
        tap(meshcore_pinpad_key(b.pad, '>'));
        bs.state = MESHCORE_BLE_CONNECTING;
        snprintf(bs.peer_name, sizeof(bs.peer_name), "%s", seen[0].name);
        snprintf(bs.peer_address, sizeof(bs.peer_address), "%s", seen[0].address);
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(rs.ble);
        advance(now + 300);
        frame(900);
        bs.state = MESHCORE_BLE_PAIRING;
        meshcore_ble_publish(&bs);
        meshcore_ble_panel_update(rs.ble);
        advance(now + 300);
        frame(900);
        bluetooth_companion();
        meshcore_ble_panel_update(rs.ble);
        advance(now + 700);
        frame(2600);
        anim_end();
        meshcore_ble_request_t rq;
        while (meshcore_ble_take_request(&rq))
            ;
        lv_obj_delete(meshcore_radio_sheet_current());
        advance(now + 300);
    }
    bluetooth_companion();
    advance(now + 600);

    /* The start: the boot screen step by step (the README's animation),
     * its ring filling, then the closing screen. */
    {
        lv_obj_t *boot = meshcore_boot_screen_create(lv_display_get_layer_top(display), false, MESHCORE_CORE5_VERSION);
        CHECK(boot);
        static const char *const steps[] = {N_("Screen"), N_("Storage"), N_("Speaker"), N_("Keys"), N_("Wi-Fi module"),
                                            N_("Screens"), N_("Message history"), N_("GPS"), N_("LoRa radio")};
        for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i)
            CHECK(meshcore_boot_screen_add(boot, _(steps[i])) == (int)i);
        char size[48], back[48];
        snprintf(size, sizeof(size), _("microSD, %s"), "59.4 GB");
        snprintf(back, sizeof(back), _("%u message(s) back"), 4U);
        const char *const details[] = {"ST7121", size, "ES8388", _("on the microSD"),
                                       _("ESP32-C6 waking up, it goes on by itself"), NULL, back,
                                       _("listening"), _("looking for the radio module, it goes on by itself")};
        for (int i = 0; i < 9; ++i) {
            CHECK(meshcore_boot_screen_set(boot, i, MESHCORE_BOOT_RUNNING, NULL));
            advance(now + 300);
            char name[32];
            snprintf(name, sizeof(name), "boot-%d", i);
            save(name);
            meshcore_boot_screen_set(boot, i, i == 8 ? MESHCORE_BOOT_RUNNING : MESHCORE_BOOT_DONE, details[i]);
        }
        advance(now + 300);
        save("boot-9");
        for (int i = 0; i < 9; ++i)
            meshcore_boot_screen_set(boot, i, i < 6 ? MESHCORE_BOOT_DONE : i == 6 ? MESHCORE_BOOT_RUNNING : MESHCORE_BOOT_WAITING,
                                     i < 6 ? details[i] : NULL);
        advance(now + 600);
        save("boot-screen");
        lv_obj_delete(boot);
        lv_obj_t *bye = meshcore_boot_screen_farewell(lv_display_get_layer_top(display), false, _("CORE5 restarts…"));
        CHECK(bye);
        advance(now + 400);
        save("farewell");
        lv_obj_delete(bye);
        advance(now + 200);
    }

    /* Home with the nodes heard after an advert, then the pages. */
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_ZERO_HOP));
    for (int k = 0; k < 40; ++k) {
        meshcore_sim_advance(&sim, 200);
        advance(now + 200);
    }
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    advance(now + 1400);
    save("home");
    /* Animation: a message arrives, its banner slides in (0.9.42). */
    {
        anim_begin("anim-banner");
        frame(1000);
        size_t team = conversation_named(&model, "Équipe secours");
        CHECK(team != SIZE_MAX);
        meshcore_reception_t rx = {.has_snr = true, .snr_quarter_db = -14, .sent_epoch = 0};
        CHECK(meshcore_model_receive_message_with(&model, team, "Portable Bravo",
                                                  english ? "At the bridge in 10 min, who joins?"
                                                          : "Au pont dans 10 min, qui vient ?",
                                                  2, &rx, meshcore_sim_clock(&sim), &banner_id));
        /* 0.9.44: what the radio heard of it, for its Info: two copies,
         * through two repeaters, then one (2-byte identifiers). */
        uint8_t way[4];
        size_t got = 0;
        for (int placed = 1; placed >= 0; --placed) /* placed ones first */
            for (size_t i = 0; i < meshcore_model_node_count(&model) && got < 2; ++i) {
                const meshcore_node_t *n = meshcore_model_node(&model, i);
                if (n->type == MESHCORE_NODE_REPEATER && n->has_location == (placed == 1)) {
                    way[2 * got] = n->key[0];
                    way[2 * got + 1] = n->key[1];
                    ++got;
                }
            }
        if (got == 2) {
            CHECK(meshcore_model_message_copy(&model, banner_id, 0x5A5A, way, 2, 2, -14, -97));
            CHECK(meshcore_model_message_copy(&model, banner_id, 0x5A5A, way + 2, 2, 1, -2, -88));
        }
        for (int k = 0; k < 7; ++k) {
            advance(now + 30);
            frame(40);
        }
        advance(now + 300);
        frame(2600);
        anim_end();
        meshcore_notify_hide(meshcore_navigation_get_notify(nav));
        advance(now + 600);
    }
    CHECK(meshcore_radio_sheet_open(false) != NULL);
    advance(now + 400);
    save("radio-sheet");
    lv_obj_delete(meshcore_radio_sheet_current());
    advance(now + 300);

    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_MESSAGES));
    lv_obj_t *messages = meshcore_navigation_get_messages(nav);
    advance(now + 1400);
    save("messages");
    meshcore_messages_set_filter(messages, MESHCORE_CONVERSATION_DIRECT);
    CHECK(meshcore_messages_open(messages, conversation_named(&model, "Portable Alpha")));
    advance(now + 400);
    save("conversation");
    lv_obj_t *stage = meshcore_workspace_stage(lv_obj_get_parent(lv_obj_get_parent(messages)));
    lv_obj_t *input = find_class(stage, &lv_textarea_class);
    CHECK(input);
    lv_obj_send_event(input, LV_EVENT_CLICKED, NULL);
    lv_textarea_set_text(input, english ? "On my way, see you at the bridge 👋" : "J'arrive, on se retrouve au pont 👋");
    advance(now + 400);
    save("keyboard");
    lv_textarea_set_text(input, "");
    meshcore_messages_close(messages);
    advance(now + 300);
    /* 0.9.44: a long press on a received message, Info. */
    {
        meshcore_messages_set_filter(messages, MESHCORE_CONVERSATION_CHANNEL);
        CHECK(meshcore_messages_open(messages, conversation_named(&model, "Équipe secours")));
        advance(now + 600);
        anim_begin("anim-info");
        frame(1400);
        lv_obj_t *bubble = find_bubble(lv_display_get_screen_active(display), banner_id);
        CHECK(bubble != NULL);
        lv_obj_send_event(bubble, LV_EVENT_LONG_PRESSED, NULL);
        advance(now + 200);
        frame(1500);
        meshcore_messages_snapshot_t ms;
        CHECK(meshcore_messages_snapshot(messages, &ms) && ms.menu_info != NULL);
        lv_obj_send_event(ms.menu_info, LV_EVENT_CLICKED, NULL);
        advance(now + 500);
        frame(4200);
        anim_end();
        save("message-info");
        lv_obj_delete(meshcore_message_info_current());
        advance(now + 200);
        /* 0.9.44: the quick replies, beside the field. */
        CHECK(meshcore_messages_snapshot(messages, &ms) && ms.quick != NULL);
        lv_obj_send_event(ms.quick, LV_EVENT_CLICKED, NULL);
        advance(now + 300);
        save("quick-replies");
        CHECK(meshcore_messages_snapshot(messages, &ms) && ms.reply_items[2] != NULL);
        lv_obj_send_event(ms.reply_items[2], LV_EVENT_CLICKED, NULL);
        advance(now + 300);
        save("quick-reply-chosen");
        /* 1.2.2: a position received (SUR LA CARTE under it), mine put into
         * the field with the 📍 key, then the received one on the map. */
        lv_textarea_set_text(find_class(stage, &lv_textarea_class), "");
        {
            size_t team = conversation_named(&model, "Équipe secours");
            meshcore_reception_t prx = {.has_snr = true, .snr_quarter_db = 18, .sent_epoch = 0};
            uint32_t pos_id = 0;
            CHECK(meshcore_model_receive_message_with(&model, team, "Portable Bravo",
                                                      english ? "I'm at the car park: 45.00612 N, 4.99538 E"
                                                              : "Je suis au parking : 45.00612 N, 4.99538 E",
                                                      2, &prx, meshcore_sim_clock(&sim), &pos_id));
            advance(now + 400);
            meshcore_geo_point_t spot = {45.00214, 5.00431};
            CHECK(meshcore_map_point_at(spot));
            CHECK(meshcore_messages_snapshot(messages, &ms) && ms.where != NULL);
            lv_textarea_set_text(find_class(stage, &lv_textarea_class), english ? "Coming, I'm here:" : "J'arrive, je suis ici :");
            lv_obj_send_event(ms.where, LV_EVENT_CLICKED, NULL);
            advance(now + 400);
            save("position-share");
            lv_textarea_set_text(find_class(stage, &lv_textarea_class), "");
            CHECK(meshcore_messages_snapshot(messages, &ms) && ms.position_chip != NULL);
            lv_obj_send_event(ms.position_chip, LV_EVENT_CLICKED, NULL);
            advance(now + 1600);
            save("position-map");
            meshcore_map_clear_path();
            meshcore_map_forget_pointed();
            CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_MESSAGES));
            advance(now + 300);
        }
        meshcore_messages_close(messages);
        advance(now + 300);
    }
    meshcore_messages_set_filter(messages, MESHCORE_CONVERSATION_CHANNEL);
    advance(now + 300);

    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_CONTACTS));
    lv_obj_t *contacts = meshcore_navigation_get_contacts(nav);
    lv_obj_t *contacts_page = lv_obj_get_parent(lv_obj_get_parent(contacts));
    advance(now + 1400);
    save("contacts");
    /* Animation: DISCOVER listens, the nodes in range answer. */
    {
        anim_begin("anim-discover");
        frame(900);
        tap(lv_obj_get_parent(find_text(contacts_page, "DISCOVER")));
        for (int k = 0; k < 14; ++k) {
            meshcore_sim_advance(&sim, 250);
            advance(now + 250);
            frame(160);
        }
        advance(now + 800);
        frame(2200);
        anim_end();
    }
    meshcore_contacts_snapshot_t cs;
    CHECK(meshcore_contacts_snapshot(contacts, &cs));
    lv_obj_send_event(lv_obj_get_parent(find_text(contacts_page, "Relais Crête")), LV_EVENT_CLICKED, NULL);
    advance(now + 50);
    {
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown);
        lv_obj_send_event(ns.request, LV_EVENT_CLICKED, NULL);
        meshcore_sim_advance(&sim, MESHCORE_SIM_STATUS_MS + 50U);
        advance(now + 200);
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown);
        lv_obj_send_event(ns.trace, LV_EVENT_CLICKED, NULL);
        meshcore_sim_advance(&sim, MESHCORE_SIM_TRACE_MS + 50U);
    }
    advance(now + 400);
    save("node-sheet");
    /* 1.2.0: the repeater's administration: the login, then the console. */
    {
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.admin != NULL);
        lv_obj_send_event(ns.admin, LV_EVENT_CLICKED, NULL);
        advance(now + 100);
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns));
        meshcore_admin_sheet_snapshot_t as;
        CHECK(meshcore_admin_sheet_snapshot(ns.admin_sheet, &as) && as.shown);
        lv_textarea_set_text(as.password, "root42");
        advance(now + 300);
        save("admin-login");
        tap(as.connect);
        meshcore_sim_advance(&sim, MESHCORE_SIM_ADMIN_MS + 50U);
        advance(now + 200);
        for (int k = 0; k < 3; ++k) {
            tap(as.quick[k == 2 ? 2 : k]);
            meshcore_sim_advance(&sim, MESHCORE_SIM_ADMIN_MS + 50U);
            advance(now + 200);
        }
        lv_textarea_set_text(as.input, "get radio");
        tap(as.send);
        meshcore_sim_advance(&sim, MESHCORE_SIM_ADMIN_MS + 50U);
        advance(now + 200);
        lv_textarea_set_text(as.input, "set advert.interval 240");
        advance(now + 300);
        save("admin-console");
        lv_textarea_set_text(as.input, "");
        tap(as.quick[9]); /* LOG OUT */
        tap(as.close);
        advance(now + 300);
    }
    /* 1.2.1: antenna pointing, a few measures in. */
    {
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.point != NULL);
        lv_obj_send_event(ns.point, LV_EVENT_CLICKED, NULL);
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.point_sheet != NULL);
        for (int k = 0; k < 7; ++k) {
            meshcore_sim_advance(&sim, MESHCORE_SIM_TRACE_MS + 100U);
            meshcore_pointing_sheet_update(ns.point_sheet, lv_tick_get() + (uint32_t)k * 4000U);
            meshcore_sim_advance(&sim, MESHCORE_POINTING_PAUSE_MS + 100U);
            meshcore_pointing_sheet_update(ns.point_sheet, lv_tick_get() + (uint32_t)k * 4000U + 3000U);
        }
        advance(now + 300);
        save("pointing");
        meshcore_pointing_sheet_snapshot_t ps;
        CHECK(meshcore_pointing_sheet_snapshot(ns.point_sheet, &ps));
        tap(ps.close);
        advance(now + 300);
    }
    meshcore_contacts_dismiss(contacts);
    advance(now + 300);
    /* 0.9.44: a repeater renamed on this Tab5 only. */
    {
        const meshcore_node_t *vallee = NULL;
        for (size_t i = 0; i < meshcore_model_node_count(&model) && vallee == NULL; ++i)
            if (strcmp(meshcore_model_node(&model, i)->name, "Relais Vallée") == 0)
                vallee = meshcore_model_node(&model, i);
        CHECK(vallee != NULL && meshcore_node_sheet_open(cs.node_sheet, vallee->key));
        advance(now + 50);
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown && ns.rename != NULL);
        lv_obj_send_event(ns.rename, LV_EVENT_CLICKED, NULL);
        meshcore_text_prompt_snapshot_t tp;
        CHECK(meshcore_text_prompt_snapshot(&tp));
        lv_textarea_set_text(tp.field, english ? "Church tower relay" : "Relais du clocher");
        advance(now + 300);
        save("rename");
        lv_obj_send_event(tp.save, LV_EVENT_CLICKED, NULL);
        advance(now + 300);
        save("node-sheet-renamed");
        meshcore_contacts_dismiss(contacts);
        advance(now + 1300);
        save("contacts-renamed");
        CHECK(meshcore_model_set_alias(&model, vallee->key, NULL)); /* the other pictures keep its name */
        advance(now + 300);
    }
    /* Animation: a repeater's sheet, TRACE-ROUTE, the answer hop by hop. */
    {
        lv_obj_send_event(lv_obj_get_parent(find_text(contacts_page, "Relais Vallée")), LV_EVENT_CLICKED, NULL);
        advance(now + 300);
        anim_begin("anim-trace");
        frame(1400);
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown);
        tap(ns.trace);
        advance(now + 200);
        frame(700);
        for (int k = 0; k < 4; ++k) {
            meshcore_sim_advance(&sim, MESHCORE_SIM_TRACE_MS / 4U);
            advance(now + 150);
            frame(300);
        }
        meshcore_sim_advance(&sim, 100U);
        advance(now + 300);
        frame(2800);
        anim_end();
        meshcore_contacts_dismiss(contacts);
        advance(now + 300);
    }
    lv_obj_send_event(cs.qr_button, LV_EVENT_CLICKED, NULL);
    advance(now + 400);
    save("my-qr");
    meshcore_contacts_dismiss(contacts);
    advance(now + 300);

    /* Animation: a contact reached through repeaters, SUR LA CARTE, its
     * route drawn on the map (0.9.41). */
    {
        const meshcore_node_t *target = NULL;
        for (size_t i = 0; i < meshcore_model_node_count(&model) && target == NULL; ++i) {
            const meshcore_node_t *nd = meshcore_model_node(&model, i);
            if (nd->type == MESHCORE_NODE_CHAT && nd->has_path && nd->path_hops > 0)
                target = nd;
        }
        CHECK(target != NULL);
        /* A long press opens a contact's sheet (a touch, its conversation). */
        CHECK(meshcore_node_sheet_open(cs.node_sheet, target->key));
        advance(now + 400);
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown && ns.on_map != NULL);
        anim_begin("anim-route");
        frame(1800);
        tap(ns.on_map);
        for (int k = 0; k < 6; ++k) {
            advance(now + 120);
            frame(90);
        }
        advance(now + 1200);
        frame(3200);
        anim_end();
        meshcore_map_clear_path();
        advance(now + 300);
        CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_CONTACTS));
        advance(now + 600);
    }
    /* The map: the nodes where they advertise, then a message's path
     * through three repeaters. */
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_MAP));
    advance(now + 1400);
    save("map");
    {
        /* The placed repeaters, nearest first: the path goes outwards. */
        meshcore_geo_point_t here = {44.9930, 4.9890};
        const meshcore_node_t *picked[3] = {NULL, NULL, NULL};
        double picked_d[3] = {0, 0, 0};
        size_t n = 0;
        for (size_t i = 0; i < meshcore_model_node_count(&model); ++i) {
            const meshcore_node_t *node = meshcore_model_node(&model, i);
            if (node->type != MESHCORE_NODE_REPEATER || !node->has_location)
                continue;
            double dy = node->latitude_e6 / 1e6 - here.latitude, dx = node->longitude_e6 / 1e6 - here.longitude;
            double d = dx * dx + dy * dy;
            size_t at = n < 3 ? n++ : 3;
            if (at == 3) {
                if (d >= picked_d[2])
                    continue;
                at = 2;
            }
            while (at > 0 && picked_d[at - 1] > d) {
                picked[at] = picked[at - 1];
                picked_d[at] = picked_d[at - 1];
                --at;
            }
            picked[at] = node;
            picked_d[at] = d;
        }
        CHECK(n >= 1);
        uint8_t hashes[6]; /* 2 bytes: every simulated key starts with C0 */
        for (size_t i = 0; i < n; ++i) {
            hashes[2 * i] = picked[i]->key[0];
            hashes[2 * i + 1] = picked[i]->key[1];
        }
        static meshcore_path_t path;
        CHECK(meshcore_path_resolve(&model, hashes, 2, (uint8_t)n, &path) == n);
        char title[96];
        snprintf(title, sizeof(title), _("Path: %u repeater(s), %u on the map"), (unsigned int)path.count,
                 (unsigned int)path.placed);
        meshcore_map_show_path(&path, title);
        advance(now + 1600);
        save("map-path");
        meshcore_map_clear_path();
        advance(now + 300);
    }

    /* Options and their pages. */
    meshcore_device_set_memory_hook(capture_memory);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS));
    lv_obj_t *settings = meshcore_navigation_get_settings(nav);
    advance(now + 1400);
    save("options");
    save_night("options-night"); /* 1.0.12 */
    static const struct {
        int category;
        const char *name;
    } pages[] = {{MESHCORE_OPTIONS_RADIO, "options-radio"},      {MESHCORE_OPTIONS_SCREEN, "options-screen"},
                 {MESHCORE_OPTIONS_POSITION, "options-position"}, {MESHCORE_OPTIONS_ABOUT, "options-update"},
                 {MESHCORE_OPTIONS_DIAGNOSTIC, "options-diagnostic"}};
    for (size_t i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i) {
        CHECK(meshcore_settings_open(settings, pages[i].category));
        advance(now + 1200);
        save(pages[i].name);
    }
    {
        lv_obj_t *section = meshcore_settings_wifi(settings);
        meshcore_wifi_settings_snapshot_t w;
        CHECK(meshcore_wifi_settings_open(section) && meshcore_wifi_settings_snapshot(section, &w));
        advance(now + 500);
        save("options-wifi");
        meshcore_wifi_settings_dismiss(section);
        advance(now + 200);
    }
    {
        static const struct {
            const char *rel;
            size_t bytes;
        } sample[] = {{"core5/cache/carto/dark_all/12/2040/1480.png", 48000},
                      {"core5/cache/carto/dark_all/12/2041/1480.png", 51000},
                      {"core5/cache/osm/standard/11/1020/740.png", 39000},
                      {"core5/history/k0102030405aa.bin", 12000},
                      {"core5/logs/core5-log-001.txt", 30000},
                      {"core5/backup/core5-backup-001.txt", 900},
                      {"core5/lang/fr.lang", 61000},
                      {"core5/config/prefs.txt", 400}};
        static char card[64] = "/tmp/core5-docs-XXXXXX";
        CHECK(mkdtemp(card) != NULL);
        static unsigned char fill[64000];
        for (size_t i = 0; i < sizeof(sample) / sizeof(sample[0]); ++i) {
            char path[256];
            snprintf(path, sizeof(path), "%s/%s", card, sample[i].rel);
            CHECK(meshcore_storage_write_atomic(path, fill, sample[i].bytes));
        }
        meshcore_device_set_storage(card);
        CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_STORAGE));
        for (int i = 0; i < 100; ++i) { /* the walk runs in its own thread */
            advance(now + 50);
            SDL_Delay(10);
        }
        advance(now + 1200);
        save("options-storage");
        meshcore_device_set_storage(NULL);
        meshcore_storage_remove_tree(card);
    }
    {
        /* 0.9.44: Keyboard and language, scrolled to the quick replies. */
        CHECK(meshcore_settings_open(settings, MESHCORE_OPTIONS_KEYBOARD));
        advance(now + 800);
        save("options-keyboard"); /* 1.0.12: the language packs, the Chinese characters */
        meshcore_settings_snapshot_t st;
        CHECK(meshcore_settings_snapshot(settings, &st) && st.quick_replies != NULL);
        lv_obj_scroll_to_view_recursive(st.quick_replies, LV_ANIM_OFF);
        advance(now + 600);
        save("options-quick-replies");
    }
    meshcore_device_set_memory_hook(NULL);
    meshcore_settings_dismiss(settings);
    advance(now + 400);

    /* The welcome assistant (Wi-Fi on: no time zone step), then the
     * emergency wipe. */
    lv_obj_t *setup = meshcore_setup_open(&model, false);
    CHECK(setup);
    for (int i = 0; i < 6; ++i) {
        advance(now + 400);
        char name[32];
        snprintf(name, sizeof(name), "setup-%d", i + 1);
        save(name);
        meshcore_setup_snapshot_t w;
        CHECK(meshcore_setup_snapshot(&w));
        if (i < 5)
            lv_obj_send_event(w.next, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_delete(setup);
    advance(now + 300);
    lv_obj_t *wipe = meshcore_wipe_sheet_open(false);
    CHECK(wipe);
    advance(now + 300);
    save("wipe");
    lv_obj_delete(wipe);
    advance(now + 300);
    /* 1.0.12: the screensavers B (radar) and C (watch board), asleep. */
    CHECK(meshcore_device_attach(display));
    static const struct {
        meshcore_saver_style_t style;
        const char *name;
    } savers[] = {{MESHCORE_SAVER_RADAR, "saver-radar"}, {MESHCORE_SAVER_BOARD, "saver-board"}};
    for (size_t i = 0; i < sizeof(savers) / sizeof(savers[0]); ++i) {
        meshcore_prefs_t q = *meshcore_device_prefs();
        q.saver_style = savers[i].style;
        meshcore_device_set_prefs(&q);
        meshcore_device_sleep_now();
        advance(now + 1700);
        save(savers[i].name);
        meshcore_device_snapshot_t dv;
        CHECK(meshcore_device_snapshot(&dv) && dv.sleep != NULL);
        lv_obj_send_event(dv.sleep, LV_EVENT_PRESSED, NULL);
        advance(now + 300);
    }
    lv_obj_delete(nav);
    advance(now + 2000);
    lv_deinit();
    SDL_Quit();
    return EXIT_SUCCESS;
}
