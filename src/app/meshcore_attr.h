#ifndef MESHCORE_ATTR_H
#define MESHCORE_ATTR_H
/* MESHCORE_PSRAM_BSS: a large zero-initialised static goes to PSRAM on the
 * Tab5 (CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY), not to the scarce
 * internal RAM. Only for data that no interrupt or DMA touches and that
 * nothing reads while the flash is being written. Empty elsewhere. */
#if defined(ESP_PLATFORM)
#include "esp_attr.h"
#define MESHCORE_PSRAM_BSS EXT_RAM_BSS_ATTR
#else
#define MESHCORE_PSRAM_BSS
#endif
#endif
