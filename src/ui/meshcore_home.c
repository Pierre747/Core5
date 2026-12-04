#include "meshcore_home.h"
#include "meshcore_radar.h"
#include "meshcore_typography.h"
#include "meshcore_ui_common.h"
#include "meshcore_workspace.h"
#include <stdio.h>
#include <string.h>

#define ROWS 4U
/* Network panel: owned by its info panel object, freed with it. */
typedef struct {
    lv_obj_t *values[ROWS];
    lv_obj_t *tag; /* "SIMULATION" */
} panel_t;

lv_obj_t *meshcore_home_get_radar(lv_obj_t *home) { return meshcore_workspace_radar(home); }
void meshcore_home_set_active(lv_obj_t *home, bool active) { meshcore_workspace_set_active(home, active); }

static lv_obj_t *text(lv_obj_t *parent, const char *value, uint32_t color)
{
    lv_obj_t *obj = meshcore_ui_label(parent, value, meshcore_typography_mono(), color);
    if (obj)
        lv_obj_set_width(obj, LV_SIZE_CONTENT);
    return obj;
}
static void panel_deleted(lv_event_t *e) { lv_free(lv_event_get_user_data(e)); }
static panel_t *panel_of(lv_obj_t *home)
{
    lv_obj_t *body = home ? meshcore_workspace_body(home) : NULL;
    lv_obj_t *info = body ? lv_obj_get_child(body, 1) : NULL;
    return info ? lv_obj_get_user_data(info) : NULL;
}

void meshcore_home_format_age(uint32_t age_ms, char out[MESHCORE_HOME_TEXT_SIZE])
{
    uint32_t minutes = age_ms / 60000U;
    if (minutes == 0)
        snprintf(out, MESHCORE_HOME_TEXT_SIZE, "à l'instant");
    else if (minutes < 60U)
        snprintf(out, MESHCORE_HOME_TEXT_SIZE, "il y a %lu min", (unsigned long)minutes);
    else if (minutes < 24U * 60U)
        snprintf(out, MESHCORE_HOME_TEXT_SIZE, "il y a %lu h", (unsigned long)(minutes / 60U));
    else
        snprintf(out, MESHCORE_HOME_TEXT_SIZE, "il y a %lu j", (unsigned long)(minutes / (24U * 60U)));
}

void meshcore_home_network_texts(const meshcore_model_t *m, char out[4][MESHCORE_HOME_TEXT_SIZE])
{
    for (unsigned int i = 0; i < ROWS; ++i)
        snprintf(out[i], MESHCORE_HOME_TEXT_SIZE, "—");
    uint32_t now;
    if (m == NULL || !meshcore_model_now(m, &now))
        return;
    /* Nodes heard in the last hour, with the repeaters among them. */
    size_t heard = meshcore_model_heard_within(m, 3600000U, now);
    size_t repeaters = meshcore_model_heard_type_within(m, MESHCORE_NODE_REPEATER, 3600000U, now);
    if (heard == 0)
        snprintf(out[0], MESHCORE_HOME_TEXT_SIZE, "aucun");
    else if (repeaters == 0)
        snprintf(out[0], MESHCORE_HOME_TEXT_SIZE, "%u", (unsigned int)heard);
    else
        snprintf(out[0], MESHCORE_HOME_TEXT_SIZE, "%u dont %u répéteur%s", (unsigned int)heard,
                 (unsigned int)repeaters, repeaters > 1 ? "s" : "");
    /* Last packet received with signal data: RSSI, SNR and its age. */
    const meshcore_node_t *last = meshcore_model_last_signal(m);
    if (last != NULL) {
        int snr = last->snr_tenth_db;
        char age[16];
        uint32_t minutes = (now - last->last_heard_ms) / 60000U;
        if (minutes == 0)
            snprintf(age, sizeof(age), "< 1 min");
        else if (minutes < 60U)
            snprintf(age, sizeof(age), "%lu min", (unsigned long)minutes);
        else
            snprintf(age, sizeof(age), "%lu h", (unsigned long)(minutes / 60U));
        snprintf(out[1], MESHCORE_HOME_TEXT_SIZE, "%d dBm · %s%d.%d dB · %s", (int)last->rssi_dbm,
                 snr < 0 ? "-" : "", (snr < 0 ? -snr : snr) / 10, (snr < 0 ? -snr : snr) % 10, age);
    }
    unsigned int unread = meshcore_model_unread(m);
    if (unread == 0)
        snprintf(out[2], MESHCORE_HOME_TEXT_SIZE, "aucun");
    else
        snprintf(out[2], MESHCORE_HOME_TEXT_SIZE, "%u", unread);
    uint32_t advert;
    if (meshcore_model_self_advert(m, &advert))
        meshcore_home_format_age(now - advert, out[3]);
    else
        snprintf(out[3], MESHCORE_HOME_TEXT_SIZE, "jamais");
}

void meshcore_home_update(lv_obj_t *home, const meshcore_model_t *model)
{
    panel_t *p = panel_of(home);
    if (!p)
        return;
    char texts[ROWS][MESHCORE_HOME_TEXT_SIZE];
    meshcore_home_network_texts(model, texts);
    for (unsigned int i = 0; i < ROWS; ++i)
        if (strcmp(lv_label_get_text(p->values[i]), texts[i]) != 0)
            lv_label_set_text(p->values[i], texts[i]); /* copied by LVGL */
    /* Unread messages stand out in the accent colour. Restyle only on change:
     * setting a style always redraws, and the model notifies often. */
    lv_color_t accent = lv_color_hex(model && meshcore_model_unread(model) ? 0xC99AFF : 0xDECAFF);
    if (!lv_color_eq(lv_obj_get_style_text_color(p->values[2], 0), accent))
        lv_obj_set_style_text_color(p->values[2], accent, 0);
    bool hidden = !meshcore_model_is_simulated(model);
    if (lv_obj_is_hidden(p->tag) != hidden)
        lv_obj_set_hidden(p->tag, hidden);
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
    panel_t *panel = lv_zalloc(sizeof(*panel));
    if (!panel)
        goto fail;
    lv_obj_set_user_data(info, panel);
    if (lv_obj_add_event_cb(info, panel_deleted, LV_EVENT_DELETE, panel) == NULL) {
        lv_obj_set_user_data(info, NULL);
        lv_free(panel);
        goto fail;
    }
    lv_obj_t *title = text(info, "RÉSEAU", 0xB7A3CF), *demo = text(info, "SIMULATION", 0x827497);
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
    panel->tag = demo;
    lv_obj_set_hidden(demo, true);
    static const char *const names[ROWS] = {"NŒUDS ENTENDUS · 1 H", "DERNIER SIGNAL", "MESSAGES NON LUS",
                                            "DERNIÈRE ANNONCE"};
    for (unsigned int i = 0; i < ROWS; ++i) {
        lv_obj_t *row = meshcore_ui_panel(stack);
        if (!row)
            goto fail;
        lv_obj_set_size(row, lv_pct(100), compact ? 15 : 24);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x302536), 0);
        lv_obj_t *name = text(row, names[i], 0xB0A4BD), *val = text(row, "—", 0xDECAFF);
        if (!name || !val)
            goto fail;
        panel->values[i] = val;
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
