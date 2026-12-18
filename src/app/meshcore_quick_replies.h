#ifndef MESHCORE_QUICK_REPLIES_H
#define MESHCORE_QUICK_REPLIES_H
/* Quick replies (0.9.44): up to 10 sentences ready to send, offered by the
 * button beside the message field and set in Options › Keyboard and
 * language. Until the user changes them, the examples below in the
 * interface's language; once changed, kept in core5/config/quick_replies.txt
 * (microSD, or the Tab5 memory without a card) and in backups.
 *
 * File: one sentence per line, lines starting with '#' are comments. No
 * LVGL; one list for the program, UI thread only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_QUICK_REPLIES_MAX 10U
#define MESHCORE_QUICK_REPLY_BYTES 120U /* of UTF-8; a message takes 150 at most */
#define MESHCORE_QUICK_REPLIES_PATH "core5/config/quick_replies.txt"
#define MESHCORE_QUICK_REPLIES_TEXT (MESHCORE_QUICK_REPLIES_MAX * (MESHCORE_QUICK_REPLY_BYTES + 1U) + 96U)

/* Storage root (NULL or "": in memory only); its file is read now, else the
 * examples are offered. */
void meshcore_quick_replies_set_storage(const char *root);
size_t meshcore_quick_replies_count(void);
/* The sentence at index (translated when it is an example); NULL past the
 * end. */
const char *meshcore_quick_replies_at(size_t index);
/* Whether the user changed the list (false: the examples). */
bool meshcore_quick_replies_custom(void);
/* Changes once every edit, for the screens to rebuild. */
uint32_t meshcore_quick_replies_generation(void);
/* Edits, each written at once. Text trimmed of spaces; refused when empty,
 * longer than MESHCORE_QUICK_REPLY_BYTES, not UTF-8 or with a control
 * character. */
bool meshcore_quick_replies_set(size_t index, const char *text);
bool meshcore_quick_replies_add(const char *text);
bool meshcore_quick_replies_remove(size_t index);
/* One step towards the top (up) or the bottom. */
bool meshcore_quick_replies_move(size_t index, bool up);
/* The whole list replaced (a backup restored); written at once. Invalid
 * entries skipped. */
void meshcore_quick_replies_replace(const char *const *texts, size_t count);
/* The examples back; the file removed. */
void meshcore_quick_replies_reset(void);
/* Forgets the user's list in memory and stops writing (emergency wipe). */
void meshcore_quick_replies_forget(void);

/* The file's text, and reading one (for tests and backups). replies:
 * at most MESHCORE_QUICK_REPLIES_MAX taken. */
size_t meshcore_quick_replies_compose(char *out, size_t size);
size_t meshcore_quick_replies_parse(const char *text);
/* Whether text is a valid sentence once trimmed (out: the trimmed copy, at
 * least MESHCORE_QUICK_REPLY_BYTES + 1). */
bool meshcore_quick_replies_clean(const char *text, char *out);
#endif
