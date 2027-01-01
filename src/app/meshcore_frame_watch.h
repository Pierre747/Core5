#ifndef MESHCORE_FRAME_WATCH_H
#define MESHCORE_FRAME_WATCH_H

/* 1.1.2 (diagnostic): the screen's frames and its MIPI-DSI link. Pierre's
 * Tab5 (ST7121) flashes cyan for half a second, now and then, when the
 * CLOCK screensaver changes minute, with no underrun, no crash and no
 * restart in the log. Two witnesses:
 * - the frame watch: each frame the DMA sends to the panel is timed (from
 *   its interrupt); a gap longer than the limit is kept with its time,
 *   in a small ring the main loop empties and logs;
 * - the DSI host's error bits (int_st0, int_st1, cleared on read), put in
 *   words for the log.
 * Pure C, no ESP-IDF: tested on the computer. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MESHCORE_FRAME_GAPS 8U

typedef struct {
    int64_t at_us;   /* when the late frame ended (esp_timer) */
    uint32_t gap_us; /* since the one before */
} meshcore_frame_gap_t;

typedef struct {
    uint32_t limit_us;
    int64_t last_us;
    uint32_t frames;     /* since start (wraps) */
    uint32_t longest_us; /* since the last meshcore_frame_watch_longest() */
    uint32_t dropped;    /* gaps not kept: the ring was full */
    meshcore_frame_gap_t ring[MESHCORE_FRAME_GAPS];
    uint32_t head; /* written by meshcore_frame_watch_frame() only */
    uint32_t tail; /* written by meshcore_frame_watch_take() only */
} meshcore_frame_watch_t;

void meshcore_frame_watch_init(meshcore_frame_watch_t *w, uint32_t limit_us);
/* A frame ended at now_us (the interrupt; no lock, one producer). */
void meshcore_frame_watch_frame(meshcore_frame_watch_t *w, int64_t now_us);
/* The oldest gap not yet taken (one consumer); false when none. */
bool meshcore_frame_watch_take(meshcore_frame_watch_t *w, meshcore_frame_gap_t *out);
/* The longest interval since the last call, then starts again. */
uint32_t meshcore_frame_watch_longest(meshcore_frame_watch_t *w);

/* "ECC multi, CRC, DPI payload under" from the two DSI host status words;
 * "none" for 0 and 0. Unknown bits as "bit N of st1". */
void meshcore_dsi_errors_text(uint32_t st0, uint32_t st1, char *out, size_t size);

#endif
