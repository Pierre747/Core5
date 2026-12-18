#ifndef MESHCORE_ATTR_H
#define MESHCORE_ATTR_H
/* MESHCORE_PSRAM_BSS: a large zero-initialised static goes to PSRAM on the
 * Tab5 (CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY), not to the scarce
 * internal RAM. Only for data that no interrupt or DMA touches. Since 0.9.24
 * the program runs from PSRAM (CONFIG_SPIRAM_XIP_FROM_PSRAM): a flash write
 * no longer stops the cache, except while flash pages are mapped; then only
 * the writing task runs, so its own data and stack stay internal (the
 * update task, the Wi-Fi start). Empty elsewhere. */
#if defined(ESP_PLATFORM)
#include "esp_attr.h"
#define MESHCORE_PSRAM_BSS EXT_RAM_BSS_ATTR
#else
#define MESHCORE_PSRAM_BSS
#endif
#endif
