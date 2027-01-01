#ifndef MESHCORE_I18N_H
#define MESHCORE_I18N_H
/* Languages of CORE5 (0.9.9). The interface is written in US English, in
 * the code; any other language is a pack, a text file kept on the microSD
 * (core5/lang/<code>.lang) and loaded at start, before the screens:
 *
 *   # comments
 *   @code fr                     language code (2 to 8 letters, digits, -)
 *   @name Français               shown in Options
 *   @decimal ,                   decimal separator ("." by default)
 *   @date {weekday} {dd}/{mm}/{year}   long date (meshcore_i18n_date)
 *   msgid "Off"                  the English text, as in the code
 *   msgstr "Coupé"               its translation
 *
 * Strings use C escapes (\n \t \" \\). A pack comes from the card or from
 * the Internet: it is checked line by line. A translation is refused (and
 * the English kept) when it is not valid UTF-8, too long, or when its
 * printf conversions differ from the English ones (same conversions, same
 * order): a pack can never make a printf read a wrong argument.
 *
 * meshcore_i18n_text() returns the translation of an English text, or the
 * text itself. The returned pointer stays valid until the next load or
 * reset. Not thread safe: load once at start (LVGL thread). Plain C. */
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

/* Marks a user-facing text: translated where it is used. */
#define _(english) meshcore_i18n_text(english)
/* Marks a text of a static table: translated where it is shown, with _(). */
#define N_(english) (english)

#define MESHCORE_I18N_MAX_TEXT 1024U /* longest msgid or msgstr, in bytes */
#define MESHCORE_I18N_CODE_SIZE 9U
#define MESHCORE_I18N_NAME_SIZE 32U

typedef struct {
    unsigned int taken;    /* translations in use */
    unsigned int refused;  /* lines or pairs set aside (bad format, bad UTF-8, too long) */
    unsigned int line;     /* first refused line, 0 none */
} meshcore_i18n_stats_t;

const char *meshcore_i18n_text(const char *english);
/* A pack from its text (copied). True when its header is valid (a code);
 * the previous language is replaced only then. stats may be NULL. */
bool meshcore_i18n_load(const char *text, size_t size, meshcore_i18n_stats_t *stats);
/* Same reading as meshcore_i18n_load, without using the pack: checks a
 * download before it goes to the card. */
bool meshcore_i18n_check(const char *text, size_t size, meshcore_i18n_stats_t *stats);
/* Back to English. */
void meshcore_i18n_reset(void);
/* "en" for English, else the pack's code and name ("English" for none). */
const char *meshcore_i18n_code(void);
const char *meshcore_i18n_name(void);
char meshcore_i18n_decimal(void);
/* 1.0.7: the English plural "s" after a count ("%u node%s"): "s" when many,
 * "" otherwise, and always "" for a pack with "@plural none" (Chinese). */
const char *meshcore_i18n_plural_s(bool many);
/* "@version 0.9.16" of the pack in use: the CORE5 version it was made for
 * (0.9.16); "" for English or a pack without one. */
#define MESHCORE_I18N_VERSION_SIZE 16U
const char *meshcore_i18n_version(void);
/* <0, 0, >0 as version a is older, the same, newer than b ("0.9.16");
 * a missing or unreadable version counts as the oldest. */
int meshcore_i18n_version_compare(const char *a, const char *b);
/* Long date of the language: "SATURDAY 12/12/2026" in English (US order:
 * month/day/year), the weekday and month names upper case. */
void meshcore_i18n_date(char *out, size_t size, const struct tm *tm);
/* A date from a pattern (itself translated, e.g. _("{weekday}, {month}
 * {day}")): {weekday} {month} (names, upper case), {day} (1..31), {dd}
 * (01..31), {mm} (01..12), {year}; anything else is copied. Braces, not
 * printf conversions: a language may put them in any order. */
void meshcore_i18n_date_pattern(char *out, size_t size, const struct tm *tm, const char *pattern);
/* Reads only the header of a pack (code and name) without loading it:
 * Options lists the packs of the card. */
bool meshcore_i18n_peek(const char *text, size_t size, char code[MESHCORE_I18N_CODE_SIZE],
                        char name[MESHCORE_I18N_NAME_SIZE]);
/* 1.0.9: the CORE5 version a pack was made for (its @version), "" without
 * one; false when the header is not a pack's. */
bool meshcore_i18n_peek_version(const char *text, size_t size, char version[MESHCORE_I18N_VERSION_SIZE]);
/* Whether two printf formats take the same conversions in the same order
 * (exposed for the tests). */
bool meshcore_i18n_same_format(const char *a, const char *b);

#endif
