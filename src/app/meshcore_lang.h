#ifndef MESHCORE_LANG_H
#define MESHCORE_LANG_H
/* Language packs on the microSD (0.9.9): core5/lang/<code>.lang, read by
 * meshcore_i18n. CORE5 speaks US English by itself; French and Spanish are
 * packs, downloaded from the CORE5 repository (lang/<code>.lang of the
 * release branch) or copied by hand onto the card.
 *
 * The language in use is chosen at start (meshcore_lang_apply, before the
 * screens are built): a new choice applies after a restart.
 *
 * A download runs in its own thread (it blocks on the network), checks the
 * whole pack (meshcore_i18n_check: header, UTF-8, printf conversions) and
 * writes it atomically; a pack that is not the language asked for, or that
 * holds no usable translation, never reaches the card.
 *
 * Since 0.9.26 the French and Spanish packs of this version are also built
 * in (meshcore_lang_builtin.c, from lang/<code>.lang by tools/i18n/embed.py):
 * the set-up assistant offers them at the very first start. A pack on the
 * card wins when it is as recent as the firmware's texts or newer. Plain C. */
#include "meshcore_http.h"
#include "meshcore_i18n.h"
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

#define MESHCORE_LANG_FILE_MAX (256U * 1024U) /* largest pack read or downloaded */
#define MESHCORE_LANG_MAX 8U                  /* languages listed in Options */
#define MESHCORE_LANG_HOST "raw.githubusercontent.com"
#define MESHCORE_LANG_BRANCH "refs/heads/dev/core5"

typedef struct {
    char code[MESHCORE_I18N_CODE_SIZE];
    char name[MESHCORE_I18N_NAME_SIZE];
    bool on_card;      /* core5/lang/<code>.lang is there and readable */
    bool downloadable; /* a pack of the CORE5 repository */
    bool built_in;     /* 0.9.26: usable with no pack on the card */
    /* 1.0.9: the pack this language would use is made for the texts of this
     * CORE5 (built in, or a stored pack not older): nothing to update. */
    bool current;
} meshcore_lang_entry_t;

/* "en", "fr", "pt-br": 2 to 8 of a-z, 0-9, '-'. */
bool meshcore_lang_code_valid(const char *code);
/* <root>/core5/lang/<code>.lang; false if it does not fit or the code is bad. */
bool meshcore_lang_path(const char *root, const char *code, char *out, size_t size);
/* Uses the language code at start: English for "en" (or no card, no pack,
 * an unreadable pack); else loads the pack. True when the language asked
 * for is the one in use. stats may be NULL. */
bool meshcore_lang_apply(const char *root, const char *code, meshcore_i18n_stats_t *stats);
/* English first, then the packs of the card, then the packs of the
 * repository that are not on the card (built in, or to get). Returns the
 * count. */
size_t meshcore_lang_list(const char *root, meshcore_lang_entry_t *out, size_t max);

/* 1.0.9: whether a language would use a pack made for this CORE5's texts:
 * a built-in one, or a stored <root>/core5/lang/<code>.lang not older. */
bool meshcore_lang_current(const char *root, const char *code);
/* Tests only: every pack counts as older than this CORE5, so the UPDATE
 * buttons can be pressed. */
void meshcore_lang_test_outdated(bool on);
bool meshcore_lang_test_outdated_on(void);

/* 0.9.26: the packs inside the firmware. meshcore_lang_builtin() returns a
 * copy of the whole pack (malloc, NUL-terminated; free it), NULL when there
 * is none for that code or no memory. */
bool meshcore_lang_builtin_has(const char *code);
char *meshcore_lang_builtin(const char *code, size_t *size);
/* Which pack meshcore_lang_apply() took: the card's or the built-in one. */
bool meshcore_lang_from_builtin(void);

typedef enum {
    MESHCORE_LANG_IDLE = 0,
    MESHCORE_LANG_RUNNING,
    MESHCORE_LANG_DONE,      /* written to the card */
    MESHCORE_LANG_NO_CARD,   /* no microSD, or not writable */
    MESHCORE_LANG_NOT_FOUND, /* 404 */
    MESHCORE_LANG_BAD_PACK,  /* not a pack, another language, nothing usable */
    MESHCORE_LANG_FAILED,    /* network, TLS, server */
} meshcore_lang_state_t;

typedef struct {
    meshcore_lang_state_t state;
    char code[MESHCORE_I18N_CODE_SIZE];
    unsigned int taken, refused; /* DONE: translations of the pack */
    int http_status;
} meshcore_lang_result_t;

typedef struct {
    meshcore_http_transport_t transport;
    char repository[64];
    char root[256];
    char code[MESHCORE_I18N_CODE_SIZE];
    pthread_mutex_t lock;
    pthread_t thread;
    bool ready, started, running;
    bool font; /* 1.0.9: the Chinese characters file, not a pack */
    meshcore_lang_result_t result;
} meshcore_lang_download_t;

/* 1.0.9: the code of meshcore_lang_result_t for the Chinese characters. */
#define MESHCORE_LANG_FONT_CODE "zh-font"

bool meshcore_lang_download_init(meshcore_lang_download_t *d, const meshcore_http_transport_t *transport,
                                 const char *repository);
/* Starts downloading <code> to <root>/core5/lang; false while one runs. */
bool meshcore_lang_download_start(meshcore_lang_download_t *d, const char *root, const char *code);
/* 1.0.9: starts downloading fonts/zh-common.font to <root>/core5/fonts
 * (meshcore_cjk_file.h); DONE gives in taken the characters of the file. */
bool meshcore_lang_download_font_start(meshcore_lang_download_t *d, const char *root);
meshcore_lang_result_t meshcore_lang_download_result(meshcore_lang_download_t *d);
void meshcore_lang_download_deinit(meshcore_lang_download_t *d);
#endif
