/* MeshCore's radio presets: the table, the search and applying one. */
#include "app/meshcore_radio_presets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c)                                                                                                     \
    do {                                                                                                             \
        if (!(c)) {                                                                                                  \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);                                                  \
            return EXIT_FAILURE;                                                                                     \
        }                                                                                                            \
    } while (0)

int main(void)
{
    size_t n = meshcore_radio_preset_count();
    CHECK(n == 27 && meshcore_radio_preset(n) == NULL);
    for (size_t i = 0; i < n; ++i) { /* every preset is a radio the model accepts */
        const meshcore_radio_preset_t *p = meshcore_radio_preset(i);
        CHECK(p != NULL && p->name != NULL && p->name[0] != '\0');
        meshcore_radio_config_t r = {0};
        r.has_tx_power = true;
        r.tx_power_dbm = 22;
        meshcore_radio_preset_apply(p, &r);
        CHECK(meshcore_model_radio_valid(&r));
        CHECK(r.coding_rate >= 5 && r.coding_rate <= 8 && r.spreading_factor >= 7 && r.spreading_factor <= 11);
        for (size_t j = 0; j < i; ++j)
            CHECK(strcmp(meshcore_radio_preset(j)->name, p->name) != 0);
        /* found: itself or an earlier preset with the same parameters */
        int f = meshcore_radio_preset_find(&r);
        CHECK(f >= 0 && (size_t)f <= i);
        const meshcore_radio_preset_t *q = meshcore_radio_preset((size_t)f);
        CHECK(q->frequency_hz == p->frequency_hz && q->bandwidth_hz == p->bandwidth_hz &&
              q->spreading_factor == p->spreading_factor && q->coding_rate == p->coding_rate);
    }
    /* The European one, as the app has it. */
    meshcore_radio_config_t eu = {.frequency_hz = 869618000U, .bandwidth_hz = 62500U, .spreading_factor = 8,
                                  .coding_rate = 8, .has_tx_power = true, .tx_power_dbm = 14};
    int i = meshcore_radio_preset_find(&eu);
    CHECK(i >= 0 && strcmp(meshcore_radio_preset((size_t)i)->name, "EU/UK (Narrow)") == 0);
    /* Applying keeps the power; unknown settings and NULL find nothing. */
    meshcore_radio_preset_apply(meshcore_radio_preset(0), &eu);
    CHECK(eu.tx_power_dbm == 14 && eu.frequency_hz == 915800000U && eu.spreading_factor == 10);
    eu.coding_rate = 6;
    CHECK(meshcore_radio_preset_find(&eu) == -1 && meshcore_radio_preset_find(NULL) == -1);
    meshcore_radio_preset_apply(NULL, &eu);
    meshcore_radio_preset_apply(meshcore_radio_preset(0), NULL);
    puts("Radio presets: table, search and apply passed");
    return EXIT_SUCCESS;
}
