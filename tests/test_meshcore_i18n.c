/* Language packs (0.9.9): English by default, a pack replaces it, bad
 * lines are refused one by one, printf formats can never change. */
#include "app/meshcore_i18n.h"
#include "app/meshcore_lang.h"
#include "app/meshcore_storage.h"
#include "app/meshcore_version.h"
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x);                                 \
            ++failures;                                                                                           \
        }                                                                                                         \
    } while (0)

static bool load(const char *text, meshcore_i18n_stats_t *st) { return meshcore_i18n_load(text, strlen(text), st); }

static char *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    static char text[MESHCORE_LANG_FILE_MAX + 1];
    *size = fread(text, 1, MESHCORE_LANG_FILE_MAX, f);
    fclose(f);
    text[*size] = '\0';
    return text;
}

/* The packs of the repository: every line usable, the dates right. */
static void test_packs(void)
{
    static const struct {
        const char *code, *name, *off, *date, *day;
        char decimal;
        const char *plural; /* 1.0.7: the English plural "s" after a count */
    } packs[] = {{"fr", "Français", "coupé", "SAMEDI 12 DÉCEMBRE", "12/12/2026", ',', "s"},
                 {"es", "Español", "desactivado", "SÁBADO 12 DE DICIEMBRE", "12/12/2026", ',', "s"},
                 {"de", "Deutsch", "aus", "SAMSTAG, 12. DEZEMBER", "12.12.2026", ',', "s"},
                 {"zh", "中文", "关", "十二月12日 星期六", "2026年12月12日 星期六", '.', ""}}; /* de, zh: 1.0.7 */
    for (unsigned int i = 0; i < sizeof(packs) / sizeof(packs[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/lang/%s.lang", MESHCORE_SOURCE_DIR, packs[i].code);
        size_t size = 0;
        const char *text = read_all(path, &size);
        meshcore_i18n_stats_t st;
        CHECK(text != NULL && size > 0 && size < MESHCORE_LANG_FILE_MAX);
        CHECK(text != NULL && meshcore_i18n_check(text, size, &st) && st.refused == 0 && st.taken > 900);
        CHECK(strcmp(meshcore_i18n_code(), "en") == 0); /* checking does not switch */
        CHECK(text != NULL && meshcore_i18n_load(text, size, &st) && st.refused == 0);
        CHECK(strcmp(meshcore_i18n_code(), packs[i].code) == 0 && strcmp(meshcore_i18n_name(), packs[i].name) == 0);
        CHECK(meshcore_i18n_decimal() == packs[i].decimal && strcmp(_("off"), packs[i].off) == 0);
        CHECK(strcmp(meshcore_i18n_plural_s(true), packs[i].plural) == 0 && strcmp(meshcore_i18n_plural_s(false), "") == 0);
        struct tm tm = {.tm_year = 126, .tm_mon = 11, .tm_mday = 12, .tm_wday = 6};
        char date[64];
        meshcore_i18n_date_pattern(date, sizeof(date), &tm, _("{weekday}, {month} {day}"));
        CHECK(strcmp(date, packs[i].date) == 0);
        meshcore_i18n_date(date, sizeof(date), &tm);
        CHECK(strstr(date, packs[i].day) != NULL);
        meshcore_i18n_reset();
    }
}

/* meshcore_lang: the pack of the card at start, the list of Options. */
static void test_lang(void)
{
    char root[] = "/tmp/meshcore-lang-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    meshcore_i18n_stats_t st;
    CHECK(meshcore_lang_code_valid("fr") && meshcore_lang_code_valid("pt-br") && !meshcore_lang_code_valid("F") &&
          !meshcore_lang_code_valid("../x") && !meshcore_lang_code_valid("abcdefghi") && !meshcore_lang_code_valid(NULL));
    char path[512];
    CHECK(!meshcore_lang_path(root, "../../etc", path, sizeof(path)) && !meshcore_lang_path("", "fr", path, sizeof(path)));
    CHECK(meshcore_lang_apply(root, "en", &st) && strcmp(meshcore_i18n_code(), "en") == 0);
    /* No pack on the card: the built-in pack (0.9.26), even with no card;
     * a language with neither stays English. */
    CHECK(meshcore_lang_apply(root, "fr", &st) && meshcore_lang_from_builtin() && strcmp(meshcore_i18n_code(), "fr") == 0);
    CHECK(st.refused == 0 && st.taken > 900 && strcmp(_("Language"), "Langue") == 0);
    CHECK(strcmp(meshcore_i18n_version(), MESHCORE_CORE5_TEXTS_VERSION) == 0);
    CHECK(meshcore_lang_apply(NULL, "es", &st) && meshcore_lang_from_builtin() && strcmp(_("off"), "desactivado") == 0);
    CHECK(!meshcore_lang_apply(root, "pt-br", &st) && !meshcore_lang_from_builtin() && strcmp(meshcore_i18n_code(), "en") == 0);
    CHECK(!meshcore_lang_apply(root, NULL, &st));
    /* Listed: English, then the repository's packs, built in. */
    meshcore_lang_entry_t list[MESHCORE_LANG_MAX];
    size_t n = meshcore_lang_list(root, list, MESHCORE_LANG_MAX);
    CHECK(n == 5 && strcmp(list[0].code, "en") == 0 && list[0].on_card && !list[0].downloadable); /* + de, zh, 1.0.7 */
    CHECK(strcmp(list[1].code, "fr") == 0 && !list[1].on_card && list[1].downloadable && list[1].built_in);
    CHECK(strcmp(list[2].code, "es") == 0 && strcmp(list[2].name, "Español") == 0 && !list[2].on_card && list[2].built_in);
    CHECK(strcmp(list[3].code, "de") == 0 && strcmp(list[3].name, "Deutsch") == 0 && !list[3].on_card && list[3].built_in);
    CHECK(strcmp(list[4].code, "zh") == 0 && strcmp(list[4].name, "中文") == 0 && !list[4].on_card && list[4].built_in);
    /* 1.0.9: built-in packs are this CORE5's: nothing to update. */
    CHECK(list[0].current && list[1].current && list[2].current && list[3].current && list[4].current);
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/core5/lang", root);
    CHECK(meshcore_storage_make_dirs(dir));
    /* A file named fr that says it is another language: refused. */
    const char liar[] = "@code it\n@name Italiano\nmsgid \"Off\"\nmsgstr \"Spento\"\n";
    CHECK(meshcore_lang_path(root, "fr", path, sizeof(path)) && meshcore_storage_write_atomic(path, liar, strlen(liar)));
    CHECK(meshcore_lang_apply(root, "fr", &st) && meshcore_lang_from_builtin() && strcmp(_("Language"), "Langue") == 0);
    n = meshcore_lang_list(root, list, MESHCORE_LANG_MAX);
    CHECK(n == 5 && !list[1].on_card && !list[2].on_card && !list[3].on_card && !list[4].on_card); /* not listed as French */
    /* A pack older than the firmware's texts: the built-in one wins. */
    const char old[] = "@code fr\n@name Français\n@version 0.9.9\nmsgid \"Off\"\nmsgstr \"Arrêt\"\n";
    CHECK(meshcore_storage_write_atomic(path, old, strlen(old)));
    CHECK(meshcore_lang_apply(root, "fr", &st) && meshcore_lang_from_builtin() && strcmp(_("Off"), "Off") == 0);
    /* A newer one (from UPDATE), and one not from the repository. */
    const char fr[] = "# test\n@code fr\n@name Français\n@decimal ,\n@version 99.0.0\nmsgid \"Off\"\nmsgstr \"Arrêt\"\n";
    CHECK(meshcore_storage_write_atomic(path, fr, strlen(fr)));
    const char br[] = "@code pt-br\n@name Português\nmsgid \"Off\"\nmsgstr \"Desligado\"\n";
    CHECK(meshcore_lang_path(root, "pt-br", path, sizeof(path)) && meshcore_storage_write_atomic(path, br, strlen(br)));
    CHECK(meshcore_lang_apply(root, "fr", &st) && !meshcore_lang_from_builtin() && st.taken == 1 && strcmp(_("Off"), "Arrêt") == 0);
    n = meshcore_lang_list(root, list, MESHCORE_LANG_MAX);
    CHECK(n == 6 && strcmp(list[0].code, "en") == 0 && strcmp(list[3].code, "es") == 0 && !list[3].on_card &&
          strcmp(list[4].code, "de") == 0 && !list[4].on_card && strcmp(list[5].code, "zh") == 0);
    bool fr_seen = false, br_seen = false;
    for (size_t i = 1; i < 3; ++i) {
        fr_seen |= strcmp(list[i].code, "fr") == 0 && list[i].on_card && list[i].downloadable;
        br_seen |= strcmp(list[i].code, "pt-br") == 0 && list[i].on_card && !list[i].downloadable &&
                   strcmp(list[i].name, "Português") == 0;
    }
    CHECK(fr_seen && br_seen);
    /* A pack with no @version is older than anything; with this CORE5's
     * texts version it is up to date (1.0.9). */
    for (size_t i = 0; i < n; ++i)
        if (strcmp(list[i].code, "pt-br") == 0)
            CHECK(!list[i].current);
    const char br_new[] = "@code pt-br\n@name Português\n@version " MESHCORE_CORE5_TEXTS_VERSION "\nmsgid \"Off\"\nmsgstr \"Desligado\"\n";
    CHECK(meshcore_storage_write_atomic(path, br_new, strlen(br_new)));
    n = meshcore_lang_list(root, list, MESHCORE_LANG_MAX);
    for (size_t i = 0; i < n; ++i)
        if (strcmp(list[i].code, "pt-br") == 0 || strcmp(list[i].code, "fr") == 0)
            CHECK(list[i].current);
    char version[MESHCORE_I18N_VERSION_SIZE];
    CHECK(meshcore_i18n_peek_version(fr, strlen(fr), version) && strcmp(version, "99.0.0") == 0);
    CHECK(meshcore_i18n_peek_version(liar, strlen(liar), version) && version[0] == '\0');
    CHECK(!meshcore_i18n_peek_version("msgid \"x\"\n", 10, version) && !meshcore_i18n_peek_version(NULL, 0, version));
    CHECK(meshcore_lang_list(root, list, 1) == 1 && meshcore_lang_list(root, NULL, 4) == 0);
    /* Back to English. */
    CHECK(meshcore_lang_apply(root, "en", &st) && !meshcore_lang_from_builtin() && strcmp(_("Off"), "Off") == 0);
    /* The built-in packs are the repository's, byte for byte. */
    for (unsigned int i = 0; i < 4; ++i) {
        static const char *const codes[] = {"fr", "es", "de", "zh"};
        const char *code = codes[i];
        snprintf(path, sizeof(path), "%s/lang/%s.lang", MESHCORE_SOURCE_DIR, code);
        size_t file_size = 0, built_size = 0;
        const char *file = read_all(path, &file_size); /* its static buffer */
        char *built = meshcore_lang_builtin(code, &built_size);
        CHECK(file != NULL && built != NULL && file_size == built_size && memcmp(file, built, file_size) == 0);
        free(built);
    }
    CHECK(meshcore_lang_builtin_has("de") && !meshcore_lang_builtin_has("it") && !meshcore_lang_builtin_has(NULL) &&
          meshcore_lang_builtin("it", &(size_t){0}) == NULL);
    CHECK(meshcore_storage_remove_tree(root));
}

int main(void)
{
    char out[96];
    meshcore_i18n_stats_t st;
    /* English: the text itself, US date order. */
    CHECK(strcmp(_("Off"), "Off") == 0 && strcmp(meshcore_i18n_code(), "en") == 0);
    CHECK(strcmp(meshcore_i18n_name(), "English") == 0 && meshcore_i18n_decimal() == '.');
    struct tm tm = {.tm_year = 126, .tm_mon = 11, .tm_mday = 12, .tm_wday = 6};
    meshcore_i18n_date(out, sizeof(out), &tm);
    CHECK(strcmp(out, "SATURDAY 12/12/2026") == 0);
    tm.tm_mon = 0;
    tm.tm_mday = 5;
    meshcore_i18n_date(out, sizeof(out), &tm);
    CHECK(strcmp(out, "SATURDAY 01/05/2026") == 0);
    meshcore_i18n_date_pattern(out, sizeof(out), &tm, "{weekday}, {month} {day} {year} {x}");
    CHECK(strcmp(out, "SATURDAY, JANUARY 5 2026 {x}") == 0);

    /* Formats. */
    CHECK(meshcore_i18n_same_format("%u nodes", "%u nœuds"));
    CHECK(meshcore_i18n_same_format("%s, %d %%", "%s : %d %%"));
    CHECK(meshcore_i18n_same_format("no format", "aucun"));
    CHECK(!meshcore_i18n_same_format("%u nodes", "%s nœuds"));
    CHECK(!meshcore_i18n_same_format("%u nodes", "nœuds"));
    CHECK(!meshcore_i18n_same_format("%s at %u", "%u à %s"));
    CHECK(!meshcore_i18n_same_format("%u", "%u %s"));
    CHECK(!meshcore_i18n_same_format("%n", "%n"));
    CHECK(!meshcore_i18n_same_format("%u", "%lu"));
    CHECK(!meshcore_i18n_same_format("%5", "%5"));

    /* A pack. */
    const char *fr =
        "# test\n"
        "@code fr\n"
        "@name Français\n"
        "@decimal ,\n"
        "@date {weekday} {dd}/{mm}/{year}\n"
        "msgid \"Off\"\n"
        "msgstr \"Coupé\"\n"
        "\n"
        "msgid \"%u nodes\"\n"
        "msgstr \"%u nœuds\"\n"
        "msgid \"Quote \\\"x\\\"\\nnext\"\n"
        "msgstr \"Citation « x »\\nsuite\"\n"
        "msgid \"%s at %u\"\n"
        "msgstr \"%u à %s\"\n"                /* refused: order */
        "msgid \"Bad\"\n"
        "msgstr \"\xC3\x28\"\n"               /* refused: not UTF-8 */
        "msgid \"Open\n"                      /* refused: no closing quote */
        "msgstr \"Ouvrir\"\n"                 /* refused: no msgid before */
        "msgid \"Escape\"\n"
        "msgstr \"\\q\"\n"                     /* refused: unknown escape */
        "msgid \"SATURDAY\"\n"
        "msgstr \"SAMEDI\"\n"
        "msgid \"Off\"\n"
        "msgstr \"Arrêt\"\n"                  /* a later pair wins */
        "msgid \"Trail\"\n"
        "msgstr \"Fin\" extra\n";             /* refused */
    CHECK(load(fr, &st));
    CHECK(st.taken == 4 && st.refused == 6 && st.line == 14);
    CHECK(strcmp(meshcore_i18n_code(), "fr") == 0 && strcmp(meshcore_i18n_name(), "Français") == 0);
    CHECK(meshcore_i18n_decimal() == ',');
    CHECK(strcmp(_("Off"), "Arrêt") == 0 && strcmp(_("%u nodes"), "%u nœuds") == 0);
    CHECK(strcmp(_("Quote \"x\"\nnext"), "Citation « x »\nsuite") == 0);
    CHECK(strcmp(_("%s at %u"), "%s at %u") == 0 && strcmp(_("Bad"), "Bad") == 0 && strcmp(_("Open"), "Open") == 0);
    CHECK(strcmp(_("Unknown"), "Unknown") == 0);
    char buf[32];
    snprintf(buf, sizeof(buf), "Off"); /* a buffer, not a literal: still found */
    CHECK(strcmp(_(buf), "Arrêt") == 0);
    snprintf(buf, sizeof(buf), "Unknown"); /* same address, other text */
    CHECK(strcmp(_(buf), "Unknown") == 0);
    tm.tm_mon = 11;
    tm.tm_mday = 12;
    meshcore_i18n_date(out, sizeof(out), &tm);
    CHECK(strcmp(out, "SAMEDI 12/12/2026") == 0);
    meshcore_i18n_date(out, 8, &tm); /* cut, never past the end */
    CHECK(strlen(out) < 8);
    char code[MESHCORE_I18N_CODE_SIZE], name[MESHCORE_I18N_NAME_SIZE];
    CHECK(meshcore_i18n_peek(fr, strlen(fr), code, name) && strcmp(code, "fr") == 0 && strcmp(name, "Français") == 0);

    /* No code, a bad code: refused, the language in force stays. */
    CHECK(!load("msgid \"Off\"\nmsgstr \"Apagado\"\n", &st));
    CHECK(!load("@code ES\nmsgid \"Off\"\nmsgstr \"Apagado\"\n", &st));
    CHECK(!load("@code ../x\n", &st) && !meshcore_i18n_peek("@code\n", 6, code, name));
    CHECK(strcmp(meshcore_i18n_code(), "fr") == 0 && strcmp(_("Off"), "Arrêt") == 0);
    /* Another pack replaces it; a pack without @name shows its code. */
    CHECK(load("@code es\nmsgid \"Off\"\nmsgstr \"Apagado\"\n", &st) && st.taken == 1);
    CHECK(strcmp(_("Off"), "Apagado") == 0 && strcmp(_("%u nodes"), "%u nodes") == 0);
    CHECK(strcmp(meshcore_i18n_name(), "es") == 0 && meshcore_i18n_decimal() == '.');
    /* 0.9.16: the CORE5 version a pack was made for; none, or a bad one: "". */
    CHECK(strcmp(meshcore_i18n_version(), "") == 0);
    CHECK(load("@code es\n@version 0.9.10\nmsgid \"Off\"\nmsgstr \"Apagado\"\n", &st) &&
          strcmp(meshcore_i18n_version(), "0.9.10") == 0);
    CHECK(meshcore_i18n_version_compare(meshcore_i18n_version(), "0.9.16") < 0);
    CHECK(load("@code es\n@version 0.9;rm\nmsgid \"Off\"\nmsgstr \"Apagado\"\n", &st) &&
          strcmp(meshcore_i18n_version(), "") == 0);
    CHECK(meshcore_i18n_version_compare("0.9.9", "0.9.16") < 0 && meshcore_i18n_version_compare("0.10.0", "0.9.16") > 0);
    CHECK(meshcore_i18n_version_compare("0.9.16", "0.9.16") == 0 && meshcore_i18n_version_compare("", "0.9.1") < 0);
    CHECK(meshcore_i18n_version_compare(NULL, NULL) == 0 && meshcore_i18n_version_compare("1.0", "0.9.16") > 0);
    meshcore_i18n_reset();
    CHECK(strcmp(meshcore_i18n_version(), "") == 0);
    CHECK(load("@code es\nmsgid \"Off\"\nmsgstr \"Apagado\"\n", &st));
    /* A text past the limit is refused. */
    static char big[MESHCORE_I18N_MAX_TEXT * 2 + 64];
    int n = snprintf(big, sizeof(big), "@code xx\nmsgid \"Long\"\nmsgstr \"");
    memset(big + n, 'a', MESHCORE_I18N_MAX_TEXT + 1);
    strcpy(big + n + MESHCORE_I18N_MAX_TEXT + 1, "\"\n");
    CHECK(load(big, &st) && st.taken == 0 && st.refused == 1 && strcmp(_("Long"), "Long") == 0);
    /* Not '\0'-terminated input: only size bytes are read. */
    const char cut[] = "@code yy\nmsgid \"Off\"\nmsgstr \"Hors\"XXXX";
    CHECK(load(cut, &st) || true);
    CHECK(meshcore_i18n_load(cut, sizeof(cut) - 5, &st) && st.taken == 1 && strcmp(_("Off"), "Hors") == 0);
    meshcore_i18n_reset();
    CHECK(strcmp(_("Off"), "Off") == 0 && strcmp(meshcore_i18n_code(), "en") == 0);
    CHECK(_(NULL) == NULL && !meshcore_i18n_load(NULL, 0, NULL));
    test_packs();
    test_lang();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    puts("i18n: English, packs, refused lines, formats, dates, the fr and es packs, packs of the card passed");
    return EXIT_SUCCESS;
}
