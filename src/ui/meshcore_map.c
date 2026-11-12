#include "meshcore_map.h"
#include "meshcore_ui_common.h"
#include "meshcore_typography.h"

static void draw_grid(lv_event_t * event)
{
    lv_obj_t * object = lv_event_get_current_target(event);
    lv_area_t area;
    lv_obj_get_content_coords(object, &area);
    lv_layer_t * layer = lv_event_get_layer(event);
    if(layer == NULL) return;
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(0xA855F7);
    line.opa = 23;
    line.width = 1;
    const int32_t spacing = meshcore_ui_compact(object) ? 32 : 48;
    for(int32_t x = area.x1 + spacing; x < area.x2; x += spacing) {
        line.p1.x = x; line.p1.y = area.y1;
        line.p2.x = x; line.p2.y = area.y2;
        lv_draw_line(layer, &line);
    }
    for(int32_t y = area.y1 + spacing; y < area.y2; y += spacing) {
        line.p1.x = area.x1; line.p1.y = y;
        line.p2.x = area.x2; line.p2.y = y;
        lv_draw_line(layer, &line);
    }
}

lv_obj_t * meshcore_map_create(lv_obj_t * parent)
{
    lv_obj_t * map = meshcore_ui_panel(parent);
    if(map == NULL) return NULL;
    bool compact = meshcore_ui_compact(map);
    const lv_font_t * text = meshcore_typography_body();
    lv_obj_set_size(map, lv_pct(100), lv_pct(100));
    lv_obj_set_style_pad_all(map, compact ? 12 : 28, 0);
    lv_obj_set_style_pad_row(map, compact ? 10 : 18, 0);
    lv_obj_set_flex_flow(map, LV_FLEX_FLOW_COLUMN);
    if(meshcore_ui_label(map, "CARTE", compact ? meshcore_typography_section() : meshcore_typography_title(), 0xA855F7) == NULL) goto fail;
    if(meshcore_ui_label(map, "Espace cartographique • simulation", text, 0xACA4BA) == NULL) goto fail;
    lv_obj_t * canvas = meshcore_ui_panel(map);
    if(canvas == NULL) goto fail;
    lv_obj_set_size(canvas, lv_pct(100), 0);
    lv_obj_set_flex_grow(canvas, 1);
    lv_obj_set_style_border_width(canvas, 1, 0);
    lv_obj_set_style_border_color(canvas, lv_color_hex(0x352344), 0);
    if(lv_obj_add_event_cb(canvas, draw_grid, LV_EVENT_DRAW_MAIN, NULL) == NULL) goto fail;
    lv_obj_t * message = meshcore_ui_label(canvas, "Cartographie hors ligne\nÀ venir",
                                          meshcore_typography_section(), 0xA855F7);
    if(message == NULL) goto fail;
    lv_obj_set_width(message, lv_pct(90));
    lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(message);
    if(meshcore_ui_label(map, "Aucune carte chargée • aucune position réelle", text, 0x81758E) == NULL) goto fail;
    return map;
fail:
    LV_LOG_ERROR("Cannot assemble map placeholder");
    lv_obj_delete(map);
    return NULL;
}
