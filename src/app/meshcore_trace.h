#ifndef MESHCORE_TRACE_H
#define MESHCORE_TRACE_H
/* Map diagnostics, off by default. MESHCORE_MAP_DEBUG=1 in the environment
 * of the simulator (or meshcore_trace_set) writes one line per step of the
 * map chain to stderr: basemap, view, tiles asked, HTTP answers (status,
 * type, size), decoding, cache reads and writes, tiles handed to the
 * renderer and drawn, errors.
 * Never an API key nor a URL carrying one: callers pass provider, style
 * and z/x/y only (meshcore_http_redact for anything else). Any thread. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Whether tracing is on (MESHCORE_MAP_DEBUG read once). */
bool meshcore_trace_enabled(void);
/* Forces it on or off (tests, tools). */
void meshcore_trace_set(bool enabled);
/* Lines go to sink instead of stderr (NULL: stderr). */
void meshcore_trace_set_sink(void (*sink)(const char *line));
/* One line, area: "carte", "réseau", "tuiles", "cache", "rendu". */
void meshcore_trace(const char *area, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
/* A notice worth a line in the device log whatever the trace setting
 * (0.6.11: "réglages relus de la microSD"), e.g. settings read or saved.
 * Goes to the notice sink only: none set (tests, simulator) is silent. */
void meshcore_notice(const char *area, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
void meshcore_notice_set_sink(void (*sink)(const char *area, const char *message));
/* "PNG 256×256 palette 8 bits", "JPEG", "inconnu (12 o)": what a tile
 * file is, from its header. */
void meshcore_trace_describe_image(const uint8_t *data, size_t size, char *out, size_t out_size);

#endif
