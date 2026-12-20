#define _POSIX_C_SOURCE 200809L
#include "meshcore_logbook.h"
#include "meshcore_attr.h"
#include "meshcore_storage.h"
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char lines[MESHCORE_LOGBOOK_LINES][MESHCORE_LOGBOOK_LINE_SIZE] MESHCORE_PSRAM_BSS; /* 48 KB */
static size_t first, count;
static uint32_t (*clock_hook)(void);

static bool starts_ci(const char *s, const char *word)
{
    for (; *word != '\0'; ++s, ++word) {
        char c = *s >= 'A' && *s <= 'Z' ? (char)(*s - 'A' + 'a') : *s;
        if (c != *word)
            return false;
    }
    return true;
}

void meshcore_logbook_clean(const char *text, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    static const char *const secrets[] = {"key=", "apikey=", "password=", "psk=", "secret=", "token="};
    size_t n = 0;
    bool word_start = true;
    while (text != NULL && *text != '\0' && n + 4 < size) {
        size_t hit = 0;
        for (size_t i = 0; word_start && i < sizeof(secrets) / sizeof(secrets[0]); ++i)
            if (starts_ci(text, secrets[i]))
                hit = strlen(secrets[i]);
        if (hit > 0) { /* the name stays, the value goes */
            memcpy(out + n, text, hit);
            n += hit;
            text += hit;
            while (*text != '\0' && *text != '&' && *text != ' ' && *text != '\n' && *text != ',' && *text != ';')
                ++text;
            memcpy(out + n, "\xE2\x80\xA6", 3); /* … */
            n += 3;
            word_start = false;
            continue;
        }
        unsigned char c = (unsigned char)*text++;
        out[n++] = c < 0x20 || c == 0x7F ? ' ' : (char)c;
        word_start = !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_');
    }
    /* Never end inside a UTF-8 character. */
    while (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0x80)
        --n;
    if (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0xC0)
        --n;
    out[n] = '\0';
}

void meshcore_logbook_set_clock(uint32_t (*uptime_ms)(void)) { clock_hook = uptime_ms; }

void meshcore_logbook_add(const char *area, const char *text)
{
    char raw[MESHCORE_LOGBOOK_LINE_SIZE + 64], clean[MESHCORE_LOGBOOK_LINE_SIZE];
    uint32_t ms = clock_hook != NULL ? clock_hook() : 0;
    snprintf(raw, sizeof(raw), "[%7lu.%03lu] %s: %s", (unsigned long)(ms / 1000U), (unsigned long)(ms % 1000U),
             area != NULL ? area : "-", text != NULL ? text : "");
    meshcore_logbook_clean(raw, clean, sizeof(clean));
    pthread_mutex_lock(&lock);
    size_t at = (first + count) % MESHCORE_LOGBOOK_LINES;
    if (count == MESHCORE_LOGBOOK_LINES)
        first = (first + 1) % MESHCORE_LOGBOOK_LINES;
    else
        ++count;
    memcpy(lines[at], clean, sizeof(clean));
    pthread_mutex_unlock(&lock);
}

size_t meshcore_logbook_count(void)
{
    pthread_mutex_lock(&lock);
    size_t n = count;
    pthread_mutex_unlock(&lock);
    return n;
}

bool meshcore_logbook_line(size_t index, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return false;
    pthread_mutex_lock(&lock);
    bool ok = index < count;
    if (ok)
        snprintf(out, size, "%s", lines[(first + index) % MESHCORE_LOGBOOK_LINES]);
    pthread_mutex_unlock(&lock);
    return ok;
}

void meshcore_logbook_clear(void)
{
    pthread_mutex_lock(&lock);
    memset(lines, 0, sizeof(lines));
    first = count = 0;
    pthread_mutex_unlock(&lock);
}

bool meshcore_logbook_write(const char *path, const char *header)
{
    if (path == NULL || path[0] == '\0')
        return false;
    size_t capacity = (size_t)MESHCORE_LOGBOOK_LINES * (MESHCORE_LOGBOOK_LINE_SIZE + 1) + 4096;
    char *text = malloc(capacity);
    if (text == NULL)
        return false;
    size_t n = 0;
    /* The header, cleaned line by line. */
    const char *h = header != NULL ? header : "";
    while (*h != '\0' && n + MESHCORE_LOGBOOK_LINE_SIZE + 2 < 4096) {
        const char *eol = strchr(h, '\n');
        size_t len = eol ? (size_t)(eol - h) : strlen(h);
        char line[MESHCORE_LOGBOOK_LINE_SIZE], clean[MESHCORE_LOGBOOK_LINE_SIZE];
        if (len >= sizeof(line))
            len = sizeof(line) - 1;
        memcpy(line, h, len);
        line[len] = '\0';
        meshcore_logbook_clean(line, clean, sizeof(clean));
        n += (size_t)snprintf(text + n, capacity - n, "%s\n", clean);
        h += eol ? (size_t)(eol - h) + 1 : strlen(h);
    }
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < count; ++i)
        n += (size_t)snprintf(text + n, capacity - n, "%s\n", lines[(first + i) % MESHCORE_LOGBOOK_LINES]);
    pthread_mutex_unlock(&lock);
    bool ok = meshcore_storage_write_atomic(path, text, n);
    free(text);
    return ok;
}

/* ---- Log file names (0.9.51) -------------------------------------------- */

/* The number of a core5-log-NNN.txt name, 0 for any other name. */
static unsigned int log_number(const char *name)
{
    unsigned int n = 0;
    char tail[8];
    if (strlen(name) != 17 || sscanf(name, "core5-log-%3u%7s", &n, tail) != 2 || strcmp(tail, ".txt") != 0)
        return 0;
    return n <= 999 ? n : 0;
}

static bool log_path(const char *dir, unsigned int n, char *out, size_t size)
{
    int w = snprintf(out, size, "%s/core5-log-%03u.txt", dir, n);
    return w > 0 && (size_t)w < size;
}

bool meshcore_logbook_next_path(const char *dir, unsigned int keep, char *out, size_t size)
{
    if (dir == NULL || out == NULL || size == 0)
        return false;
    static bool used[1000] MESHCORE_PSRAM_BSS; /* UI task only */
    memset(used, 0, sizeof(used));
    unsigned int highest = 0, count = 0;
    DIR *d = opendir(dir);
    if (d != NULL) { /* no folder yet: it is made on writing */
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            unsigned int n = log_number(e->d_name);
            if (n == 0 || used[n])
                continue;
            used[n] = true;
            ++count;
            if (n > highest)
                highest = n;
        }
        closedir(d);
    }
    if (keep == 0)
        return highest < 999 && log_path(dir, highest + 1, out, size);
    char path[512];
    unsigned int next = highest + 1;
    if (next > 999) { /* the numbers start again at 001: the old files all go */
        for (unsigned int n = 1; n <= 999; ++n)
            if (used[n] && log_path(dir, n, path, sizeof(path)) && remove(path) == 0) {
                used[n] = false;
                --count;
            }
        next = 1;
    }
    /* Oldest first, until keep - 1 remain (the new one makes keep). */
    for (unsigned int n = 1; n <= 999 && count + 1 > keep; ++n) {
        if (!used[n] || n == next)
            continue;
        if (log_path(dir, n, path, sizeof(path)) && remove(path) == 0) {
            used[n] = false;
            --count;
        }
    }
    return log_path(dir, next, out, size);
}
