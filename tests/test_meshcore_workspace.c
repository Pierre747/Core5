#include "ui/meshcore_motion.h"
#include "ui/meshcore_workspace.h"
#include "ui/meshcore_radar.h"
#include "ui_test_helpers.h"
static uint32_t now;
static uint32_t clock_now(void) { return now; }
static void advance(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; ++i) {
        ++now;
        lv_timer_handler();
    }
}
/* Areas that must stay untouched once the entrance has settled. */
static lv_area_t quiet[7];
static lv_area_t subtitle; /* glitches now and then: not counted */
static unsigned int quiet_count, invalidations, subtitle_redraws;
static bool measuring;
static void check_invalidation(lv_event_t *e)
{
    if (!measuring)
        return;
    const lv_area_t *area = lv_event_get_param(e);
    CHECK(area != NULL);
    if (area->x1 >= subtitle.x1 && area->x2 <= subtitle.x2 && area->y1 >= subtitle.y1 && area->y2 <= subtitle.y2) {
        ++subtitle_redraws;
        return;
    }
    for (unsigned int i = 0; i < quiet_count; ++i)
        if (area->x1 <= quiet[i].x2 && area->x2 >= quiet[i].x1 && area->y1 <= quiet[i].y2 &&
            area->y2 >= quiet[i].y1) {
            fprintf(stderr, "Settled invalidation (%d,%d)-(%d,%d) hits quiet area %u\n", (int)area->x1,
                    (int)area->y1, (int)area->x2, (int)area->y2, i);
            CHECK(false);
        }
    ++invalidations;
}
static void watch(lv_obj_t *object)
{
    CHECK(object != NULL && quiet_count < sizeof(quiet) / sizeof(quiet[0]));
    lv_obj_get_coords(object, &quiet[quiet_count++]);
}
/* After the entrance, only the status signal may be
 * redrawn: title, cards and lower module must not be restyled every tick. */
/* Subtitle: deciphered left to right after the title, then glitches on one
 * to three characters, always back to the real text. */
static void check_subtitle(lv_obj_t *parent)
{
    static const char *const text = "MESH COMMUNICATION // CHANNELS // DIRECT MESSAGES";
    lv_obj_t *w = meshcore_workspace_create(parent, 1);
    CHECK(w);
    meshcore_workspace_set_active(w, true);
    meshcore_workspace_snapshot_t s;
    advance(400); /* halfway through the decipher */
    CHECK(meshcore_workspace_snapshot(w, &s) && strlen(s.description) == strlen(text) && strcmp(s.description, text) != 0);
    size_t same = 0;
    for (size_t i = 0; text[i] != '\0'; ++i) {
        if (text[i] == ' ' || text[i] == '/')
            CHECK(s.description[i] == text[i]); /* separators never move */
        same += s.description[i] == text[i];
    }
    CHECK(strncmp(s.description, "MESH", 4) == 0); /* the start is already clear */
    CHECK(same < strlen(text));
    advance(400); /* 800 ms: fully deciphered */
    CHECK(meshcore_workspace_snapshot(w, &s) && strcmp(s.description, text) == 0 && !s.glitching);
    unsigned int bursts = 0, images = 0, clean = 0;
    bool was = false;
    uint8_t last_slices = 0;
    for (int k = 0; k < 800; ++k) { /* 8 s */
        advance(10);
        /* The text never changes: the glitch is in the drawing. */
        CHECK(meshcore_workspace_snapshot(w, &s) && strcmp(s.description, text) == 0);
        if (s.glitching) {
            CHECK(s.glitch_slices >= 3 && s.glitch_slices <= 7 && s.glitch_shift >= 4 && s.glitch_shift <= 18);
            CHECK(s.glitch_dashes <= 3);
            bursts += !was;
            images += !was || s.glitch_slices != last_slices;
            last_slices = s.glitch_slices;
        } else {
            CHECK(s.glitch_slices == 0 && s.glitch_dashes == 0);
            ++clean;
        }
        was = s.glitching;
    }
    CHECK(bursts >= 3 && bursts <= 14 && images >= bursts && clean > 500); /* bursts, a clean line between */
    /* Paused off screen; replayed on return. */
    meshcore_workspace_set_active(w, false);
    meshcore_workspace_set_active(w, true);
    advance(300);
    CHECK(meshcore_workspace_snapshot(w, &s) && strcmp(s.description, text) != 0);
    lv_obj_delete(w);
}

