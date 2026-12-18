#define _POSIX_C_SOURCE 200809L
#include "simulator.h"
#include "ui/meshcore_boot_screen.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_workspace.h"
#include "ui/meshcore_messages.h"
#include "ui/meshcore_contacts.h"
#include "ui/meshcore_scanner.h"
#include "ui/meshcore_settings.h"
#include "ui/meshcore_map_settings.h"
#include "ui/meshcore_wifi_settings.h"
#include "ui/meshcore_connectivity.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_node_sheet.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_setup.h"
#include "ui/meshcore_wipe_sheet.h"
#include "ui/meshcore_typography.h"
#include "app/meshcore_sim.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_version.h"
#include "ui_test_helpers.h"
#include <SDL.h>
static uint32_t now;
static uint32_t clock_now(void) { return now; }
static void advance(uint32_t target)
{
    while (now < target) {
        now += LV_MIN(8U, target - now);
        lv_timer_handler();
    }
}
static void save(lv_display_t *display, const char *directory, const char *name)
{
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/%s.bmp", directory, name);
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
{
    out->ram = (meshcore_space_t){168U * 1024U, 512U * 1024U};
    out->ram_lowest = 91U * 1024U;
    out->psram = (meshcore_space_t){23572ULL * 1024U, 32533ULL * 1024U};
    out->card = (meshcore_space_t){58120ULL << 20, 60906ULL << 20};
    return true;
}

/* The first QR code shown under root (Diagnostic's report page). */
static lv_obj_t *find_qr(lv_obj_t *root)
{
    if (lv_obj_check_type(root, &lv_qrcode_class) && !lv_obj_is_hidden(root))
        return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t *found = find_qr(lv_obj_get_child(root, (int32_t)i));
        if (found != NULL)
            return found;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    /* 0.9.26: MESHCORE_TEXT=large, the captures with the large text. */
    CHECK(argc == 2);
    lv_init();
    const char *text = getenv("MESHCORE_TEXT");
    CHECK(meshcore_typography_set_large(text != NULL && strcmp(text, "large") == 0));
    lv_display_t *d = meshcore_simulator_create(1);
    CHECK(d);
    lv_tick_set_cb(clock_now);
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(d));
    CHECK(nav);
    /* Fixed, reproducible status bar: simulated scenario A at 14:32. */
    static meshcore_model_t model;
    static meshcore_sim_t sim;
    meshcore_model_init(&model);
    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 1));
    CHECK(meshcore_sim_set_wall_clock(&sim, 14 * 60 + 32));
    CHECK(meshcore_navigation_bind_model(nav, &model));
    /* Remove the simulator cursor from comparison captures. */
    for (lv_indev_t *input = lv_indev_get_next(NULL); input; input = lv_indev_get_next(input))
        if (lv_indev_get_type(input) == LV_INDEV_TYPE_POINTER) {
            lv_obj_t *cursor = lv_indev_get_cursor(input);
            if (cursor)
                lv_obj_set_hidden(cursor, true);
            lv_indev_set_cursor(input, NULL);
        }
    lv_obj_t *screen = lv_display_get_screen_active(d);
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t *child = lv_obj_get_child(screen, (int32_t)i);
        if (child != nav)
            lv_obj_set_hidden(child, true);
    }
    static const uint32_t times[] = {0, 250, 500, 800, 1200, 2800};
    static const char *const names[] = {"native-0000", "native-0250", "native-0500",
                                        "native-0800", "native-1200", "native"};
    for (unsigned int i = 0; i < 6; ++i) {
        advance(times[i]);
        save(d, argv[1], names[i]);
    }
    /* Subtitle glitch: three images taken during bursts. */
    lv_obj_t *home = lv_obj_get_child(lv_obj_get_child(lv_tabview_get_content(nav), 0), 0);
    meshcore_workspace_snapshot_t ws;
    for (unsigned int k = 0; k < 3; ++k) {
        char name[32];
        uint32_t limit = now + 6000;
        do
            advance(now + 8);
        while (now < limit && meshcore_workspace_snapshot(home, &ws) && !ws.glitching);
        CHECK(ws.glitching);
        snprintf(name, sizeof(name), "subtitle-glitch-%u", k + 1);
        save(d, argv[1], name);
        while (meshcore_workspace_snapshot(home, &ws) && ws.glitching)
            advance(now + 8);
        advance(now + 200);
    }
    /* SITREP: after ANNONCER, the nodes appear on the radar as contacts. */
    CHECK(meshcore_model_request_advert(&model, MESHCORE_ADVERT_ZERO_HOP));
    for (int k = 0; k < 20; ++k) {
        meshcore_sim_advance(&sim, 200);
        advance(now + 200);
    }
    save(d, argv[1], "home-sitrep");
    for (int k = 0; k < 15; ++k) {
        meshcore_sim_advance(&sim, 200);
        advance(now + 200);
    }
    save(d, argv[1], "home-sitrep-later");
    for (unsigned int i = 1; i < 5; ++i) {
        CHECK(meshcore_navigation_select(nav, i));
        advance(now + 1400);
        static const char *const pages[] = {"home", "messages", "contacts", "map", "settings"};
        save(d, argv[1], pages[i]);
    }
    /* Options: the node name sheet, then the row after a rename. */
    {
        meshcore_settings_snapshot_t ss;
        lv_obj_t *settings = meshcore_navigation_get_settings(nav);
        CHECK(meshcore_settings_snapshot(settings, &ss));
        lv_obj_send_event(ss.edit, LV_EVENT_CLICKED, NULL);
        lv_textarea_set_text(ss.field, "Poste Marmande");
        advance(now + 300);
        save(d, argv[1], "settings-name");
        lv_obj_send_event(ss.save, LV_EVENT_CLICKED, NULL);
        meshcore_sim_advance(&sim, MESHCORE_SIM_NAME_MS + 50U);
        advance(now + 400);
        save(d, argv[1], "settings-renamed");
        lv_obj_send_event(ss.advertise, LV_EVENT_CLICKED, NULL); /* back to the usual name below */
        meshcore_sim_advance(&sim, MESHCORE_SIM_ADVERT_MS + 50U);
        CHECK(meshcore_model_request_name(&model, "T5 Démo"));
        meshcore_sim_advance(&sim, MESHCORE_SIM_NAME_MS + 50U);
        advance(now + 300);
    }
    /* Options > Wi-Fi: networks found, joined, then the password editor. */
    {
        static meshcore_wifi_sim_t wsim;
        static meshcore_wifi_memory_t wmem;
        static meshcore_wifi_t wifi;
        meshcore_wifi_backend_t wb = meshcore_wifi_sim_backend(&wsim);
        meshcore_wifi_store_t ws = meshcore_wifi_memory_store(&wmem);
        meshcore_wifi_init(&wifi, &wb, &ws, NULL);
        CHECK(meshcore_connectivity_start(&wifi, &model));
        meshcore_wifi_enable(&wifi, true);
        meshcore_wifi_scan(&wifi);
        advance(now + 1200);
        meshcore_wifi_connect(&wifi, "Core5-Atelier", MESHCORE_WIFI_SIM_PASSWORD);
        advance(now + 1800);
        lv_obj_t *section = meshcore_settings_wifi(meshcore_navigation_get_settings(nav));
        meshcore_wifi_settings_snapshot_t w;
        CHECK(meshcore_wifi_settings_open(section) && meshcore_wifi_settings_snapshot(section, &w));
        advance(now + 400);
        save(d, argv[1], "settings-wifi");
        meshcore_wifi_settings_snapshot(section, &w);
        lv_obj_send_event(w.row[1], LV_EVENT_CLICKED, NULL); /* Livebox: secured, not remembered */
        lv_textarea_set_text(w.field, "motdepasse");
        advance(now + 300);
        save(d, argv[1], "settings-wifi-password");
        meshcore_wifi_settings_dismiss(section);
        advance(now + 200);
    }
    /* Options > Carte: the sheet, top, then the cache and zone controls. */
    {
        lv_obj_t *section = meshcore_settings_map(meshcore_navigation_get_settings(nav));
        meshcore_map_settings_snapshot_t ms;
        CHECK(meshcore_map_settings_open(section) && meshcore_map_settings_snapshot(section, &ms));
        advance(now + 300);
        save(d, argv[1], "settings-map");
        lv_obj_update_layout(ms.content);
        lv_obj_scroll_to_y(ms.content, lv_obj_get_y(ms.keep) + lv_obj_get_y(lv_obj_get_parent(ms.keep)) - 60, LV_ANIM_OFF);
        advance(now + 300);
        save(d, argv[1], "settings-map-zones");
        /* Keys: Geoapify entered and checked by the test double, CARTO being typed. */
        meshcore_keys_save(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY, "demo0000000000000000000000004f2c");
        meshcore_keys_answer(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY, MESHCORE_KEY_ANSWER_ACCEPTED, true);
        meshcore_map_settings_open(section);
        meshcore_map_settings_snapshot(section, &ms);
        lv_obj_update_layout(ms.content);
        lv_obj_scroll_to_y(ms.content, lv_obj_get_y(lv_obj_get_parent(ms.key_edit[0])) - 90, LV_ANIM_OFF);
        advance(now + 300);
        save(d, argv[1], "settings-map-keys");
        lv_obj_send_event(ms.key_edit[0], LV_EVENT_CLICKED, NULL);
        lv_textarea_set_text(ms.field, "carto-demo-key-0000");
        advance(now + 300);
        save(d, argv[1], "settings-map-key-editor");
        meshcore_map_settings_dismiss(section);
        meshcore_keys_erase(meshcore_map_keys(), MESHCORE_KEY_GEOAPIFY);
        meshcore_map_settings_dismiss(section);
        advance(now + 200);
    }
    /* Messages: channels filter, an open conversation, the keyboard and the
     * resend menu on a message that was not received. */
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_MESSAGES));
    lv_obj_t *messages = meshcore_navigation_get_messages(nav);
    meshcore_messages_set_filter(messages, MESHCORE_CONVERSATION_CHANNEL);
    advance(now + 1400);
    save(d, argv[1], "messages-channels");
    /* Long press on a conversation: menu, then the confirmation. */
    lv_obj_t *team = find_text(messages, "Équipe secours");
    CHECK(team);
    lv_obj_send_event(lv_obj_get_parent(team), LV_EVENT_LONG_PRESSED, NULL);
    advance(now + 300);
    save(d, argv[1], "messages-clear-menu");
    lv_obj_t *body = lv_obj_get_parent(messages);
    lv_obj_t *clear = find_text(body, _(LV_SYMBOL_TRASH "  Delete the history"));
    CHECK(clear);
    lv_obj_send_event(lv_obj_get_parent(clear), LV_EVENT_CLICKED, NULL);
    advance(now + 300);
    save(d, argv[1], "messages-clear-confirm");
    lv_obj_send_event(lv_obj_get_parent(find_text(body, _("Cancel"))), LV_EVENT_CLICKED, NULL);
    meshcore_messages_set_filter(messages, MESHCORE_CONVERSATION_DIRECT);
    CHECK(meshcore_messages_open(messages, conversation_named(&model, "Portable Alpha")));
    advance(now + 300);
    save(d, argv[1], "messages-chat");
    /* The list sits in the workspace body; the conversation on its stage. */
    lv_obj_t *stage = meshcore_workspace_stage(lv_obj_get_parent(lv_obj_get_parent(messages)));
    lv_obj_t *input = find_class(stage, &lv_textarea_class);
    CHECK(input);
    lv_obj_send_event(input, LV_EVENT_CLICKED, NULL);
    lv_textarea_set_text(input, "Parfait, je t’attends au pont");
    advance(now + 300);
    save(d, argv[1], "messages-keyboard");
    lv_textarea_set_text(input, "");
    meshcore_messages_close(messages);
    CHECK(meshcore_messages_open(messages, conversation_named(&model, "Base Atelier")));
    advance(now + 300);
    lv_obj_t *failed = find_text(stage, "Merci, je vérifie la télémétrie.");
    CHECK(failed);
    lv_obj_send_event(lv_obj_get_parent(failed), LV_EVENT_LONG_PRESSED, NULL);
    advance(now + 300);
    save(d, argv[1], "messages-resend");
    /* + CANAL: the four ways, the #hashtag form with its keyboard, then a
     * private channel created and its QR code. */
    meshcore_messages_close(messages);
    advance(now + 300);
    lv_obj_t *sheet = meshcore_messages_channel_sheet(messages);
    lv_obj_send_event(meshcore_messages_header_button(messages, true), LV_EVENT_CLICKED, NULL);
    advance(now + 300);
    save(d, argv[1], "messages-channel-sheet");
    lv_obj_send_event(lv_obj_get_parent(find_text(sheet, "#hashtag")), LV_EVENT_CLICKED, NULL);
    lv_obj_t *tag = find_class(sheet, &lv_textarea_class);
    CHECK(tag);
    lv_obj_send_event(tag, LV_EVENT_CLICKED, NULL);
    lv_textarea_set_text(tag, "#marmande");
    advance(now + 300);
    save(d, argv[1], "messages-channel-hashtag");
    lv_obj_send_event(lv_obj_get_parent(find_text(sheet, _("BACK"))), LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(lv_obj_get_parent(find_text(sheet, _("Create a private channel"))), LV_EVENT_CLICKED, NULL);
    lv_textarea_set_text(find_class(sheet, &lv_textarea_class), "Rando du dimanche");
    lv_obj_send_event(lv_obj_get_parent(find_text(sheet, _("CREATE"))), LV_EVENT_CLICKED, NULL);
    for (int k = 0; k < 4; ++k) {
        meshcore_sim_advance(&sim, 200);
        advance(now + 200);
    }
    save(d, argv[1], "messages-channel-qr");
    meshcore_messages_close(messages);
    CHECK(meshcore_messages_open(messages, conversation_named(&model, "Rando du dimanche")));
    advance(now + 300);
    save(d, argv[1], "messages-channel-chat"); /* PARTAGER in the head */
    meshcore_messages_close(messages);
    {
        static const uint8_t club[MESHCORE_MODEL_KEY_PREFIX] = {0xC1, 0x0B, 0, 1, 2, 3};
        size_t room = 0;
        CHECK(meshcore_model_add_conversation(&model, MESHCORE_CONVERSATION_ROOM, "Salon Club", club, 0, &room));
        CHECK(meshcore_messages_open(messages, room));
        advance(now + 300);
        save(d, argv[1], "messages-room-login");
        meshcore_messages_close(messages);
    }
    /* Contacts: DISCOVER listening (sonar rings), its result, the advert
     * scope menu, ADVERTISE on air (waves); then the Home shortcut. */
    meshcore_messages_close(messages);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_CONTACTS));
    lv_obj_t *contacts = meshcore_navigation_get_contacts(nav);
    lv_obj_t *contacts_page = lv_obj_get_parent(lv_obj_get_parent(contacts)); /* buttons sit in its header */
    advance(now + 1400);
    lv_obj_send_event(lv_obj_get_parent(find_text(contacts_page, "DISCOVER")), LV_EVENT_CLICKED, NULL);
    for (int k = 0; k < 4; ++k) {
        meshcore_sim_advance(&sim, 200);
        advance(now + 200);
    }
    save(d, argv[1], "contacts-discover");
    for (int k = 0; k < 20; ++k) {
        meshcore_sim_advance(&sim, 200);
        advance(now + 200);
    }
    save(d, argv[1], "contacts-discovered");
    lv_obj_t *advertise = lv_obj_get_parent(find_text(contacts_page, "ADVERTISE"));
    lv_obj_send_event(advertise, LV_EVENT_LONG_PRESSED, NULL);
    advance(now + 300);
    save(d, argv[1], "contacts-advert-menu");
    lv_obj_send_event(lv_obj_get_parent(find_text(contacts_page, _(LV_SYMBOL_WIFI "  Nearby • 0 hop"))), LV_EVENT_CLICKED,
                      NULL);
    meshcore_sim_advance(&sim, 100);
    advance(now + 180);
    save(d, argv[1], "contacts-advertise");
    meshcore_sim_advance(&sim, 400);
    advance(now + 1400);
    meshcore_contacts_snapshot_t cs;
    CHECK(meshcore_contacts_snapshot(contacts, &cs) && cs.qr_button);
    lv_obj_send_event(cs.qr_button, LV_EVENT_CLICKED, NULL);
    advance(now + 300);
    save(d, argv[1], "contacts-my-qr");
    meshcore_contacts_dismiss(contacts);
    advance(now + 300);
    lv_obj_send_event(cs.scan_button, LV_EVENT_CLICKED, NULL);
    advance(now + 700);
    save(d, argv[1], "contacts-scanner");
    {
        uint8_t key[MESHCORE_PUBLIC_KEY_SIZE];
        char url[MESHCORE_SHARE_URL_SIZE];
        for (size_t i = 0; i < sizeof(key); ++i)
            key[i] = (uint8_t)(0x5A ^ (i * 37U));
        CHECK(meshcore_contact_share_url("Portable Delta", key, MESHCORE_NODE_CHAT, url, sizeof(url)) &&
              meshcore_scanner_feed(cs.scanner, url));
    }
    advance(now + 300);
    save(d, argv[1], "contacts-scanner-found");
    meshcore_contacts_dismiss(contacts);
    advance(now + 300);
    /* A repeater's sheet, with its status. */
    lv_obj_send_event(lv_obj_get_parent(find_text(contacts_page, "Relais Crête")), LV_EVENT_CLICKED, NULL);
    advance(now + 50);
    {
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown);
        lv_obj_send_event(ns.request, LV_EVENT_CLICKED, NULL);
        meshcore_sim_advance(&sim, MESHCORE_SIM_STATUS_MS + 50U);
    }
    advance(now + 300);
    save(d, argv[1], "contacts-node-sheet");
    /* 0.9.14: its trace-route, then a search in the list. */
    {
        meshcore_node_sheet_snapshot_t ns;
        CHECK(meshcore_node_sheet_snapshot(cs.node_sheet, &ns) && ns.shown);
        lv_obj_send_event(ns.trace, LV_EVENT_CLICKED, NULL);
        meshcore_sim_advance(&sim, MESHCORE_SIM_TRACE_MS + 50U);
    }
    advance(now + 300);
    save(d, argv[1], "contacts-trace");
    meshcore_contacts_dismiss(contacts);
    advance(now + 300);
    CHECK(meshcore_contacts_snapshot(contacts, &cs));
    lv_obj_send_event(cs.search, LV_EVENT_CLICKED, NULL);
    lv_textarea_set_text(cs.search, "relais");
    advance(now + 400);
    save(d, argv[1], "contacts-search");
    lv_textarea_set_text(cs.search, "");
    meshcore_contacts_dismiss(contacts);
    meshcore_sim_advance(&sim, 400);
    advance(now + 1400);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    advance(now + 1400);
    save(d, argv[1], "home-shortcut");
    /* 0.9.15: Options › Diagnostic, memories as in a Tab5 log. */
    meshcore_device_set_memory_hook(capture_memory);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS));
    advance(now + 1400);
    CHECK(meshcore_settings_open(meshcore_navigation_get_settings(nav), MESHCORE_OPTIONS_DIAGNOSTIC));
    advance(now + 1200);
    save(d, argv[1], "settings-diagnostic");
    /* 0.9.26: further down, Report a problem and its QR code. */
    {
        lv_obj_t *qr = find_qr(meshcore_navigation_get_settings(nav));
        CHECK(qr != NULL);
        lv_obj_scroll_to_view_recursive(qr, LV_ANIM_OFF);
        advance(now + 600);
        save(d, argv[1], "settings-diagnostic-report");
    }
    /* 0.9.19: Storage, its content measured (a sample card in /tmp). */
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
                      {"core5/backup/core5-backup-002.txt", 950},
                      {"core5/lang/fr.lang", 61000},
                      {"core5/config/prefs.txt", 400}};
        static char card[64] = "/tmp/core5-capture-XXXXXX";
        CHECK(mkdtemp(card) != NULL);
        static unsigned char fill[64000];
        for (size_t i = 0; i < sizeof(sample) / sizeof(sample[0]); ++i) {
            char path[256];
            snprintf(path, sizeof(path), "%s/%s", card, sample[i].rel);
            CHECK(meshcore_storage_write_atomic(path, fill, sample[i].bytes));
        }
        meshcore_device_set_storage(card);
        CHECK(meshcore_settings_open(meshcore_navigation_get_settings(nav), MESHCORE_OPTIONS_STORAGE));
        for (int i = 0; i < 100; ++i) { /* the walk runs in its own thread */
            advance(now + 50);
            SDL_Delay(10);
        }
        advance(now + 1200);
        save(d, argv[1], "settings-storage");
        meshcore_device_set_storage(NULL);
        meshcore_storage_remove_tree(card);
    }
    meshcore_device_set_memory_hook(NULL);
    /* 0.9.18: an unread badge on each Messages card. */
    for (size_t i = 0; i < meshcore_model_conversation_count(&model); ++i) {
        meshcore_conversation_type_t t = meshcore_model_conversation(&model, i)->type;
        if (t != MESHCORE_CONVERSATION_DIRECT)
            meshcore_model_receive_message(&model, i, "Bob", "Nouveau", 1, meshcore_sim_clock(&sim));
    }
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_MESSAGES));
    advance(now + 1400);
    save(d, argv[1], "messages-badges");
    /* 0.9.19: the start-up screen, half way through the start. */
    lv_obj_t *boot = meshcore_boot_screen_create(lv_display_get_layer_top(d), false, MESHCORE_CORE5_VERSION);
    CHECK(boot);
    static const char *const steps[] = {N_("Screen"), N_("Storage"), N_("Speaker"), N_("Keys"), N_("Wi-Fi module"),
                                        N_("Screens"), N_("Message history"), N_("GPS"), N_("LoRa radio")};
    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i)
        CHECK(meshcore_boot_screen_add(boot, _(steps[i])) == (int)i);
    /* Step by step, as the Tab5 shows them (the frames of the README's
     * animation), then half way for the documentation's picture. */
    char size[48];
    snprintf(size, sizeof(size), _("microSD, %s"), "59.4 GB");
    char back[48];
    snprintf(back, sizeof(back), _("%u message(s) back"), 4U);
    const char *const details[] = {"ST7121", size, "ES8388", _("on the microSD"),
                                   _("ESP32-C6 waking up, it goes on by itself"), NULL, back,
                                   _("listening"), _("looking for the radio module, it goes on by itself")};
    for (int i = 0; i < 9; ++i) {
        CHECK(meshcore_boot_screen_set(boot, i, MESHCORE_BOOT_RUNNING, NULL));
        advance(now + 120);
        char name[32];
        snprintf(name, sizeof(name), "boot-step-%d", i);
        save(d, argv[1], name);
        meshcore_boot_screen_set(boot, i, i == 8 ? MESHCORE_BOOT_RUNNING : MESHCORE_BOOT_DONE, details[i]);
    }
    advance(now + 120);
    save(d, argv[1], "boot-step-9");
    for (int i = 0; i < 9; ++i) /* back to half way */
        meshcore_boot_screen_set(boot, i, i < 5 ? MESHCORE_BOOT_DONE : i == 5 ? MESHCORE_BOOT_RUNNING : MESHCORE_BOOT_WAITING,
                                 i < 5 ? details[i] : NULL);
    advance(now + 600);
    save(d, argv[1], "boot-screen");
    lv_obj_delete(boot);
    /* 0.9.41: the set-up assistant's screens (Wi-Fi on: no time zone),
     * up to Ready, then the emergency wipe. */
    lv_obj_t *setup = meshcore_setup_open(&model, false);
    CHECK(setup);
    for (int i = 0; i < 6; ++i) {
        advance(now + 300);
        char name[32];
        snprintf(name, sizeof(name), "setup-%d", i + 1);
        save(d, argv[1], name);
        meshcore_setup_snapshot_t w;
        CHECK(meshcore_setup_snapshot(&w));
        if (i < 5)
            lv_obj_send_event(w.next, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_delete(setup);
    lv_obj_t *wipe = meshcore_wipe_sheet_open(false);
    CHECK(wipe);
    advance(now + 300);
    save(d, argv[1], "wipe-ask");
    lv_obj_delete(wipe);
    lv_obj_delete(nav);
    advance(now + 2000);
    lv_deinit();
    SDL_Quit();
    return EXIT_SUCCESS;
}
