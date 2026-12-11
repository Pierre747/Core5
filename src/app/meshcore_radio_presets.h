#ifndef MESHCORE_RADIO_PRESETS_H
#define MESHCORE_RADIO_PRESETS_H
/* The radio presets of MeshCore, as the MeshCore app offers them
 * (https://api.meshcore.nz/api/v1/config, read on 11 December 2026):
 * frequency, bandwidth, spreading factor and coding rate. The transmit
 * power is not part of a preset. Constant data, any thread. */
#include "app/meshcore_model.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *name;      /* as in the app, e.g. "EU/UK (Narrow)" */
    uint32_t frequency_hz;
    uint32_t bandwidth_hz;
    uint8_t spreading_factor;
    uint8_t coding_rate;   /* 5..8 for 4/5..4/8 */
} meshcore_radio_preset_t;

size_t meshcore_radio_preset_count(void);
/* NULL past the end. */
const meshcore_radio_preset_t *meshcore_radio_preset(size_t index);
/* Index of the first preset with the radio's frequency, bandwidth, SF and
 * CR (several presets can share them), -1 for none or NULL. */
int meshcore_radio_preset_find(const meshcore_radio_config_t *radio);
/* The radio with a preset's parameters, its power kept. */
void meshcore_radio_preset_apply(const meshcore_radio_preset_t *preset, meshcore_radio_config_t *radio);
#endif
