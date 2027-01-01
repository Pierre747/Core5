#include "meshcore_i18n.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t hash;
    const char *english, *text;
} entry_t;

static struct {
    char *arena;       /* unescaped strings of the pack */
    entry_t *table;    /* open addressing, size a power of two */
    size_t size;
    char code[MESHCORE_I18N_CODE_SIZE], name[MESHCORE_I18N_NAME_SIZE], date[64];
    char version[MESHCORE_I18N_VERSION_SIZE]; /* CORE5 version the pack was made for (0.9.16), "" none */
    char decimal;
    bool no_plural_s; /* 1.0.7, "@plural none": no English plural "s" (Chinese) */
} lang = {.code = "en", .name = "English", .date = "{weekday} {mm}/{dd}/{year}", .decimal = '.'};

static uint32_t fnv(const char *s)
{
    uint32_t h = 2166136261U;
    for (; *s != '\0'; ++s)
        h = (h ^ (uint8_t)*s) * 16777619U;
    return h;
}

const char *meshcore_i18n_text(const char *english)
{
    /* No cache by address: a caller may pass a buffer whose text changes. */
    if (english == NULL || lang.table == NULL)
        return english;
    uint32_t h = fnv(english);
    for (size_t i = h & (lang.size - 1U);; i = (i + 1U) & (lang.size - 1U)) {
        const entry_t *e = &lang.table[i];
        if (e->english == NULL)
            return english;
        if (e->hash == h && strcmp(e->english, english) == 0)
            return e->text;
    }
}

void meshcore_i18n_reset(void)
{
    free(lang.arena);
    free(lang.table);
    memset(&lang, 0, sizeof(lang));
    snprintf(lang.code, sizeof(lang.code), "en");
    snprintf(lang.name, sizeof(lang.name), "English");
    snprintf(lang.date, sizeof(lang.date), "{weekday} {mm}/{dd}/{year}");
    lang.decimal = '.';
}

const char *meshcore_i18n_code(void) { return lang.code; }
const char *meshcore_i18n_name(void) { return lang.name; }
char meshcore_i18n_decimal(void) { return lang.decimal; }
const char *meshcore_i18n_plural_s(bool many) { return many && !lang.no_plural_s ? "s" : ""; }
const char *meshcore_i18n_version(void) { return lang.version; }

int meshcore_i18n_version_compare(const char *a, const char *b)
{
    unsigned long x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
    int na = a != NULL ? sscanf(a, "%lu.%lu.%lu", &x[0], &x[1], &x[2]) : 0;
    int nb = b != NULL ? sscanf(b, "%lu.%lu.%lu", &y[0], &y[1], &y[2]) : 0;
    if (na <= 0 || nb <= 0)
        return (na > 0) - (nb > 0);
    for (int i = 0; i < 3; ++i)
        if (x[i] != y[i])
            return x[i] < y[i] ? -1 : 1;
    return 0;
}

/* ---- Checks ------------------------------------------------------------------------- */

static bool utf8_valid(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p != 0) {
        unsigned int n = *p < 0x80 ? 0 : (*p >> 5) == 6 ? 1 : (*p >> 4) == 14 ? 2 : (*p >> 3) == 30 ? 3 : 4;
        if (n == 4 || (n == 1 && *p < 0xC2))
            return false;
        uint32_t c = n == 0 ? *p : *p & (0x3FU >> n);
        for (unsigned int i = 1; i <= n; ++i) {
            if ((p[i] & 0xC0) != 0x80)
                return false;
            c = (c << 6) | (p[i] & 0x3FU);
        }
        if ((n == 2 && c < 0x800) || (n == 3 && (c < 0x10000 || c > 0x10FFFF)) || (c >= 0xD800 && c <= 0xDFFF))
            return false;
        p += n + 1;
    }
    return true;
}

/* Next conversion of a printf format from *s ("%%" skipped): its text in
 * spec, false at the end. A conversion that cannot be parsed, or %n,
 * makes the whole format unusable (*bad). */
