#include "meshcore_settings.h"
#include "meshcore_ui_common.h"
#include "meshcore_typography.h"

lv_obj_t * meshcore_settings_create(lv_obj_t * parent)
{
    lv_obj_t * settings = meshcore_ui_panel(parent);
    if(settings == NULL) return NULL;
    bool compact = meshcore_ui_compact(settings);
    const lv_font_t * text = meshcore_typography_body();
    lv_obj_set_size(settings, lv_pct(100), lv_pct(100));
    lv_obj_set_style_pad_all(settings, compact ? 12 : 28, 0);
    lv_obj_set_style_pad_row(settings, compact ? 8 : 18, 0);
    lv_obj_set_flex_flow(settings, LV_FLEX_FLOW_COLUMN);
    if(meshcore_ui_label(settings, "RÉGLAGES", compact ? meshcore_typography_section() : meshcore_typography_title(), 0xA855F7) == NULL) goto fail;
    lv_obj_t * network = meshcore_ui_panel(settings);
    if(network == NULL) goto fail;
    lv_obj_set_size(network, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(network, compact ? 10 : 24, 0);
    lv_obj_set_style_pad_row(network, compact ? 4 : 14, 0);
    lv_obj_set_style_border_width(network, 1, 0);
    lv_obj_set_style_border_color(network, lv_color_hex(0x352344), 0);
    lv_obj_set_flex_flow(network, LV_FLEX_FLOW_COLUMN);
    if(meshcore_ui_label(network, "Réseau", meshcore_typography_section(), 0xA855F7) == NULL) goto fail;
    if(meshcore_ui_label(network, "Indisponible — aucun module connecté", text, 0x81758E) == NULL) goto fail;
    static const char * const items[] = {
        "Connexion au module radio", "Configuration MeshCore",
        "Paramètres LoRa", "Informations de connexion"
    };
    for(unsigned int i = 0; i < sizeof(items) / sizeof(items[0]); ++i) {
        lv_obj_t * row = meshcore_ui_panel(network);
        if(row == NULL) goto fail;
        lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_ver(row, compact ? 2 : 10, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x241B30), 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t * name = meshcore_ui_label(row, items[i], text, 0xACA4BA);
        lv_obj_t * status = meshcore_ui_label(row, "À venir", text, 0x81758E);
        if(name == NULL || status == NULL) goto fail;
        lv_obj_set_width(name, 0);
        lv_obj_set_flex_grow(name, 1);
        lv_obj_set_width(status, compact ? 50 : 90);
        /* The section already marks every item unavailable; compact rows keep
         * their full text width instead of repeating the same status. */
        lv_obj_set_hidden(status, compact);
        lv_obj_set_style_text_align(status, LV_TEXT_ALIGN_RIGHT, 0);
    }
    if(meshcore_ui_label(settings, "M5Stack Unit C6L • intégration future", text, 0x81758E) == NULL) goto fail;
    return settings;
fail:
    LV_LOG_ERROR("Cannot assemble settings placeholder");
    lv_obj_delete(settings);
    return NULL;
}