/* Still motion (the Tab5): the page appears in its final state at once,
 * and the subtitle never glitches. */
static void check_still(lv_obj_t *parent)
{
    meshcore_motion_set_animated(false);
    lv_obj_t *w = meshcore_workspace_create(parent, 0);
    CHECK(w);
    meshcore_workspace_set_active(w, true);
    meshcore_workspace_snapshot_t s;
    CHECK(meshcore_workspace_snapshot(w, &s) && s.running);
    CHECK(s.cards[0] == 1000 && s.cards[1] == 1000 && s.cards[2] == 1000 && s.cards[3] == 1000);
    CHECK(s.typed_characters == 18);
    CHECK(lv_obj_get_style_opa(meshcore_workspace_body(w), 0) == 255);
    advance(16);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled);
    for (unsigned int i = 0; i < 300; ++i) { /* 10 s: bursts come every 0.6-1.8 s when moving */
        advance(33);
        CHECK(meshcore_workspace_snapshot(w, &s) && !s.glitching);
    }
    meshcore_workspace_set_active(w, false);
    meshcore_workspace_set_active(w, true); /* returning: final state again */
    CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[3] == 1000 && s.typed_characters == 18);
    lv_obj_delete(w);
    meshcore_motion_set_animated(true);
}

static void check_settled(lv_display_t *display, lv_obj_t *parent)
{
    lv_obj_t *w = meshcore_workspace_create(parent, 0);
    CHECK(w);
    meshcore_workspace_set_active(w, true);
    meshcore_workspace_snapshot_t s;
    advance(1270);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.running && !s.settled && s.card_count == 4);
    advance(30); /* the fourth card sweep ends at 1280 ms */
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled);
    CHECK(s.cards[0] == 1000 && s.cards[1] == 1000 && s.cards[2] == 1000 && s.cards[3] == 1000);
    CHECK(s.typed_characters == 18);
    CHECK(lv_obj_get_style_opa(meshcore_workspace_body(w), 0) == 255);
    lv_obj_update_layout(w);
    quiet_count = 0;
    watch(find_text(w, "ACCUEIL"));
    watch(meshcore_workspace_body(w));
    watch(lv_obj_get_parent(find_text(w, "FRÉQ.")));
    watch(lv_obj_get_parent(find_text(w, "SF")));
    watch(lv_obj_get_parent(find_text(w, "CR")));
    watch(lv_obj_get_parent(find_text(w, "BW")));
    lv_obj_t *line = find_text(w, "LIVE NETWORK TELEMETRY // MESHCORE RADIO // COMPANION");
    CHECK(line != NULL);
    lv_obj_get_coords(line, &subtitle);
    /* LVGL invalidates a label with a small margin for glyph overhang. */
    subtitle.x1 -= 4;
    subtitle.x2 += 4; /* the label already includes GLITCH_REACH on both sides */
    subtitle.y1 -= 4;
    subtitle.y2 += 4;
    /* No module: the indicator is static (0.6.9: no cursor after the breadcrumb). */
    lv_obj_t *status = find_text(w, "AUCUN MODULE");
    CHECK(status != NULL && s.link == MESHCORE_LINK_DISCONNECTED && s.announce == 1000);
    lv_obj_t *signal = lv_obj_get_parent(status);
    watch(signal);
    lv_display_add_event_cb(display, check_invalidation, LV_EVENT_INVALIDATE_AREA, NULL);
    invalidations = 0;
    measuring = true;
    subtitle_redraws = 0;
    advance(3000);
    measuring = false;
    CHECK(invalidations < 20);
    CHECK(subtitle_redraws >= 2 && subtitle_redraws < 40); /* a few glitches, not every frame */

    /* Connected: a burst, then permanent waves; still nothing else redrawn. */
    --quiet_count; /* the signal may animate now */
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTED);
    CHECK(strcmp(lv_label_get_text(status), "MODULE CONNECTÉ") == 0);
    lv_obj_update_layout(w);
    check_inside(status, signal);
    check_inside(signal, w);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.link == MESHCORE_LINK_CONNECTED && s.announce == 0);
    advance(600);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.announce >= 450 && s.announce <= 550);
    advance(600);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.announce == 1000);
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTED); /* same state: no new burst */
    CHECK(meshcore_workspace_snapshot(w, &s) && s.announce == 1000);
    invalidations = 0;
    measuring = true;
    advance(3000);
    measuring = false;
    CHECK(invalidations > 100);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled && s.running);

    /* Connecting animates; an error is static; invalid states are ignored. */
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTING);
    CHECK(strcmp(lv_label_get_text(status), "CONNEXION EN COURS…") == 0);
    lv_obj_update_layout(w);
    check_inside(status, signal);
    check_inside(signal, w);
    /* One line, and the indicator keeps the page's right margin. */
    CHECK(lv_obj_get_height(status) <= lv_font_get_line_height(lv_obj_get_style_text_font(status, 0)) + 2);
    lv_area_t sig, page;
    lv_obj_get_coords(signal, &sig);
    lv_obj_get_coords(w, &page);
    CHECK(sig.x2 <= page.x2 - 52 + 1);
    invalidations = 0;
    measuring = true;
    advance(1000);
    measuring = false;
    CHECK(invalidations > 30);
    meshcore_workspace_set_link(w, MESHCORE_LINK_ERROR);
    CHECK(strcmp(lv_label_get_text(status), "ERREUR MODULE") == 0);
    meshcore_workspace_set_link(w, (meshcore_link_state_t)9);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.link == MESHCORE_LINK_ERROR);
    lv_obj_update_layout(w);
    watch(signal);
    advance(16); /* let the label change land outside the measurement */
    invalidations = 0;
    measuring = true;
    advance(2000);
    measuring = false;
    CHECK(invalidations < 10);
    --quiet_count;
    meshcore_workspace_set_link(w, MESHCORE_LINK_CONNECTED);
    CHECK(meshcore_workspace_snapshot(w, &s));
    advance(525);

    /* A resize re-lays out clips; the final state is reapplied. */
    lv_obj_t *clip = lv_obj_get_parent(lv_obj_get_parent(find_text(w, "CR")));
    lv_obj_set_width(w, 1000);
    lv_obj_update_layout(w);
    advance(16);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled && s.cards[2] == 1000);
    lv_obj_t *card = lv_obj_get_parent(find_text(w, "CR"));
    CHECK(lv_obj_get_width(clip) == lv_obj_get_width(card) && lv_obj_get_width(card) < 341);
    CHECK(lv_obj_get_style_opa(clip, 0) == 255);

    /* Leaving and returning replays the full entrance. */
    meshcore_workspace_set_active(w, false);
    meshcore_workspace_set_active(w, true);
    CHECK(meshcore_workspace_snapshot(w, &s) && !s.settled && s.elapsed_ms == 0 && s.cards[0] == 0);
    advance(1300);
    CHECK(meshcore_workspace_snapshot(w, &s) && s.settled);
    lv_display_remove_event_cb_with_user_data(display, check_invalidation, NULL);
    lv_obj_delete(w);
}
/* Node identity replaces SECURE DATA LINK, right-aligned at the margin. */
static void check_identity(lv_obj_t *parent)
{
    lv_obj_t *w = meshcore_workspace_create(parent, 2);
    CHECK(w && find_text(w, "MESHCORE") && !find_text(w, "SECURE DATA LINK"));
    meshcore_workspace_set_identity(w, "T5 Démo");
    lv_obj_update_layout(w);
    lv_obj_t *id = find_text(w, "T5 Démo • MESHCORE");
    CHECK(id != NULL);
    lv_area_t a, page, title;
    lv_obj_get_coords(id, &a);
    lv_obj_get_coords(w, &page);
    CHECK(a.x2 <= page.x2 - 52 + 1 && a.x2 >= page.x2 - 52 - 2);
    lv_obj_get_coords(find_text(w, "03 / CONTACTS"), &title);
    CHECK(a.x1 > title.x2 && lv_obj_get_height(id) < 20); /* one line, no overlap */
    meshcore_workspace_set_identity(w, "");
    CHECK(find_text(w, "MESHCORE") == id);
    meshcore_workspace_set_identity(w, "\xC3");
    CHECK(strcmp(lv_label_get_text(id), "MESHCORE") == 0);
    meshcore_workspace_set_identity(w, "Relais du Pont de Marmande 47");
    lv_obj_update_layout(w);
    lv_obj_get_coords(id, &a);
    CHECK(a.x2 <= page.x2 - 52 + 1 && a.x1 > title.x2);
    meshcore_workspace_set_identity(NULL, "x");
    lv_obj_delete(w);
}