static bool next_spec(const char **s, char spec[24], bool *bad)
{
    const char *p = *s;
    while ((p = strchr(p, '%')) != NULL) {
        if (p[1] == '%') {
            p += 2;
            continue;
        }
        const char *q = p + 1;
        while (*q != '\0' && strchr("-+ #0'", *q) != NULL)
            ++q;
        while (*q == '*' || (*q >= '0' && *q <= '9'))
            ++q;
        if (*q == '.') {
            ++q;
            while (*q == '*' || (*q >= '0' && *q <= '9'))
                ++q;
        }
        while (*q != '\0' && strchr("hlLqjzt", *q) != NULL)
            ++q;
        if (*q == '\0' || strchr("diouxXeEfFgGaAcsp", *q) == NULL || (size_t)(q + 1 - p) >= 24) {
            *bad = true;
            return false;
        }
        memcpy(spec, p, (size_t)(q + 1 - p));
        spec[q + 1 - p] = '\0';
        *s = q + 1;
        return true;
    }
    *s = p == NULL ? "" : p;
    return false;
}

bool meshcore_i18n_same_format(const char *a, const char *b)
{
    if (a == NULL || b == NULL)
        return false;
    bool bad = false;
    char sa[24], sb[24];
    for (;;) {
        bool ga = next_spec(&a, sa, &bad), gb = next_spec(&b, sb, &bad);
        if (bad || ga != gb)
            return false;
        if (!ga)
            return true;
        if (strcmp(sa, sb) != 0)
            return false;
    }
}

/* ---- Parsing ------------------------------------------------------------------------ */

/* A quoted string after the keyword at p: unescaped into *out (moved on);
 * false if it is not a single well-formed quoted string. */
static bool quoted(const char *p, const char *end, char **out, size_t *length)
{
    while (p < end && (*p == ' ' || *p == '\t'))
        ++p;
    if (p >= end || *p != '"')
        return false;
    ++p;
    char *w = *out;
    size_t n = 0;
    for (;; ++p) {
        if (p >= end)
            return false;
        char c = *p;
        if (c == '"')
            break;
        if (c == '\\') {
            if (++p >= end)
                return false;
            switch (*p) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case '"': c = '"'; break;
            case '\\': c = '\\'; break;
            default: return false;
            }
        }
        if (c == '\0' || ++n > MESHCORE_I18N_MAX_TEXT)
            return false;
        *w++ = c;
    }
    for (++p; p < end; ++p) /* nothing but spaces after it */
        if (*p != ' ' && *p != '\t' && *p != '\r')
            return false;
    *w++ = '\0';
    *length = n;
    *out = w;
    return true;
}

