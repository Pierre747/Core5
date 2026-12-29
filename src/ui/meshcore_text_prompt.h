#ifndef MESHCORE_TEXT_PROMPT_H
#define MESHCORE_TEXT_PROMPT_H
/* A short text to type (0.9.44): a node's name given by the user, a quick
 * reply. A panel over a dimmed screen with a title, a note, one field and
 * the CORE5 keyboard, shown at once; SAVE, CANCEL and an optional third
 * button (REMETTRE LE NOM D'ORIGINE...). The text is trimmed of spaces and
 * kept within max_bytes of UTF-8 (whole characters).
 *
 * One prompt at a time: opening another closes the first (as cancelled).
 * It deletes itself once answered; done is called first. */
#include "lvgl/lvgl.h"
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_TEXT_PROMPT_MAX 160U /* bytes of text, at most */

typedef enum {
    MESHCORE_TEXT_PROMPT_CANCELLED,
    MESHCORE_TEXT_PROMPT_SAVED, /* text: what was typed, trimmed (may be "") */
    MESHCORE_TEXT_PROMPT_EXTRA  /* the third button */
} meshcore_text_prompt_answer_t;

typedef void (*meshcore_text_prompt_done_t)(meshcore_text_prompt_answer_t answer, const char *text, void *user_data);

typedef struct {
    const char *title;       /* "RENAME" */
    const char *note;        /* under the field, may be NULL */
    const char *text;        /* to start with, may be NULL */
    const char *placeholder; /* may be NULL */
    const char *save;        /* NULL: SAVE */
    const char *extra;       /* third button, NULL: none */
    size_t max_bytes;        /* 1..MESHCORE_TEXT_PROMPT_MAX */
    bool allow_empty;        /* SAVE with nothing typed */
} meshcore_text_prompt_t;

/* Over parent (a page workspace or the stage), full size. NULL on failure. */
lv_obj_t *meshcore_text_prompt_open(lv_obj_t *parent, bool compact, const meshcore_text_prompt_t *prompt,
                                    meshcore_text_prompt_done_t done, void *user_data);
/* The prompt shown, NULL if none. */
lv_obj_t *meshcore_text_prompt_current(void);
/* Closes it as cancelled (done is called). */
void meshcore_text_prompt_cancel(void);

typedef struct {
    lv_obj_t *field, *save, *cancel, *extra; /* extra NULL when none */
    bool keyboard;                           /* shown */
    char title[64];
} meshcore_text_prompt_snapshot_t;
bool meshcore_text_prompt_snapshot(meshcore_text_prompt_snapshot_t *out);
#endif
