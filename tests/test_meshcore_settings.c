/* Options screen: node name (CMD_SET_ADVERT_NAME through the model), its
 * sheet and keyboard, failure without radio, ANNONCER, lifetime. */
#include "ui_test_helpers.h"
#include "ui/meshcore_settings.h"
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
    test_screen(1280, 720);
    test_screen(320, 480);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_deinit();
    puts("Options: node name sheet, CMD_SET_ADVERT_NAME, failure, ANNONCER and lifetime passed");
    return EXIT_SUCCESS;
}
