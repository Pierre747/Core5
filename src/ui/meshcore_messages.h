#ifndef MESHCORE_MESSAGES_H
#define MESHCORE_MESSAGES_H
/* Messages screen, inside a Messages workspace:
 * - the CHANNELS / DM / ROOMS cards filter the conversation list shown in
 *   the workspace body (DM selected at start);
 * - a conversation opens on the workspace stage, over the whole page: the
 *   top bar, the left menu and the bottom line of the navigation stay;
 * - in the header: TOUT LU, shown only while something is unread (local:
 *   MeshCore has no read receipt), and + CANAL, which opens the channel
 *   sheet (scan a QR code with the camera, Public, #hashtag, join or create
 *   a private channel; see meshcore_channel_sheet.h and meshcore_scanner.h);
 *   a new channel opens at once, and a channel just created shows its QR
 *   code to invite the members;
 * - a channel's QR code (meshcore://channel/add link, read by the MeshCore
 *   app): PARTAGER in the head of its conversation, or a long press on its
 *   row, "Partager le canal (QR)".
 *
 * A room not logged in (CMD_SEND_LOGIN) turns the composer into its login:
 * password field (empty for the guest access), CONNEXION, a line saying what
 * to do, the wait and a refusal; once logged in it is a normal composer.
 *
 * MeshCore cannot edit or recall a message once sent, so the only action on
 * a message is Renvoyer, offered by a long press on an own message that was
 * not received (no acknowledgement).
 *
 * UI thread only. The model is borrowed: bind NULL before it goes away.
 * meshcore_messages_update() only reads the model, so a model listener may
 * call it; writes (send, resend, mark as read) happen on user actions, or on
 * a deferred timer for a message arriving in the open conversation. */
#include "lvgl/lvgl.h"
#include "app/meshcore_model.h"

/* Returns the handle (the list container, child of the workspace body), or
 * NULL on failure. Everything is deleted with the workspace. */
lv_obj_t *meshcore_messages_create(lv_obj_t *workspace);
void meshcore_messages_bind_model(lv_obj_t *messages, meshcore_model_t *model);
/* Redraws what changed in the model (list, open conversation). */
void meshcore_messages_update(lv_obj_t *messages);
void meshcore_messages_set_filter(lv_obj_t *messages, meshcore_conversation_type_t type);
/* Opens a conversation (marks it as read) or returns to the list (which
 * also dismisses the conversation menu). A long press on a list row offers
 * "Supprimer l'historique" (this device's copy only, see
 * meshcore_model_clear_conversation) and deleting the conversation itself:
 * "Supprimer le canal" (slot emptied on the radio), "Retirer le contact" or
 * "Retirer la room" (contact removed from the radio); each is confirmed
 * first, and a deletion leaves the list once the radio confirms it. */
bool meshcore_messages_open(lv_obj_t *messages, size_t conversation);
void meshcore_messages_close(lv_obj_t *messages);

/* A conversation shows its last MESHCORE_MESSAGES_PAGE messages; EARLIER
 * MESSAGES at the top adds as many older ones (0.9.16: up to 200 kept). */
#define MESHCORE_MESSAGES_PAGE 50U

typedef struct {
    bool open;                 /* a conversation covers the page */
    size_t conversation;       /* meaningful when open */
    meshcore_conversation_type_t filter;
    size_t rows;               /* conversations listed */
    size_t bubbles;            /* messages shown in the open conversation */
    size_t earlier;            /* older ones not shown (0.9.16: MESHCORE_MESSAGES_PAGE at a time) */
    lv_obj_t *earlier_button;  /* EARLIER MESSAGES, NULL when none */
    bool keyboard;             /* on-screen keyboard shown */
    bool menu;                 /* Renvoyer menu shown */
    uint32_t menu_message;     /* message the menu acts on */
    lv_obj_t *menu_resend;     /* Renvoyer, NULL when hidden or no menu */
    lv_obj_t *menu_delete;     /* Supprimer, NULL when no menu */
    lv_obj_t *menu_path;       /* 0.9.41: the path on the map, NULL when hidden */
    lv_obj_t *menu_info;       /* 0.9.44: the message's Info, NULL when no menu */
    lv_obj_t *menu_reply;      /* 1.0.4: Répondre (channel or room, received), NULL when hidden */
    lv_obj_t *input;           /* the message input box */
    lv_obj_t *quick;           /* 0.9.44: quick replies button, NULL when hidden (room login) */
    lv_obj_t *where;           /* 1.2.2: my position into the input, NULL when hidden (room login) */
    char note[200];            /* 1.2.2: the note over the composer, "" when hidden */
    unsigned int positions;    /* 1.2.2: messages with ON THE MAP */
    lv_obj_t *position_chip;   /* ... the last one's button */
    bool replies_open;         /* ... its list shown */
    lv_obj_t *reply_items[10]; /* ... its sentences (MESHCORE_QUICK_REPLIES_MAX) */
    size_t text_limit;         /* bytes allowed in the input box */
    bool list_menu;            /* conversation menu shown over the list */
    bool list_confirm;         /* ... at its confirmation step */
    bool list_remove;          /* ... of deleting the conversation itself */
    size_t list_menu_conversation;
    bool read_all;             /* TOUT LU shown in the header */
    bool share;                /* QR code card shown */
    char share_url[256];       /* its link, "" when hidden */
    lv_obj_t *chat_share;      /* PARTAGER in the conversation head, NULL if hidden */
    lv_obj_t *scanner;         /* QR scanner of the channel sheet */
    bool login, logging;       /* open room asks its password; login sent */
    char login_note[160];      /* what the room login line says */
} meshcore_messages_snapshot_t;
bool meshcore_messages_snapshot(lv_obj_t *messages, meshcore_messages_snapshot_t *output);
/* For tests and captures: the channel sheet, and the header buttons. */
lv_obj_t *meshcore_messages_channel_sheet(lv_obj_t *messages);
lv_obj_t *meshcore_messages_header_button(lv_obj_t *messages, bool add_channel);

/* Status line under a message: "14:12 • envoyé ✓", "14:12 • reçu ✓✓",
 * "14:12 • diffusé ✓", "14:12 • diffusé ✓ • relayé 3 fois", "14:12 •
 * aucun relais entendu • appui long pour renvoyer" (channel) or
 * "11:47 • non reçu • appui long pour renvoyer"
 * (✓ is LV_SYMBOL_OK). No read receipt exists in MeshCore. */
#define MESHCORE_MESSAGES_STATUS_SIZE 160U
void meshcore_messages_status_text(const meshcore_model_t *model, size_t conversation,
                                   const meshcore_message_t *message, char output[MESHCORE_MESSAGES_STATUS_SIZE]);
#endif
