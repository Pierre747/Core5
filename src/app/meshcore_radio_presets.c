#include "app/meshcore_radio_presets.h"

/* In the app's order. EU/UK, Switzerland and Netherlands (Limburg) share
 * their parameters, as do Canada and USA. */
static const meshcore_radio_preset_t presets[] = {
    {"Australia", 915800000U, 250000U, 10, 5},
    {"Australia (Narrow)", 916575000U, 62500U, 7, 7},
    {"Australia (Mid)", 915075000U, 125000U, 9, 5},
    {"Australia: SA, WA", 923125000U, 62500U, 8, 8},
    {"Australia: QLD", 923125000U, 62500U, 8, 5},
    {"Brazil", 923125000U, 62500U, 8, 8},
    {"Canada", 910525000U, 62500U, 7, 5},
    {"Costa Rica", 910525000U, 125000U, 11, 5},
    {"EU/UK (Narrow)", 869618000U, 62500U, 8, 8},
    {"EU/UK (Deprecated)", 869525000U, 250000U, 11, 5},
    {"Czech Republic (Narrow)", 869432000U, 62500U, 7, 5},
    {"EU 433MHz (Long Range)", 433650000U, 250000U, 11, 5},
    {"EU 433MHz (Narrow)", 433650000U, 62500U, 8, 8},
    {"Hungary", 869618000U, 62500U, 7, 5},
    {"Netherlands", 869618000U, 62500U, 7, 5},
    {"Netherlands (Limburg)", 869618000U, 62500U, 8, 8},
    {"New Zealand (Narrow)", 917375000U, 62500U, 7, 5},
    {"New Zealand (Gisborne)", 917375000U, 250000U, 11, 5},
    {"Portugal 433", 433375000U, 62500U, 9, 6},
    {"Portugal 868", 869618000U, 62500U, 7, 6},
    {"Slovakia", 869618000U, 62500U, 7, 5},
    {"Switzerland", 869618000U, 62500U, 8, 8},
    {"Thailand", 921000000U, 62500U, 7, 5},
    {"USA", 910525000U, 62500U, 7, 5},
    {"USA - Southern California", 927875000U, 62500U, 7, 5},
    {"Vietnam (Narrow)", 920250000U, 62500U, 8, 5},
    {"Vietnam (Deprecated)", 920250000U, 250000U, 11, 5},
};

size_t meshcore_radio_preset_count(void) { return sizeof(presets) / sizeof(presets[0]); }

const meshcore_radio_preset_t *meshcore_radio_preset(size_t index)
{
    return index < meshcore_radio_preset_count() ? &presets[index] : NULL;
}

int meshcore_radio_preset_find(const meshcore_radio_config_t *radio)
{
    if (radio == NULL)
        return -1;
    for (size_t i = 0; i < meshcore_radio_preset_count(); ++i) {
        const meshcore_radio_preset_t *p = &presets[i];
        if (p->frequency_hz == radio->frequency_hz && p->bandwidth_hz == radio->bandwidth_hz &&
            p->spreading_factor == radio->spreading_factor && p->coding_rate == radio->coding_rate)
            return (int)i;
    }
    return -1;
}

void meshcore_radio_preset_apply(const meshcore_radio_preset_t *preset, meshcore_radio_config_t *radio)
{
    if (preset == NULL || radio == NULL)
        return;
    radio->frequency_hz = preset->frequency_hz;
    radio->bandwidth_hz = preset->bandwidth_hz;
    radio->spreading_factor = preset->spreading_factor;
    radio->coding_rate = preset->coding_rate;
}
