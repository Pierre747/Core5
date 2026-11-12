#include "meshcore_home.h"
#include "meshcore_radar.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"

static void header_marks(lv_event_t * event)
{
    lv_layer_t * layer = lv_event_get_layer(event);
    if(layer == NULL) return;
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_current_target(event), &area);
    int32_t y = (area.y1 + area.y2) / 2;
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(0xA855F7);
    line.opa = 45;
    line.width = 1;
    line.p1.x = area.x2 - 74; line.p1.y = y;
    line.p2.x = area.x2 - 42; line.p2.y = y;
    lv_draw_line(layer, &line);
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = lv_color_hex(0xA855F7);
    dot.radius = LV_RADIUS_CIRCLE;
    for(int32_t i = 0; i < 3; ++i) {
        dot.bg_opa = (lv_opa_t)(45 + i * 30);
        int32_t x = area.x2 - 28 + i * 12;
        lv_area_t bounds = {x - 1, y - 1, x + 1, y + 1};
        lv_draw_rect(layer, &dot, &bounds);
    }
}

static void telemetry_marks(lv_event_t * event)
{
    lv_layer_t * layer = lv_event_get_layer(event);
    if(layer == NULL) return;
    lv_obj_t * object = lv_event_get_current_target(event);
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = lv_color_hex(0xA855F7);
    dot.radius = LV_RADIUS_CIRCLE;
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(0xA855F7);
    line.opa = 30;
    line.width = 1;
    line.p1.x = area.x1 + 4; line.p2.x = area.x1 + 4;
    for(uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        lv_area_t row;
        lv_obj_get_coords(lv_obj_get_child(object, (int32_t)i), &row);
        int32_t y = (row.y1 + row.y2) / 2;
        dot.bg_opa = i == 0 ? 130 : 65;
        lv_area_t bounds = {area.x1 + 3, y - 1, area.x1 + 5, y + 1};
        lv_draw_rect(layer, &dot, &bounds);
        if(i + 1 < lv_obj_get_child_count(object)) {
            line.p1.y = y + 8; line.p2.y = row.y2 + 4;
            lv_draw_line(layer, &line);
        }
    }
}

static void radar_deleted(lv_event_t * event)
{
    lv_obj_t * home = lv_event_get_user_data(event);
    if(lv_obj_get_user_data(home) == lv_event_get_current_target(event)) lv_obj_set_user_data(home, NULL);
}

static void home_event(lv_event_t * event)
{
    if(lv_event_get_code(event) != LV_EVENT_DELETE) return;
    lv_obj_t * home = lv_event_get_current_target(event);
    lv_obj_t * radar = lv_obj_get_user_data(home);
    lv_obj_set_user_data(home, NULL);
    meshcore_radar_set_active(radar, false);
}

lv_obj_t * meshcore_home_get_radar(lv_obj_t * home)
{
    return home == NULL ? NULL : lv_obj_get_user_data(home);
}

void meshcore_home_set_active(lv_obj_t * home, bool active)
{
    meshcore_radar_set_active(meshcore_home_get_radar(home), active);
}

lv_obj_t * meshcore_home_create(lv_obj_t * parent)
{
    if(parent == NULL) {
        LV_LOG_ERROR("MeshCore home requires a live parent");
        return NULL;
    }
    lv_obj_t * home = meshcore_ui_panel(parent);
    if(home == NULL) return NULL;
    bool compact = meshcore_ui_compact(home);
    const lv_font_t * text = meshcore_typography_body();
    lv_obj_set_size(home, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(home, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(home, compact ? 12 : 28, 0);
    lv_obj_set_style_pad_row(home, compact ? 8 : 16, 0);
    if(lv_obj_add_event_cb(home, home_event, LV_EVENT_DELETE, NULL) == NULL) goto fail;

    lv_obj_t * header = meshcore_ui_panel(home);
    if(header == NULL) goto fail;
    lv_obj_set_size(header, lv_pct(100), compact ? 38 : 46);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    if(lv_obj_add_event_cb(header, header_marks, LV_EVENT_DRAW_MAIN, NULL) == NULL) goto fail;
    lv_obj_t * title = meshcore_ui_label(header, "MeshCore T5",
        compact ? meshcore_typography_section() : meshcore_typography_title(), 0xA855F7);
    if(title == NULL) goto fail;
    lv_obj_set_width(title, LV_SIZE_CONTENT);

    lv_obj_t * body = meshcore_ui_panel(home);
    if(body == NULL) goto fail;
    lv_obj_set_size(body, lv_pct(100), 0);
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_flex_flow(body, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(body, compact ? 8 : 28, 0);
    lv_obj_t * radar = meshcore_radar_create(body);
    if(radar == NULL) goto fail;
    lv_obj_set_user_data(home, radar);
    if(lv_obj_add_event_cb(radar, radar_deleted, LV_EVENT_DELETE, home) == NULL) goto fail;
    lv_obj_set_size(radar, compact ? lv_pct(100) : 0, compact ? 0 : lv_pct(100));
    lv_obj_set_flex_grow(radar, 1);

    lv_obj_t * info = meshcore_ui_panel(body);
    if(info == NULL) goto fail;
    lv_obj_set_size(info, compact ? lv_pct(100) : 260, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_opa(info, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_left(info, 20, 0);
    lv_obj_set_style_pad_row(info, compact ? 6 : 12, 0);
    if(lv_obj_add_event_cb(info, telemetry_marks, LV_EVENT_DRAW_MAIN, NULL) == NULL) goto fail;
    static const char * const details[] = {
        "MODE // SIMULATION", "SCAN // ACTIVE", "NODES // 05", "MAP // OFFLINE"
    };
    for(unsigned int i = 0; i < sizeof(details) / sizeof(details[0]); ++i) {
        lv_obj_t * label = meshcore_ui_label(info, details[i], text, i == 0 ? 0xA855F7 : 0xACA4BA);
        if(label == NULL) goto fail;
    }
    if(meshcore_ui_label(home, "Nœuds fictifs • radio inactive", text, 0x81758E) == NULL) goto fail;
    /* Navigation starts the timer only once the page is laid out and visible. */
    return home;
fail:
    LV_LOG_ERROR("Cannot assemble MeshCore dashboard");
    lv_obj_delete(home);
    return NULL;
}
