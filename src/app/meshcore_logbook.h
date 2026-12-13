#ifndef MESHCORE_LOGBOOK_H
#define MESHCORE_LOGBOOK_H
/* Logbook of CORE5: the last lines of LVGL logs, map diagnostics and
 * Options actions, kept in RAM so that Options > Système > Journaux can
 * write them to the microSD (core5/logs) when asked, to send with a bug
 * report. No LVGL. Thread-safe (the downloader's threads trace).
 *
 * Every line is cleaned on the way in: the values of key=, apiKey=,
 * password= and psk= are replaced by "…", control characters by spaces.
 * Nothing written by this module can hold a key or a password, even if a
 * caller passes one by mistake. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_LOGBOOK_LINES 256
#define MESHCORE_LOGBOOK_LINE_SIZE 192

/* One line: "[uptime s] area: text". The oldest line goes when full. */
void meshcore_logbook_add(const char *area, const char *text);
/* Lines kept (at most MESHCORE_LOGBOOK_LINES), and line i, oldest first,
 * copied into out (false when i is past the end). */
size_t meshcore_logbook_count(void);
bool meshcore_logbook_line(size_t index, char *out, size_t size);
void meshcore_logbook_clear(void);
/* Uptime in milliseconds for the line stamps (NULL: none). */
void meshcore_logbook_set_clock(uint32_t (*uptime_ms)(void));
/* Writes header (cleaned like the lines) then every line to path, through
 * a temporary file renamed at the end. */
bool meshcore_logbook_write(const char *path, const char *header);
/* The cleaning applied to every line, for other texts going to a file. */
void meshcore_logbook_clean(const char *text, char *out, size_t size);
#endif
