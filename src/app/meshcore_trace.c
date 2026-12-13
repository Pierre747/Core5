#define _POSIX_C_SOURCE 200809L
#include "meshcore_trace.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int state = -1; /* -1: environment not read yet */
static void (*sink_cb)(const char *line);

bool meshcore_trace_enabled(void)
{
    int s = __atomic_load_n(&state, __ATOMIC_ACQUIRE);
    if (s < 0) {
        const char *v = getenv("MESHCORE_MAP_DEBUG");
        s = v != NULL && v[0] != '\0' && strcmp(v, "0") != 0 ? 1 : 0;
        __atomic_store_n(&state, s, __ATOMIC_RELEASE);
    }
    return s == 1;
}

void meshcore_trace_set(bool enabled) { __atomic_store_n(&state, enabled ? 1 : 0, __ATOMIC_RELEASE); }

void meshcore_trace_set_sink(void (*sink)(const char *line)) { __atomic_store_n(&sink_cb, sink, __ATOMIC_RELEASE); }

void meshcore_trace(const char *area, const char *format, ...)
{
    if (!meshcore_trace_enabled() || format == NULL)
        return;
    char message[320], line[400];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    snprintf(line, sizeof(line), "[map %6lld.%03ld] %-7s %s", (long long)t.tv_sec % 1000000, t.tv_nsec / 1000000L,
             area ? area : "", message);
    void (*sink)(const char *) = __atomic_load_n(&sink_cb, __ATOMIC_ACQUIRE);
    if (sink != NULL) {
        sink(line);
        return;
    }
    flockfile(stderr);
    fputs(line, stderr);
    fputc('\n', stderr);
    funlockfile(stderr);
}

static void (*notice_cb)(const char *area, const char *message);

void meshcore_notice_set_sink(void (*sink)(const char *area, const char *message))
{
    __atomic_store_n(&notice_cb, sink, __ATOMIC_RELEASE);
}

void meshcore_notice(const char *area, const char *format, ...)
{
    void (*sink)(const char *, const char *) = __atomic_load_n(&notice_cb, __ATOMIC_ACQUIRE);
    if (format == NULL || (sink == NULL && !meshcore_trace_enabled()))
        return;
    char message[320];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    if (sink != NULL)
        sink(area ? area : "", message);
    else
        meshcore_trace(area, "%s", message); /* traces on: with them */
}

void meshcore_trace_describe_image(const uint8_t *data, size_t size, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0)
        return;
    static const uint8_t png[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (data != NULL && size >= 33 && memcmp(data, png, 8) == 0 && memcmp(data + 12, "IHDR", 4) == 0) {
        unsigned long w = (unsigned long)data[16] << 24 | (unsigned long)data[17] << 16 | data[18] << 8 | data[19];
        unsigned long h = (unsigned long)data[20] << 24 | (unsigned long)data[21] << 16 | data[22] << 8 | data[23];
        static const char *const kinds[] = {"grey", "?", "RGB", "palette", "grey+alpha", "?", "RGBA"};
        unsigned int color = data[25];
        snprintf(out, out_size, "PNG %lu×%lu %s %u bits%s", w, h, color < 7 ? kinds[color] : "?", data[24],
                 data[28] ? " interlaced" : "");
    } else if (data != NULL && size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) {
        snprintf(out, out_size, "JPEG");
    } else if (data != NULL && size >= 4 && memcmp(data, "C5T1", 4) == 0) {
        snprintf(out, out_size, "CORE5 RGB565");
    } else {
        /* Never its text: an error page may repeat the request, key included. */
        snprintf(out, out_size, "neither PNG nor JPEG (%zu B)", size);
    }
}