/* Home cards follow the radio configuration; other pages ignore it. */
static void check_radio(lv_obj_t *parent)
{
    char text[12];
    static const struct { uint32_t hz; const char *mhz; } freq[] = {
        {869618000UL, "869.618"}, {868000000UL, "868.000"}, {433175000UL, "433.175"}, {915000499UL, "915.000"}};
    for (size_t i = 0; i < sizeof(freq) / sizeof(freq[0]); ++i) {
        meshcore_workspace_format_frequency(freq[i].hz, text);
        CHECK(strcmp(text, freq[i].mhz) == 0);
    }
    static const struct { uint32_t hz; const char *khz; } bw[] = {
        {62500, "62.5"}, {125000, "125"}, {250000, "250"}, {31250, "31.25"}, {7800, "7.8"}, {41700, "41.7"}};
    for (size_t i = 0; i < sizeof(bw) / sizeof(bw[0]); ++i) {
        meshcore_workspace_format_bandwidth(bw[i].hz, text);
        CHECK(strcmp(text, bw[i].khz) == 0);
    }

    lv_obj_t *w = meshcore_workspace_create(parent, 0);
    CHECK(w);
    lv_obj_update_layout(w);
    meshcore_workspace_set_messages(w, (const int[3]){1, 2, 3}, (const int[3]){4, 5, 6}); /* not the Messages page: ignored */
    CHECK(meshcore_workspace_unread_badge(w, 1) == NULL);
    CHECK(!find_text(w, "CHANNELS"));
    lv_obj_t *card = lv_obj_get_parent(find_text(w, "BW"));
    lv_obj_t *value = lv_obj_get_child(card, 1), *unit = lv_obj_get_child(card, 3);
    CHECK(strcmp(lv_label_get_text(value), "—") == 0 && strcmp(lv_label_get_text(unit), "kHz") == 0);
    meshcore_radio_config_t radio = {869618000UL, 62500UL, 8, 8, 14, true, "EU/UK Narrow"};
    meshcore_workspace_set_radio(w, &radio);
    CHECK(find_text(w, "869.618") && find_text(w, "SF8") && find_text(w, "4/8") && find_text(w, "62.5"));
    lv_obj_update_layout(w);
    lv_area_t v, u;
    lv_obj_get_coords(value, &v);
    lv_obj_get_coords(unit, &u);
    CHECK(u.x1 > v.x1 + 20); /* unit after the value */
    radio.bandwidth_hz = 250000;
    radio.spreading_factor = 11;
    radio.coding_rate = 5;
    radio.frequency_hz = 433175000UL;
    meshcore_workspace_set_radio(w, &radio);
    CHECK(find_text(w, "433.175") && find_text(w, "SF11") && find_text(w, "4/5") && find_text(w, "250"));
    lv_obj_update_layout(w);
    /* Values and units stay inside their cards (the empty terminal line of an
     * inactive page is zero-sized, so no whole-tree check here). */
    for (const char *const *name = (const char *const[]){"OPERATING FREQUENCY", "SPREADING FACTOR", "CODING RATE",
                                                         "BANDWIDTH", NULL};
         *name != NULL; ++name) {
        lv_obj_t *c = lv_obj_get_parent(find_text(w, *name));
        for (uint32_t k = 0; k < lv_obj_get_child_count(c); ++k)
            check_inside(lv_obj_get_child(c, (int32_t)k), c);
    }
    radio.spreading_factor = 13; /* invalid configuration: shown as unknown */
    meshcore_workspace_set_radio(w, &radio);
    CHECK(strcmp(lv_label_get_text(value), "—") == 0);
    meshcore_workspace_set_radio(w, NULL);
    CHECK(strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_parent(find_text(w, "FRÉQ.")), 1)),
                 "—") == 0);
    lv_obj_delete(w);

    lv_obj_t *other = meshcore_workspace_create(parent, 1);
    CHECK(other);
    radio.spreading_factor = 8;
    meshcore_workspace_set_radio(other, &radio);
    CHECK(find_text(other, "CHANNELS") && find_text(other, "DM") && find_text(other, "ROOMS"));
    CHECK(!find_text(other, "SF8") && !find_text(other, "BANDWIDTH"));
    /* Messages cards (0.9.17): channels, DM conversations, rooms; the unread
     * DMs in a pink badge after the DM count, hidden at 0 or unknown. */
    lv_obj_update_layout(other);
    lv_obj_t *dm = lv_obj_get_parent(find_text(other, "DM"));
    lv_obj_t *dm_value = lv_obj_get_child(dm, 1), *badge = meshcore_workspace_unread_badge(other, 1);
    CHECK(lv_obj_get_child_count(dm) == 3); /* name, count, number: no unit any more */
    CHECK(strcmp(lv_label_get_text(dm_value), "—") == 0 && badge != NULL && lv_obj_is_hidden(badge));
    meshcore_workspace_set_messages(other, (const int[3]){2, 4, 1}, (const int[3]){0, 0, 0});
    CHECK(strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_parent(find_text(other, "CHANNELS")), 1)), "2") == 0);
    CHECK(strcmp(lv_label_get_text(dm_value), "4") == 0 && lv_obj_is_hidden(badge));
    meshcore_workspace_set_messages(other, (const int[3]){2, 4, 1}, (const int[3]){0, 5, 0});
    CHECK(!lv_obj_is_hidden(badge) && strcmp(lv_label_get_text(lv_obj_get_child(badge, 0)), "5") == 0);
    CHECK(strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_parent(find_text(other, "ROOMS")), 1)), "1") == 0);
    lv_obj_update_layout(other);
    for (uint32_t k = 0; k < lv_obj_get_child_count(dm); ++k)
        check_inside(lv_obj_get_child(dm, (int32_t)k), dm);
    /* 64 px strip: name on the left, count then badge on the right, the
     * badge centred on the strip and inside it. */
    lv_area_t card_box, value_box, badge_box, name_box;
    lv_obj_get_coords(dm, &card_box);
    lv_obj_get_coords(dm_value, &value_box);
    lv_obj_get_coords(badge, &badge_box);
    lv_obj_get_coords(find_text(other, "DM"), &name_box);
    CHECK(lv_area_get_height(&card_box) == 64);
    CHECK(abs(badge_box.x2 - (card_box.x2 - 16)) <= 2 && badge_box.x1 > value_box.x2);
    CHECK(badge_box.y1 > card_box.y1 && badge_box.y2 < card_box.y2);
    CHECK(abs((badge_box.y1 + badge_box.y2) / 2 - (card_box.y1 + card_box.y2) / 2) <= 2);
    CHECK(abs(name_box.x1 - (card_box.x1 + 16)) <= 1 && name_box.x2 < value_box.x1); /* + the border */
    meshcore_workspace_set_messages(other, (const int[3]){2, 4, 1}, (const int[3]){0, 1500, 0});
    CHECK(strcmp(lv_label_get_text(lv_obj_get_child(badge, 0)), "999") == 0);
    meshcore_workspace_set_messages(other, (const int[3]){2, 4, 1}, (const int[3]){0, 0, 0}); /* all read: no badge */
    CHECK(lv_obj_is_hidden(badge));
    /* 0.9.18: channels and rooms too, the same badge, inside their cards. */
    meshcore_workspace_set_messages(other, (const int[3]){2, 4, 1}, (const int[3]){7, 0, 3});
    lv_obj_update_layout(other);
    for (unsigned int k = 0; k < 3; ++k) {
        lv_obj_t *b = meshcore_workspace_unread_badge(other, k);
        CHECK(b != NULL && lv_obj_is_hidden(b) == (k == 1));
        if (k == 1)
            continue;
        CHECK(strcmp(lv_label_get_text(lv_obj_get_child(b, 0)), k == 0 ? "7" : "3") == 0);
        lv_obj_t *c = lv_obj_get_child(lv_obj_get_parent(b), 0); /* the card, in the same clip */
        lv_area_t cb, bb, vb;
        lv_obj_get_coords(c, &cb);
        lv_obj_get_coords(b, &bb);
        lv_obj_get_coords(lv_obj_get_child(c, 1), &vb);
        CHECK(bb.x1 > vb.x2 && bb.x2 <= cb.x2 && bb.y1 > cb.y1 && bb.y2 < cb.y2);
    }
    meshcore_workspace_set_messages(other, (const int[3]){2, 4, 1}, NULL); /* NULL: no badge anywhere */
    lv_obj_update_layout(other);
    for (unsigned int k = 0; k < 3; ++k)
        CHECK(lv_obj_is_hidden(meshcore_workspace_unread_badge(other, k)));
    lv_obj_t *channels_card = lv_obj_get_parent(find_text(other, "CHANNELS"));
    lv_area_t cc, cv;
    lv_obj_get_coords(channels_card, &cc);
    lv_obj_get_coords(lv_obj_get_child(channels_card, 1), &cv);
    CHECK(lv_area_get_width(&cv) > 0 && abs(cv.x2 - (cc.x2 - 16)) <= 2); /* no unit: the number at the right */
    meshcore_workspace_set_messages(other, (const int[3]){-1, 123456, -1}, (const int[3]){3, 3, 3});
    CHECK(lv_obj_is_hidden(meshcore_workspace_unread_badge(other, 0)) && lv_obj_is_hidden(meshcore_workspace_unread_badge(other, 2))); /* "—": no badge */
    CHECK(strcmp(lv_label_get_text(dm_value), "99999") == 0);
    CHECK(strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_parent(find_text(other, "ROOMS")), 1)), "—") == 0);
    meshcore_workspace_snapshot_t s;
    CHECK(meshcore_workspace_snapshot(other, &s) && s.card_count == 3);
    lv_obj_delete(other);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    lv_display_t *d = lv_display_create(1280, 720);
    CHECK(d);
    lv_display_delete_refr_timer(d);
    lv_obj_t *parent = lv_display_get_screen_active(d);
    unsigned int timers = timer_count();
    CHECK(!meshcore_workspace_create(NULL, 0) && !meshcore_workspace_create(parent, 5));
    lv_obj_t * isolated=meshcore_workspace_create(parent,0);
    lv_obj_t * external=meshcore_radar_create(parent);
    CHECK(isolated && external);
    meshcore_workspace_set_radar(isolated,external);
    CHECK(meshcore_workspace_radar(isolated)==NULL);
    lv_obj_delete(isolated);
    meshcore_radar_snapshot_t untouched;
    CHECK(meshcore_radar_snapshot(external,&untouched));
    lv_obj_delete(external);
    CHECK(timer_count()==timers);
    for (unsigned int i = 0; i < 30; ++i) {
        now = UINT32_MAX - 500;
        lv_obj_t *w = meshcore_workspace_create(parent, 0);
        CHECK(w);
        meshcore_workspace_snapshot_t s;
        CHECK(meshcore_workspace_snapshot(w, &s) && !s.running && s.typed_characters == 0);
        meshcore_workspace_set_active(w, true);
        advance(48);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.typed_characters == 1 && s.cards[0] == 0);
        advance(64);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[0] > 0 && s.cards[1] == 0 && s.cards[2] == 0);
        advance(176);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[1] > 0 && s.cards[2] == 0);
        advance(160);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[2] > 0);
        advance(320);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[0] == 1000 && s.cards[1] < 1000);
        advance(432);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.cards[2] == 1000 && s.typed_characters == 18);
        CHECK(find_text(w, "NETWORK / OVERVIEW"));
        lv_obj_t *title = find_text(w, "ACCUEIL");
        CHECK(title && lv_obj_get_style_opa(title, 0) == 255);
        CHECK(lv_obj_get_style_opa(meshcore_workspace_body(w), 0) == 255);
        meshcore_workspace_set_active(w, false);
        uint32_t frozen = s.elapsed_ms;
        advance(2000);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.elapsed_ms == frozen);
        meshcore_workspace_set_active(w, true);
        CHECK(meshcore_workspace_snapshot(w, &s) && s.elapsed_ms == 0 && !s.cards[0]);
        advance(1056);
        CHECK(meshcore_workspace_snapshot(w, &s));
        advance(300);
        meshcore_workspace_replay(w);
        advance(50);
        lv_obj_delete(w);
        CHECK(timer_count() == timers);
        advance(2000);
        CHECK(lv_mem_test() == LV_RESULT_OK);
    }
    now = UINT32_MAX - 1500; /* Settle across the tick wrap as well. */
    check_settled(d, parent);
    check_subtitle(parent);
    check_radio(parent);
    check_identity(parent);
    check_still(parent);
    CHECK(timer_count() == timers);
    CHECK(lv_mem_test() == LV_RESULT_OK);
    lv_display_delete(d);
    lv_deinit();
    puts("Workspace: terminal, staggered reveals, restart, tick wrap, deletion and still motion passed");
    return EXIT_SUCCESS;
}
