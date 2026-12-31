#include "meshcore_share.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_channel.h"
#include "meshcore_typography.h"
#include "meshcore_overlay.h"
#include "meshcore_ui_common.h"
#include <string.h>
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

typedef struct {
    lv_obj_t *card, *qr, *title, *detail, *hint;
    char url[MESHCORE_SHARE_URL_SIZE];
} share_t;

static share_t *state(lv_obj_t *share) { return share ? lv_obj_get_user_data(share) : NULL; }

static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    if (label == NULL)
        return NULL;
    lv_label_set_text(label, "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static void close_clicked(lv_event_t *e) { meshcore_share_hide(lv_event_get_user_data(e)); }

static void scrim_pressed(lv_event_t *e)
{
    /* Only the scrim itself: a press on the card does nothing. */
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        meshcore_overlay_request_close(lv_event_get_current_target(e));
}

static void share_deleted(lv_event_t *e)
{
    lv_obj_t *scrim = lv_event_get_current_target(e);
    if (lv_event_get_target(e) != scrim)
        return;
    lv_free(lv_obj_get_user_data(scrim));
    lv_obj_set_user_data(scrim, NULL);
}

lv_obj_t *meshcore_share_create(lv_obj_t *parent, bool compact)
{
    share_t *s = lv_zalloc(sizeof(*s));
    lv_obj_t *scrim = s ? lv_obj_create(parent) : NULL;
    if (scrim == NULL) {
        lv_free(s);
        return NULL;
    }
    lv_obj_set_user_data(scrim, s);
    if (lv_obj_add_event_cb(scrim, share_deleted, LV_EVENT_DELETE, NULL) == NULL) {
        lv_obj_set_user_data(scrim, NULL);
        lv_free(s);
        lv_obj_delete(scrim);
        return NULL;
    }
    meshcore_ui_surface(scrim);
    lv_obj_set_floating(scrim, true);
    lv_obj_set_scroll_on_focus(scrim, false);
    lv_obj_set_size(scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(scrim, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scrim, 190, 0);

    s->card = lv_obj_create(scrim);
    if (s->card == NULL)
        goto fail;
    meshcore_ui_surface(s->card);
    lv_obj_set_size(s->card, compact ? lv_pct(94) : 620, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(s->card, compact ? 290 : lv_pct(96), 0);
    lv_obj_center(s->card);
    lv_obj_set_flex_flow(s->card, compact ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s->card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(s->card, compact ? 14 : 24, 0);
    lv_obj_set_style_pad_gap(s->card, compact ? 10 : 24, 0);
    lv_obj_set_style_radius(s->card, 16, 0);
    lv_obj_set_style_border_width(s->card, 1, 0);
    lv_obj_set_style_border_color(s->card, lv_color_hex(0x7B4FD0), 0);
    lv_obj_set_style_bg_color(s->card, lv_color_hex(0x120C1E), 0);
    lv_obj_set_style_bg_opa(s->card, LV_OPA_COVER, 0);
    meshcore_ui_shadow(s->card, 40, 0);
    lv_obj_set_style_shadow_color(s->card, lv_color_hex(0x9A5DFF), 0);
    lv_obj_set_style_shadow_opa(s->card, 70, 0);

    s->qr = lv_qrcode_create(s->card);
    lv_obj_t *side = lv_obj_create(s->card);
    if (s->qr == NULL || side == NULL)
        goto fail;
    lv_qrcode_set_size(s->qr, compact ? 168 : 232);
    lv_qrcode_set_dark_color(s->qr, lv_color_hex(0x120C1E));
    lv_qrcode_set_light_color(s->qr, lv_color_hex(0xF4F0FF));
    lv_qrcode_set_quiet_zone(s->qr, true);
    lv_obj_set_style_radius(s->qr, 6, 0);
    lv_obj_set_style_clip_corner(s->qr, true, 0);

    meshcore_ui_surface(side);
    lv_obj_set_size(side, compact ? lv_pct(100) : 300, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(side, compact ? 6 : 12, 0);
    s->title = text(side, meshcore_typography_controls(), 0xE2CCFF);
    s->detail = text(side, meshcore_typography_mono(), 0xEFE6FF);
    s->hint = text(side, meshcore_typography_mono(), 0x9D96B3);
    lv_obj_t *close = lv_obj_create(side);
    lv_obj_t *word = close ? text(close, meshcore_typography_controls(), 0xF0E8FF) : NULL;
    if (s->title == NULL || s->detail == NULL || s->hint == NULL || word == NULL ||
        lv_obj_add_event_cb(close, close_clicked, LV_EVENT_CLICKED, scrim) == NULL ||
        lv_obj_add_event_cb(scrim, scrim_pressed, LV_EVENT_CLICKED, NULL) == NULL)
        goto fail;
    lv_obj_set_style_text_letter_space(s->title, 2, 0);
    lv_label_set_long_mode(s->detail, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_long_mode(s->hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s->title, lv_pct(100));
    lv_obj_set_width(s->detail, lv_pct(100));
    lv_obj_set_width(s->hint, lv_pct(100));
    meshcore_ui_surface(close);
    lv_obj_set_clickable(close, true);
    lv_obj_set_size(close, compact ? lv_pct(100) : 160, compact ? 38 : 46);
    lv_obj_set_style_radius(close, 10, 0);
    lv_obj_set_style_border_width(close, 1, 0);
    lv_obj_set_style_border_color(close, lv_color_hex(0x9A6BE8), 0);
    lv_obj_set_style_bg_color(close, lv_color_hex(0x1B1230), 0);
    lv_obj_set_style_bg_opa(close, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(close, lv_color_hex(0x3B2368), LV_STATE_PRESSED);
    lv_obj_set_style_margin_top(close, compact ? 2 : 8, 0);
    lv_label_set_text(word, _("CLOSE"));
    lv_obj_set_style_text_letter_space(word, 2, 0);
    lv_obj_center(word);
    lv_obj_set_hidden(scrim, true);
    return scrim;
fail:
    LV_LOG_ERROR("Cannot build the sharing card");
    lv_obj_delete(scrim); /* frees s */
    return NULL;
}

static void close_overlay(void *user) { meshcore_share_hide(user); }
static const meshcore_overlay_ops_t overlay_ops = {close_overlay, NULL};

bool meshcore_share_show(lv_obj_t *share, const char *title, const char *url, const char *detail, const char *hint)
{
    share_t *s = state(share);
    if (s == NULL || url == NULL || url[0] == '\0' || strlen(url) >= sizeof(s->url))
        return false;
    if (lv_qrcode_update(s->qr, url, (uint32_t)strlen(url)) != LV_RESULT_OK) {
        LV_LOG_WARN("Link too long for the QR code");
        meshcore_share_hide(share);
        return false;
    }
    memcpy(s->url, url, strlen(url) + 1U);
    lv_label_set_text(s->title, title ? title : "");
    lv_label_set_text(s->detail, detail ? detail : "");
    lv_label_set_text(s->hint, hint ? hint : "");
    lv_obj_set_hidden(s->detail, detail == NULL || detail[0] == '\0');
    lv_obj_set_hidden(s->hint, hint == NULL || hint[0] == '\0');
    lv_obj_set_hidden(share, false);
    lv_obj_move_foreground(share);
    meshcore_overlay_shown(share, &overlay_ops, share);
    return true;
}

void meshcore_share_hide(lv_obj_t *share)
{
    share_t *s = state(share);
    if (s == NULL)
        return;
    s->url[0] = '\0';
    lv_obj_set_hidden(share, true);
    meshcore_overlay_hidden(share);
}

bool meshcore_share_shown(lv_obj_t *share) { return state(share) != NULL && !lv_obj_is_hidden(share); }

const char *meshcore_share_url(lv_obj_t *share)
{
    share_t *s = state(share);
    return s ? s->url : "";
}
