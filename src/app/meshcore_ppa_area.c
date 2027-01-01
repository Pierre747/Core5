#include "meshcore_ppa_area.h"

#define MIN_SIDE 16

bool meshcore_ppa_small_last_unit(int32_t panel_w, int32_t panel_h)
{
    if (panel_w <= 0 || panel_h <= 0)
        return false;
    uint32_t w_out = (uint32_t)panel_w, h_in = (uint32_t)panel_h; /* the turned block */
    uint32_t w_left = w_out % 64U ? w_out % 64U : 64U, h_left = h_in % 16U ? h_in % 16U : 16U;
    return (w_out > 64U || h_in > 16U) && w_left * h_left * 16U <= 12U * 128U;
}

bool meshcore_ppa_area_safe(int32_t panel_w, int32_t panel_h)
{
    return panel_w >= MIN_SIDE && panel_h >= MIN_SIDE && !meshcore_ppa_small_last_unit(panel_w, panel_h);
}
