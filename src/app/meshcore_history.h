#ifndef MESHCORE_HISTORY_H
#define MESHCORE_HISTORY_H
/* Message history kept across restarts (0.9.16). The C6L hands each
 * message over once and forgets it: CORE5 keeps the conversations itself.
 *
 * One file per conversation in <root>/core5/history/ (the microSD, or the
 * Tab5's internal storage when it started without one): "C5HI", a format
 * version, then the sealed content (the Wi-Fi cipher, meshcore_wifi_file.h:
 * AES-256-GCM with this Tab5's key). A card read elsewhere shows nothing; a
 * changed or damaged file is refused, never half read, and left as it is
 * until that conversation is written again. Texts never reach a log.
 *
 * Files are named after the conversation, not its place in the list: "k"
 * and the contact's key prefix for a DM or a room, "c", the radio slot and
 * a hash of the name for a channel. DMs and rooms come back at start;
 * a channel's messages wait for the radio to list that channel, so a
 * channel removed meanwhile does not come back. A conversation removed
 * from the model loses its file.
 *
 * Writes come MESHCORE_HISTORY_QUIET_MS after the last change (fewer
 * writes on the internal flash), and at once with meshcore_history_flush
 * (before a restart). UI thread: same thread as the model. */
#include "meshcore_model.h"
#include "meshcore_wifi_file.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_HISTORY_QUIET_MS 5000U
#define MESHCORE_HISTORY_ID_SIZE 20U
#define MESHCORE_HISTORY_PENDING 16U

typedef struct {
    char dir[160];
    meshcore_wifi_cipher_t cipher;
    bool ready;
    struct {
        char id[MESHCORE_HISTORY_ID_SIZE];
        uint32_t signature; /* of what the file holds */
    } known[MESHCORE_MODEL_MAX_CONVERSATIONS];
    size_t known_count;
    char pending[MESHCORE_HISTORY_PENDING][MESHCORE_HISTORY_ID_SIZE]; /* channel files not matched yet */
    size_t pending_count;
    bool changed;
    uint32_t changed_ms;
    /* Counters for the log and the tests. */
    unsigned int loaded, refused, written, failed, removed;
} meshcore_history_t;

/* root: the store (e.g. /sdcard); false (and nothing kept) without a root
 * or a cipher. */
bool meshcore_history_start(meshcore_history_t *history, const char *root, const meshcore_wifi_cipher_t *cipher);
/* Reads the files once, at start: DMs and rooms now (their conversations
 * added when missing), channels when listed. now_epoch: Unix seconds, 0
 * while unknown (times are set later by meshcore_history_tick). Returns
 * the messages put back. */
size_t meshcore_history_load(meshcore_history_t *history, meshcore_model_t *model, uint32_t now_ms,
                             uint32_t now_epoch);
/* About once a second: dates the messages once the date is known, puts
 * back channels the radio now lists, writes what changed after the quiet
 * delay, removes the files of conversations gone. */
void meshcore_history_tick(meshcore_history_t *history, meshcore_model_t *model, uint32_t now_ms,
                           uint32_t now_epoch);
/* Writes what changed now; false when a write failed. */
bool meshcore_history_flush(meshcore_history_t *history, meshcore_model_t *model, uint32_t now_ms,
                            uint32_t now_epoch);
/* The file name of a conversation (without ".bin"); false for an invalid one. */
bool meshcore_history_id(const meshcore_conversation_t *conversation, char id[MESHCORE_HISTORY_ID_SIZE]);
#endif
