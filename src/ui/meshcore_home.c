#include "meshcore_home.h"
#include "meshcore_radar.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"

lv_obj_t *meshcore_home_get_radar(lv_obj_t *home) { return meshcore_workspace_radar(home); }
void meshcore_home_set_active(lv_obj_t *home, bool active) { meshcore_workspace_set_active(home, active); }

static lv_obj_t *text(lv_obj_t *parent, const char *value, uint32_t color)
{
    lv_obj_t *obj = meshcore_ui_label(parent, value, meshcore_typography_mono(), color);
    if (obj)
        lv_obj_set_width(obj, LV_SIZE_CONTENT);
    return obj;
}
static void module(lv_obj_t *obj)
{
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(0x292336), 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x080810), 0);
    lv_obj_set_style_bg_opa(obj, 112, 0);
}
lv_obj_t *meshcore_home_create(lv_obj_t *parent)
{
    if (parent == NULL) {
        LV_LOG_ERROR("Home requires a live parent");
        return NULL;
    }
    lv_obj_t *home = meshcore_workspace_create(parent, 0);
    if (!home)
        return NULL;
    bool compact = meshcore_ui_compact(home);
    lv_obj_t *body = meshcore_workspace_body(home);
    lv_obj_set_flex_flow(body, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_gap(body, compact ? 8 : 21, 0);
    lv_obj_t *radar = meshcore_radar_create(body);
    if (!radar)
        goto fail;
    meshcore_workspace_set_radar(home, radar);
    if (meshcore_home_get_radar(home) != radar)
        goto fail;
    if(!meshcore_radar_set_vector_style(radar, true)) goto fail;
    module(radar);
    lv_obj_set_size(radar, compact ? lv_pct(100) : 0, compact ? 0 : lv_pct(100));
    lv_obj_set_flex_grow(radar, compact ? 1 : 155);
    lv_obj_t *heading =
        text(radar, compact ? "[ VECTOR FIELD ]" : "[ VECTOR FIELD / LIVE VISUALIZATION ]", 0xB7A3CF);
    lv_obj_t *period = text(radar, "REV / 12.0s", 0x827497);
    if (!heading || !period)
        goto fail;
    lv_obj_align(heading, LV_ALIGN_TOP_LEFT, compact ? 8 : 22, compact ? 8 : 20);
    lv_obj_align(period, LV_ALIGN_TOP_RIGHT, -22, 20);
    lv_obj_set_hidden(period, compact);
    lv_obj_t *info = meshcore_ui_panel(body);
    if (!info)
        goto fail;
    module(info);
    lv_obj_set_size(info, compact ? lv_pct(100) : 0, compact ? 94 : lv_pct(100));
    if (!compact)
        lv_obj_set_flex_grow(info, 100);
    lv_obj_t *title = text(info, "NODE TELEMETRY", 0xB7A3CF), *demo = text(info, "DEMO", 0x827497);
    if (!title || !demo)
        goto fail;
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, compact ? 7 : 13);
    lv_obj_align(demo, LV_ALIGN_TOP_RIGHT, -14, compact ? 7 : 13);
    lv_obj_t *stack = meshcore_ui_panel(info);
    if (!stack)
        goto fail;
    lv_obj_set_size(stack, lv_pct(88), compact ? 64 : lv_pct(60));
    lv_obj_align(stack, LV_ALIGN_TOP_MID, 0, compact ? 25 : lv_pct(25));
    lv_obj_set_flex_flow(stack, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(stack, compact ? 1 : 8, 0);
    static const char *const names[] = {"RADIO STATUS", "NETWORK MODE", "SCAN PERIOD", "VISUAL OUTPUT"};
    static const char *const values[] = {"ACTIVE", "LoRa / MESH", "12.0 SEC", "VECTOR DOTS"};
    for (unsigned int i = 0; i < 4; ++i) {
        lv_obj_t *row = meshcore_ui_panel(stack);
        if (!row)
            goto fail;
        lv_obj_set_size(row, lv_pct(100), compact ? 15 : 24);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x302536), 0);
        lv_obj_t *name = text(row, names[i], 0xB0A4BD),
                 *val = text(row, values[i], i == 0 ? 0xB68DFF : 0xDECAFF);
        if (!name || !val)
            goto fail;
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_align(val, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    lv_obj_update_layout(home);
    return home;
fail:
    LV_LOG_ERROR("Cannot assemble Vector dashboard");
    lv_obj_delete(home);
    return NULL;
}
