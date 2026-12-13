#ifndef MESHCORE_WORKSPACE_H
#define MESHCORE_WORKSPACE_H
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"
/* Parent-owned workspace; fixed-size animation state and one paused timer.
 * UI thread only. Object user_data is reserved. Delete the workspace or parent,
 * not its structural children. Body is a borrowed container for caller content. */
lv_obj_t *meshcore_workspace_create(lv_obj_t *parent, unsigned int page);
lv_obj_t *meshcore_workspace_body(lv_obj_t *workspace);
/* Borrowed container covering the page below the top of the workspace,
 * hidden until staged. Staged, it is shown and the header, cards and body
 * are hidden (a conversation opened in full). */
lv_obj_t *meshcore_workspace_stage(lv_obj_t *workspace);
/* Borrowed row container for header actions: right-aligned left of the
 * module state on its line (on the compact layout, at the right end of the
 * title line); empty by default, hidden when staged, fades in with the title. */
lv_obj_t *meshcore_workspace_header(lv_obj_t *workspace);
/* Call after adding or removing header children (shown only when not empty). */
void meshcore_workspace_header_changed(lv_obj_t *workspace);
void meshcore_workspace_set_staged(lv_obj_t *workspace, bool staged);
bool meshcore_workspace_is_staged(lv_obj_t *workspace);
/* Card slot (index < card count), e.g. to make it clickable; NULL otherwise. */
lv_obj_t *meshcore_workspace_card(lv_obj_t *workspace, unsigned int index);
/* Highlights one card (-1 for none), as a selected filter. */
void meshcore_workspace_set_card_selected(lv_obj_t *workspace, int index);
/* Value (11 bytes at most) and unit (NULL: unchanged) of a card. */
void meshcore_workspace_set_card_value(lv_obj_t *workspace, unsigned int index, const char *value, const char *unit);
int meshcore_workspace_card_selected(lv_obj_t *workspace);
void meshcore_workspace_set_active(lv_obj_t *workspace, bool active);
void meshcore_workspace_replay(lv_obj_t *workspace);
void meshcore_workspace_set_radar(lv_obj_t *workspace, lv_obj_t *radar);
lv_obj_t *meshcore_workspace_radar(lv_obj_t *workspace);
typedef struct {
    uint32_t elapsed_ms;
    uint16_t cards[4]; /* 0..1000, actual clipping progress */
    unsigned int card_count;
    uint8_t typed_characters;
    bool running;
    bool settled; /* Entrance complete; only the status signal animates. */
    meshcore_link_state_t link; /* radio module state shown by the signal */
    uint16_t announce;          /* 0..1000 connection burst, 1000 when over */
    /* Subtitle line: deciphered in 0.6 s after the title, then short glitch
     * bursts (bands shifted sideways, thin dashes, a ghost copy). */
    char description[96]; /* text shown now */
    bool glitching;       /* a burst is on */
    uint8_t glitch_slices, glitch_dashes, glitch_shift; /* current image; shift: largest, px (<= 18) */
} meshcore_workspace_snapshot_t;
/* Radio module indicator: "AUCUN MODULE" (static), "CONNEXION EN COURS…"
 * (spinner), "MODULE CONNECTÉ" (burst, then permanent waves) or
 * "ERREUR MODULE" (static). Starts with no module. */
void meshcore_workspace_set_link(lv_obj_t *workspace, meshcore_link_state_t link);
/* Top-right line: "<node name> • MESHCORE", or "MESHCORE" when the name is
 * unknown (NULL, empty or invalid). */
void meshcore_workspace_set_identity(lv_obj_t *workspace, const char *name);
/* Backdrop page (the map): the body fills the whole page behind the titles,
 * the module state and the header, and the cards are hidden. */
void meshcore_workspace_set_backdrop(lv_obj_t *workspace, bool backdrop);
/* No cards (Options): they are hidden and the body starts where they were. */
void meshcore_workspace_set_cardless(lv_obj_t *workspace, bool cardless);
/* No header (breadcrumb, title, description, state) nor cards: the body from
 * the top of the page (Options since 0.7.0). */
void meshcore_workspace_set_headless(lv_obj_t *workspace, bool headless);
/* Home cards: frequency (MHz), spreading factor, coding rate and bandwidth
 * (kHz) of the radio configuration; NULL shows "—". Other pages ignore it. */
void meshcore_workspace_set_radio(lv_obj_t *workspace, const meshcore_radio_config_t *radio);
/* Messages cards: counts[] of channels, direct-message conversations and
 * known room servers (negative: "—"), and unread[] the unread messages of
 * each, in a pink badge beside the count (hidden at 0; 0.9.17 for the DM
 * card, every card 0.9.18). unread may be NULL. Other pages ignore it. */
void meshcore_workspace_set_messages(lv_obj_t *workspace, const int counts[3], const int unread[3]);
/* The unread badge of a card (tests); NULL on other pages. */
lv_obj_t *meshcore_workspace_unread_badge(lv_obj_t *workspace, unsigned int card);
/* Contacts cards: clients, repeaters and room servers known (-1: "—"),
 * centred like the Messages counts. */
void meshcore_workspace_set_contacts(lv_obj_t *workspace, int clients, int repeaters, int rooms);
/* Card texts, also used by tests: output holds at least 12 bytes. */
void meshcore_workspace_format_frequency(uint32_t hz, char output[12]);
void meshcore_workspace_format_bandwidth(uint32_t hz, char output[12]);
bool meshcore_workspace_snapshot(lv_obj_t *workspace, meshcore_workspace_snapshot_t *output);
#endif
