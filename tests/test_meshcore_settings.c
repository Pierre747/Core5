/* Options screen: node name (CMD_SET_ADVERT_NAME through the model), its
 * sheet and keyboard, failure without radio, ANNONCER, lifetime. */
#include "ui_test_helpers.h"
#include "ui/meshcore_settings.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_map_settings.h"
#include "app/meshcore_storage.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_workspace.h"
#include "app/meshcore_sim.h"
#include <stdint.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }
static meshcore_model_t model;
static meshcore_sim_t sim;

static void run(uint32_t elapsed)
{
    for (uint32_t done = 0; done < elapsed;) {
        uint32_t step = elapsed - done < 50U ? elapsed - done : 50U;
        meshcore_sim_advance(&sim, step);
        now += step;
        done += step;
        lv_timer_handler();
    }
}

static void type(lv_obj_t *field, const char *text)
{
    lv_textarea_set_text(field, "");
    lv_textarea_add_text(field, text); /* goes through the INSERT filter */
}

static char card[64];

static void flip(lv_obj_t *sw)
{
    if (lv_obj_has_state(sw, LV_STATE_CHECKED))
        lv_obj_remove_state(sw, LV_STATE_CHECKED);
    else
        lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_send_event(sw, LV_EVENT_VALUE_CHANGED, NULL);
}

/* Options > Carte: summary, sheet, basemaps, what CARTO forbids, strict
 * offline, cache budget and VIDER, radius and zooms, lifetime. */
static void test_map_section(lv_obj_t *nav, lv_obj_t *settings, lv_obj_t *workspace)
{
    lv_obj_t *section = meshcore_settings_map(settings);
    meshcore_map_settings_snapshot_t ms;
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.open);
    CHECK(strstr(ms.summary, "HORS LIGNE") != NULL && strstr(ms.summary, "/ 512 Mio") != NULL);
    check_inside(ms.configure, settings);
    char path[256];
    snprintf(path, sizeof(path), "%s/core5/cache/geoapify/dark-matter/3/1/1.png", card);
    CHECK(meshcore_storage_write_atomic(path, "0123456789", 10));
    lv_obj_send_event(ms.configure, LV_EVENT_CLICKED, NULL);
    lv_obj_update_layout(nav);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && ms.open && ms.rows == 6 && ms.permanent_rows == 1);
    CHECK(strcmp(ms.basemap, "custom/relief") == 0); /* the map with tiles on the card */
    CHECK(strcmp(ms.used, "Utilisé : 10 o. Les cartes permanentes (core5/maps) ne sont jamais effacées seules.") == 0);
    check_inside(ms.sheet, workspace);
    check_tree(ms.sheet);
    CHECK(lv_obj_has_state(ms.row[4], LV_STATE_DISABLED)); /* custom/broken: no layer.json */
    CHECK(lv_obj_has_state(ms.row[5], LV_STATE_CHECKED));
    CHECK(strcmp(ms.download_reason, "Carte locale : à préparer sur un ordinateur (docs/MAPS.md).") == 0);
    CHECK(lv_obj_has_state(ms.download, LV_STATE_DISABLED) && lv_obj_has_state(ms.pause, LV_STATE_DISABLED));
    /* CARTO: neither prefetch nor permanent zones. */
    lv_obj_send_event(ms.row[3], LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && strcmp(ms.basemap, "carto/dark_all") == 0);
    CHECK(lv_obj_has_state(ms.row[3], LV_STATE_CHECKED) && !lv_obj_has_state(ms.row[5], LV_STATE_CHECKED));
    CHECK(lv_obj_has_state(ms.prefetch, LV_STATE_DISABLED));
    CHECK(strcmp(ms.prefetch_reason, "CARTO n’autorise pas le préchargement.") == 0);
    CHECK(strcmp(ms.download_reason, "CARTO n’autorise ni le stockage permanent ni le téléchargement massif.") == 0);
    CHECK(strstr(ms.estimate, "quota") == NULL);
    /* Geoapify: prefetch allowed (off by default), the quota counted. */
    lv_obj_send_event(ms.row[0], LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && strcmp(ms.basemap, "geoapify/dark-matter") == 0);
    CHECK(!lv_obj_has_state(ms.prefetch, LV_STATE_DISABLED) && !lv_obj_has_state(ms.prefetch, LV_STATE_CHECKED));
    CHECK(strstr(ms.estimate, "quota du jour") != NULL && strstr(ms.estimate, "10 km") != NULL);
    flip(ms.prefetch);
    CHECK(meshcore_map_config()->prefetch);
    meshcore_map_settings_snapshot(section, &ms);
    CHECK(strcmp(ms.download_reason, "Wi-Fi et clé Geoapify requis (phase 2).") == 0);
    /* Strict offline: no prefetch, no download, said in the summary. */
    flip(ms.strict);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && meshcore_map_config()->offline_only);
    CHECK(lv_obj_has_state(ms.prefetch, LV_STATE_DISABLED) && strstr(ms.summary, "HORS LIGNE STRICT") != NULL);
    CHECK(strcmp(ms.download_reason, "Hors ligne strict : aucun téléchargement.") == 0);
    flip(ms.strict);
    /* Budget, radius, zooms. */
    lv_obj_send_event(ms.cache_more, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_config()->cache_mib == 1024);
    lv_obj_send_event(ms.radius[2], LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(ms.zoom_max_more, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(ms.zoom_min_less, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && strstr(ms.summary, "/ 1 Gio") != NULL);
    CHECK(meshcore_map_config()->radius_km == 25 && lv_obj_has_state(ms.radius[2], LV_STATE_CHECKED));
    CHECK(meshcore_map_config()->zoom_min == 7 && meshcore_map_config()->zoom_max == 15 && strstr(ms.estimate, "25 km") != NULL);
    /* VIDER: core5/cache only. */
    lv_obj_send_event(ms.clear, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !meshcore_storage_is_file(path));
    CHECK(strncmp(ms.used, "Utilisé : 0 o.", strlen("Utilisé : 0 o.")) == 0);
    snprintf(path, sizeof(path), "%s/core5/maps/custom/relief/layer.json", card);
    CHECK(meshcore_storage_is_file(path));
    lv_obj_update_layout(nav);
    check_tree(ms.sheet);
    lv_obj_send_event(ms.close, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.open);
    lv_obj_send_event(ms.configure, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME)); /* leaving the tab closes it */
    CHECK(meshcore_map_settings_snapshot(section, &ms) && !ms.open);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS));
    meshcore_map_config_t defaults;
    meshcore_map_config_defaults(&defaults);
    meshcore_map_set_config(&defaults);
}

