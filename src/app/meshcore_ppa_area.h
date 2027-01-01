#ifndef MESHCORE_PPA_AREA_H
#define MESHCORE_PPA_AREA_H
/* 1.0.8: which turned areas the Tab5's PPA (the P4's 2D accelerator) is
 * given, and which the CPU turns itself. No LVGL, no ESP-IDF.
 *
 * The transfers the PPA lost (its end never came, then every later one
 * queued behind it) were thin or odd areas: "small last unit (DIG-734)" on
 * an ST7121 (31/12), a 7-pixel-wide strip on an ST7123 (issue #8 logs,
 * 01/01). Such areas are a few thousand pixels, a fraction of a millisecond
 * for the CPU: they never go to the PPA. */
#include <stdbool.h>
#include <stdint.h>

/* The last unit of a turned area as the PPA's DIG-734 workaround measures
 * it (64-pixel output rows, 16-line macro blocks, 16-bit pixels, a
 * 1536-bit FIFO): too small, and the transfer may never end. panel_w and
 * panel_h are the area on the panel, after the 90° turn. */
bool meshcore_ppa_small_last_unit(int32_t panel_w, int32_t panel_h);

/* Safe to give to the PPA: at least 16 pixels each way and no small last
 * unit. */
bool meshcore_ppa_area_safe(int32_t panel_w, int32_t panel_h);

#endif
