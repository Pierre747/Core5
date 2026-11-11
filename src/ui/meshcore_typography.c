#include "meshcore_typography.h"

/* Generated symbols stay private to this module. No PC font lookup or loading. */
LV_FONT_DECLARE(meshcore_display_32)
LV_FONT_DECLARE(meshcore_display_24)
LV_FONT_DECLARE(meshcore_text_24)
LV_FONT_DECLARE(meshcore_menu_22)
LV_FONT_DECLARE(meshcore_menu_14)

const lv_font_t * meshcore_typography_title(void)
{
    return &meshcore_display_32;
}

const lv_font_t * meshcore_typography_section(void)
{
    return &meshcore_display_24;
}

const lv_font_t * meshcore_typography_body(void)
{
    return &meshcore_text_24;
}

const lv_font_t * meshcore_typography_navigation(int32_t viewport_width)
{
    return viewport_width < 640 ? &meshcore_menu_14 : &meshcore_menu_22;
}