static void test_screen(int32_t width, int32_t height)
{
    lv_display_t *display = lv_display_create(width, height);
    CHECK(display);
    lv_display_delete_refr_timer(display);
    unsigned int timers = timer_count();
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    lv_obj_t *settings = meshcore_navigation_get_settings(nav);
    CHECK(nav && settings);
    lv_obj_t *workspace = lv_obj_get_parent(lv_obj_get_parent(settings));
    meshcore_settings_snapshot_t snap;
    CHECK(meshcore_settings_snapshot(settings, &snap) && snap.name[0] == '\0');
    CHECK(lv_obj_has_state(snap.edit, LV_STATE_DISABLED) && find_text(settings, "—")); /* no model */
    CHECK(find_text(settings, "Aucun module radio : nom indisponible."));

    CHECK(meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 3));
    CHECK(meshcore_navigation_bind_model(nav, &model));
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_SETTINGS));
    run(1400);
    lv_obj_update_layout(nav);
    check_tree(settings);
    CHECK(meshcore_settings_snapshot(settings, &snap) && strcmp(snap.name, "T5 Démo") == 0);
    CHECK(find_text(settings, "T5 Démo") && !lv_obj_has_state(snap.edit, LV_STATE_DISABLED));
    CHECK(find_text(settings, width < 640 ? LV_SYMBOL_EDIT : "MODIFIER"));
    CHECK(lv_obj_is_hidden(snap.advertise));
    check_inside(snap.edit, settings);
    test_map_section(nav, settings, workspace);

    /* MODIFIER: the sheet with the current name and the keyboard. */
    lv_obj_send_event(snap.edit, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_settings_snapshot(settings, &snap) && snap.editing && snap.keyboard);
    CHECK(strcmp(lv_textarea_get_text(snap.field), "T5 Démo") == 0);
    lv_obj_update_layout(nav);
    check_inside(snap.field, workspace);
    check_inside(snap.save, workspace);
    /* Empty, unchanged, too long. */
    type(snap.field, "   ");
    lv_obj_send_event(snap.save, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_settings_snapshot(settings, &snap) && strcmp(snap.error, "Donne un nom au nœud (31 octets au plus).") == 0);
    type(snap.field, "T5 Démo ");
    lv_obj_send_event(snap.save, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_settings_snapshot(settings, &snap) && strcmp(snap.error, "C’est déjà le nom de ce nœud.") == 0);
    type(snap.field, "Un nom beaucoup trop long pour la radio");
    CHECK(strlen(lv_textarea_get_text(snap.field)) <= MESHCORE_MODEL_NAME_SIZE - 1U);
    CHECK(meshcore_settings_snapshot(settings, &snap) && snap.error[0] == '\0'); /* typing clears it */
    /* A new name: sent, then the top right identity follows. */
    type(snap.field, "Poste Marmande");
    lv_obj_send_event(snap.save, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_model_name_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(meshcore_settings_snapshot(settings, &snap) && snap.waiting && !snap.keyboard);
    CHECK(lv_obj_has_state(snap.save, LV_STATE_DISABLED) && find_text(workspace, "Envoi au module radio…"));
    run(MESHCORE_SIM_NAME_MS + 50U);
    CHECK(meshcore_settings_snapshot(settings, &snap) && !snap.editing && !snap.waiting && snap.renamed);
    CHECK(strcmp(snap.name, "Poste Marmande") == 0 && find_text(settings, "Poste Marmande"));
    CHECK(find_text(workspace, "Poste Marmande • MESHCORE")); /* identity, top right */
    CHECK(!lv_obj_is_hidden(snap.advertise) && find_text(settings, "Nom enregistré : les autres le verront à ta prochaine annonce."));
    lv_obj_update_layout(nav);
    check_tree(settings);
    /* ANNONCER: a zero-hop advert carrying the new name. */
    lv_obj_send_event(snap.advertise, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_model_advert_state(&model) == MESHCORE_ACTION_QUEUED);
    CHECK(meshcore_settings_snapshot(settings, &snap) && !snap.renamed && lv_obj_is_hidden(snap.advertise));
    run(MESHCORE_SIM_ADVERT_MS + 100U);

    /* Without the radio module: failure in place, the name stays. */
    CHECK(meshcore_sim_inject(&sim, MESHCORE_SIM_INJECT_LINK_LOSS));
    run(100);
    lv_obj_send_event(snap.edit, LV_EVENT_CLICKED, NULL);
    meshcore_settings_snapshot(settings, &snap);
    type(snap.field, "Poste Agen");
    lv_obj_send_event(snap.save, LV_EVENT_CLICKED, NULL);
    run(MESHCORE_SIM_NAME_MS + 50U);
    CHECK(meshcore_settings_snapshot(settings, &snap) && snap.editing && !snap.waiting);
    CHECK(strcmp(snap.error, "Échec : le module radio n’a pas enregistré le nom. Vérifie la connexion.") == 0);
    CHECK(strcmp(snap.name, "Poste Marmande") == 0);
    /* FERMER, then leaving the tab closes a reopened sheet. */
    lv_obj_send_event(snap.cancel, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_settings_snapshot(settings, &snap) && !snap.editing);
    lv_obj_send_event(snap.edit, LV_EVENT_CLICKED, NULL);
    CHECK(meshcore_navigation_select(nav, MESHCORE_TAB_HOME));
    CHECK(meshcore_settings_snapshot(settings, &snap) && !snap.editing && !snap.keyboard);

    CHECK(meshcore_navigation_bind_model(nav, NULL));
    CHECK(meshcore_settings_snapshot(settings, &snap) && lv_obj_has_state(snap.edit, LV_STATE_DISABLED));
    lv_obj_delete(nav);
    CHECK(timer_count() == timers);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    /* A card with one prepared map and one without its layer.json. */
    snprintf(card, sizeof(card), "/tmp/meshcore-options-XXXXXX");
    CHECK(mkdtemp(card) != NULL);
    char path[256];
    snprintf(path, sizeof(path), "%s/core5/maps/custom/relief/layer.json", card);
    const char *layer = "{\"name\":\"Relief Gascogne\",\"format\":\"png\",\"projection\":\"EPSG:3857\","
                        "\"minzoom\":8,\"maxzoom\":13,\"attribution\":\"© OpenStreetMap contributors\","
                        "\"license\":\"ODbL\"}";
    CHECK(meshcore_storage_write_atomic(path, layer, strlen(layer)));
    snprintf(path, sizeof(path), "%s/core5/maps/custom/relief/8", card);
    CHECK(meshcore_storage_make_dirs(path));
    snprintf(path, sizeof(path), "%s/core5/maps/custom/broken", card);
    CHECK(meshcore_storage_make_dirs(path));
    meshcore_map_set_storage(card);
    test_screen(1280, 720);
    test_screen(320, 480);
    meshcore_map_set_storage(NULL);
    CHECK(meshcore_storage_remove_tree(card));
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_deinit();
    puts("Options: node name sheet, CMD_SET_ADVERT_NAME, failure, ANNONCER, Carte sheet and lifetime passed");
    return EXIT_SUCCESS;
}