static bool header(const char *line, const char *end, const char *key, char *out, size_t size)
{
    size_t k = strlen(key);
    if ((size_t)(end - line) <= k || strncmp(line, key, k) != 0 || (line[k] != ' ' && line[k] != '\t'))
        return false;
    const char *v = line + k;
    while (v < end && (*v == ' ' || *v == '\t'))
        ++v;
    const char *e = end;
    while (e > v && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'))
        --e;
    size_t n = (size_t)(e - v);
    if (n == 0 || n >= size)
        return false;
    memcpy(out, v, n);
    out[n] = '\0';
    return true;
}

static bool code_valid(const char *code)
{
    size_t n = strlen(code);
    if (n < 2 || n >= MESHCORE_I18N_CODE_SIZE)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (!((code[i] >= 'a' && code[i] <= 'z') || (code[i] >= '0' && code[i] <= '9') || code[i] == '-'))
            return false;
    return true;
}

/* src fits (header() bounded it): copied with its '\0'. */
static void copy(char *dst, size_t size, const char *src)
{
    size_t n = strlen(src);
    if (n >= size)
        n = size - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static bool version_valid(const char *v)
{
    if (v[0] == '\0')
        return false;
    for (; *v != '\0'; ++v)
        if (!((*v >= '0' && *v <= '9') || *v == '.'))
            return false;
    return true;
}

/* Header lines only: code, name, decimal, date, version, plural. */
static bool read_header(const char *text, size_t size, char code[MESHCORE_I18N_CODE_SIZE],
                        char name[MESHCORE_I18N_NAME_SIZE], char *decimal, char date[64],
                        char version[MESHCORE_I18N_VERSION_SIZE], bool *no_plural_s)
{
    code[0] = name[0] = '\0';
    if (version != NULL)
        version[0] = '\0';
    const char *p = text, *end = text + size;
    while (p < end) {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        const char *le = eol != NULL ? eol : end;
        char tmp[64];
        if (header(p, le, "@code", tmp, MESHCORE_I18N_CODE_SIZE))
            copy(code, MESHCORE_I18N_CODE_SIZE, tmp);
        else if (header(p, le, "@name", tmp, MESHCORE_I18N_NAME_SIZE) && utf8_valid(tmp))
            copy(name, MESHCORE_I18N_NAME_SIZE, tmp);
        else if (decimal != NULL && header(p, le, "@decimal", tmp, 2) && (tmp[0] == '.' || tmp[0] == ','))
            *decimal = tmp[0];
        else if (date != NULL && header(p, le, "@date", tmp, 64) && utf8_valid(tmp))
            copy(date, 64, tmp);
        else if (version != NULL && header(p, le, "@version", tmp, MESHCORE_I18N_VERSION_SIZE) && version_valid(tmp))
            copy(version, MESHCORE_I18N_VERSION_SIZE, tmp);
        else if (no_plural_s != NULL && header(p, le, "@plural", tmp, 8))
            *no_plural_s = strcmp(tmp, "none") == 0;
        p = eol != NULL ? eol + 1 : end;
    }
    if (!code_valid(code))
        return false;
    if (name[0] == '\0')
        copy(name, MESHCORE_I18N_NAME_SIZE, code);
    return true;
}

bool meshcore_i18n_peek(const char *text, size_t size, char code[MESHCORE_I18N_CODE_SIZE],
                        char name[MESHCORE_I18N_NAME_SIZE])
{
    if (text == NULL || code == NULL || name == NULL)
        return false;
    return read_header(text, size, code, name, NULL, NULL, NULL, NULL);
}

bool meshcore_i18n_peek_version(const char *text, size_t size, char version[MESHCORE_I18N_VERSION_SIZE])
{
    char code[MESHCORE_I18N_CODE_SIZE], name[MESHCORE_I18N_NAME_SIZE];
    if (version == NULL)
        return false;
    version[0] = '\0';
    return text != NULL && read_header(text, size, code, name, NULL, NULL, version, NULL);
}

/* Reads a pack; installs it when install is true, else only counts. */
static bool parse(const char *text, size_t size, meshcore_i18n_stats_t *stats, bool install)
{
    meshcore_i18n_stats_t st = {0, 0, 0};
    char code[MESHCORE_I18N_CODE_SIZE], name[MESHCORE_I18N_NAME_SIZE], date[64] = "{weekday} {dd}/{mm}/{year}";
    char decimal = '.', version[MESHCORE_I18N_VERSION_SIZE];
    bool no_plural_s = false;
    if (stats != NULL)
        *stats = st;
    if (text == NULL || !read_header(text, size, code, name, &decimal, date, version, &no_plural_s))
        return false;
    /* Upper bound of the pairs: one per "msgid" line. */
    size_t pairs = 0;
    for (const char *p = text; (p = memchr(p, 'm', (size_t)(text + size - p))) != NULL; ++p)
        if ((size_t)(text + size - p) > 5 && strncmp(p, "msgid", 5) == 0 && (p == text || p[-1] == '\n'))
            ++pairs;
    size_t table_size = 16;
    while (table_size < pairs * 2 + 2)
        table_size *= 2;
    char *arena = malloc(size + 1);
    entry_t *table = calloc(table_size, sizeof(entry_t));
    if (arena == NULL || table == NULL) {
        free(arena);
        free(table);
        return false;
    }
    char *w = arena;
    const char *id = NULL;
    unsigned int line_no = 0;
    const char *p = text, *end = text + size;
    while (p < end) {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        const char *le = eol != NULL ? eol : end;
        ++line_no;
        size_t length = 0;
        bool refused = false;
        if ((size_t)(le - p) > 5 && strncmp(p, "msgid", 5) == 0 && (p[5] == ' ' || p[5] == '\t')) {
            char *start = w;
            id = quoted(p + 5, le, &w, &length) && utf8_valid(start) && length > 0 ? start : NULL;
            if (id == NULL) {
                w = start;
                refused = true;
            }
        } else if ((size_t)(le - p) > 6 && strncmp(p, "msgstr", 6) == 0 && (p[6] == ' ' || p[6] == '\t')) {
            char *start = w;
            if (id != NULL && quoted(p + 6, le, &w, &length) && utf8_valid(start) && length > 0 &&
                meshcore_i18n_same_format(id, start)) {
                uint32_t h = fnv(id);
                size_t i = h & (table_size - 1U);
                while (table[i].english != NULL && strcmp(table[i].english, id) != 0)
                    i = (i + 1U) & (table_size - 1U);
                if (table[i].english == NULL)
                    ++st.taken;
                table[i] = (entry_t){h, id, start}; /* a later pair for the same text wins */
            } else {
                w = start;
                refused = true;
            }
            id = NULL;
        }
        if (refused) {
            ++st.refused;
            if (st.line == 0)
                st.line = line_no;
        }
        p = eol != NULL ? eol + 1 : end;
    }
    if (stats != NULL)
        *stats = st;
    if (!install) {
        free(arena);
        free(table);
        return true;
    }
    meshcore_i18n_reset();
    lang.arena = arena;
    lang.table = table;
    lang.size = table_size;
    snprintf(lang.code, sizeof(lang.code), "%s", code);
    snprintf(lang.name, sizeof(lang.name), "%s", name);
    snprintf(lang.date, sizeof(lang.date), "%s", date);
    snprintf(lang.version, sizeof(lang.version), "%s", version);
    lang.decimal = decimal;
    lang.no_plural_s = no_plural_s;
    return true;
}

bool meshcore_i18n_load(const char *text, size_t size, meshcore_i18n_stats_t *stats)
{
    return parse(text, size, stats, true);
}

bool meshcore_i18n_check(const char *text, size_t size, meshcore_i18n_stats_t *stats)
{
    return parse(text, size, stats, false);
}

/* ---- Dates ------------------------------------------------------------------------- */

static const char *const weekdays[] = {N_("SUNDAY"), N_("MONDAY"), N_("TUESDAY"), N_("WEDNESDAY"),
                                       N_("THURSDAY"), N_("FRIDAY"), N_("SATURDAY")};
static const char *const months[] = {N_("JANUARY"), N_("FEBRUARY"), N_("MARCH"),     N_("APRIL"),
                                     N_("MAY"),     N_("JUNE"),     N_("JULY"),      N_("AUGUST"),
                                     N_("SEPTEMBER"), N_("OCTOBER"), N_("NOVEMBER"), N_("DECEMBER")};

void meshcore_i18n_date_pattern(char *out, size_t size, const struct tm *tm, const char *pattern)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (tm == NULL || pattern == NULL)
        return;
    size_t used = 0;
    for (const char *f = pattern; *f != '\0' && used + 1 < size;) {
        char piece[48];
        size_t skip = 1;
        piece[0] = *f;
        piece[1] = '\0';
        if (*f == '{') {
            static const char *const tokens[] = {"{weekday}", "{month}", "{day}", "{dd}", "{mm}", "{year}"};
            for (unsigned int t = 0; t < 6; ++t) {
                size_t n = strlen(tokens[t]);
                if (strncmp(f, tokens[t], n) != 0)
                    continue;
                skip = n;
                switch (t) {
                case 0: snprintf(piece, sizeof(piece), "%s", _(weekdays[(unsigned int)tm->tm_wday % 7U])); break;
                case 1: snprintf(piece, sizeof(piece), "%s", _(months[(unsigned int)tm->tm_mon % 12U])); break;
                case 2: snprintf(piece, sizeof(piece), "%d", tm->tm_mday % 100); break;
                case 3: snprintf(piece, sizeof(piece), "%02d", tm->tm_mday % 100); break;
                case 4: snprintf(piece, sizeof(piece), "%02d", (tm->tm_mon % 12) + 1); break;
                default: snprintf(piece, sizeof(piece), "%04d", (tm->tm_year + 1900) % 10000); break;
                }
                break;
            }
        }
        f += skip;
        size_t n = strlen(piece);
        if (used + n >= size)
            break;
        memcpy(out + used, piece, n);
        used += n;
        out[used] = '\0';
    }
}

void meshcore_i18n_date(char *out, size_t size, const struct tm *tm) { meshcore_i18n_date_pattern(out, size, tm, lang.date); }
