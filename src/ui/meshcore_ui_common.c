#include "meshcore_ui_common.h"
#include "meshcore_motion.h"
#include "meshcore_theme.h" /* 1.0.7: lv_color_hex() through the palette */

void meshcore_ui_surface(lv_obj_t * object)
{
    lv_obj_set_style_bg_color(object, lv_color_hex(0x0B0B10), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_radius(object, 0, 0);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_style_pad_gap(object, 0, 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
    lv_obj_set_scrollable(object, false);
}

void meshcore_ui_shadow(lv_obj_t * object, int32_t width, lv_style_selector_t selector)
{
    if(object != NULL && meshcore_motion_animated()) lv_obj_set_style_shadow_width(object, width, selector);
}

lv_obj_t * meshcore_ui_panel(lv_obj_t * parent)
{
    if(parent == NULL) return NULL;
    lv_obj_t * object = lv_obj_create(parent);
    if(object == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore panel");
        return NULL;
    }
    meshcore_ui_surface(object);
    lv_obj_set_clickable(object, false);
    return object;
}

lv_obj_t * meshcore_ui_label(lv_obj_t * parent, const char * text,
                            const lv_font_t * font, uint32_t color)
{
    if(parent == NULL || text == NULL || font == NULL) return NULL;
    lv_obj_t * label = lv_label_create(parent);
    if(label == NULL) {
        LV_LOG_ERROR("Cannot allocate MeshCore label");
        return NULL;
    }
    lv_label_set_text_static(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

bool meshcore_ui_compact(lv_obj_t * object)
{
    return lv_display_get_horizontal_resolution(lv_obj_get_display(object)) < 640;
}

/* Scrollbar in the CORE5 charter: thin violet gradient on a dark rail. The
 * rail is drawn by draw_rail() only while the content overflows. */
static void draw_rail(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (layer == NULL || lv_obj_get_scroll_top(obj) + lv_obj_get_scroll_bottom(obj) <= 0)
        return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int32_t border = lv_obj_get_style_border_width(obj, 0);
    lv_area_t rail = {a.x2 - border - 9, a.y1 + border, a.x2 - border, a.y2 - border};
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(0x150F20);
    d.bg_opa = LV_OPA_COVER;
    lv_draw_rect(layer, &d, &rail);
    rail.x2 = rail.x1;
    d.bg_color = lv_color_hex(0x2A2038);
    lv_draw_rect(layer, &d, &rail);
}

/* Dragging the rail: a press in the right padding (where the rail is drawn)
 * holds the indev (no drag scroll, no click) and a short timer follows the
 * pointer until it is released. One pointer, so one drag at a time. */
static struct {
    lv_obj_t *obj;
    lv_indev_t *indev;
    lv_timer_t *timer;
    int32_t grab; /* pointer offset inside the thumb */
} rail;

typedef struct {
    int32_t top, length, thumb, range;
} rail_geometry_t;

static rail_geometry_t geometry(lv_obj_t *obj)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    rail_geometry_t g;
    int32_t pad = lv_obj_get_style_pad_top(obj, LV_PART_SCROLLBAR);
    g.top = a.y1 + pad;
    g.length = LV_MAX(1, lv_area_get_height(&a) - 2 * pad);
    g.range = LV_MAX(0, lv_obj_get_scroll_top(obj) + lv_obj_get_scroll_bottom(obj));
    int32_t view = lv_area_get_height(&a);
    g.thumb = view + g.range > 0 ? (int32_t)((int64_t)g.length * view / (view + g.range)) : g.length;
    g.thumb = LV_MIN(g.length, LV_MAX(g.thumb, 24));
    return g;
}

static void rail_follow(int32_t y)
{
    rail_geometry_t g = geometry(rail.obj);
    int32_t travel = LV_MAX(1, g.length - g.thumb);
    int32_t at = LV_MAX(0, LV_MIN(travel, y - g.top - rail.grab));
    lv_obj_scroll_to_y(rail.obj, (int32_t)((int64_t)at * g.range / travel), LV_ANIM_OFF);
}

static void rail_stop(void)
{
    if (rail.timer != NULL)
        lv_timer_delete(rail.timer);
    if (rail.obj != NULL)
        lv_obj_remove_state(rail.obj, LV_STATE_SCROLLED);
    rail.timer = NULL;
    rail.obj = NULL;
    rail.indev = NULL;
}

static void rail_tick(lv_timer_t *t)
{
    (void)t;
    if (rail.obj == NULL || rail.indev == NULL || lv_indev_get_state(rail.indev) != LV_INDEV_STATE_PRESSED) {
        rail_stop();
        return;
    }
    lv_point_t p;
    lv_indev_get_point(rail.indev, &p);
    rail_follow(p.y);
}

bool meshcore_ui_rail_hit(lv_obj_t *obj, lv_point_t point)
{
    if (obj == NULL || lv_obj_get_scroll_top(obj) + lv_obj_get_scroll_bottom(obj) <= 0)
        return false;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int32_t border = lv_obj_get_style_border_width(obj, 0);
    return point.x >= a.x2 - border - MESHCORE_UI_RAIL_GRAB + 1 && point.x <= a.x2 && point.y >= a.y1 &&
           point.y <= a.y2;
}

static void scroller_event(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target(e);
    if (lv_event_get_code(e) == LV_EVENT_DELETE) {
        if (rail.obj == obj)
            rail_stop();
        return;
    }
    lv_indev_t *indev = lv_indev_active();
    if (lv_event_get_target(e) != obj || indev == NULL || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER)
        return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (!meshcore_ui_rail_hit(obj, p))
        return;
    rail_stop();
    rail_geometry_t g = geometry(obj);
    int32_t travel = LV_MAX(1, g.length - g.thumb);
    int32_t thumb_top = g.top + (int32_t)((int64_t)travel * lv_obj_get_scroll_y(obj) / LV_MAX(1, g.range));
    /* On the thumb: it keeps its offset; elsewhere: it centers on the pointer. */
    rail.grab = p.y >= thumb_top && p.y < thumb_top + g.thumb ? p.y - thumb_top : g.thumb / 2;
    rail.obj = obj;
    rail.indev = indev;
    rail.timer = lv_timer_create(rail_tick, 10, NULL);
    lv_obj_add_state(obj, LV_STATE_SCROLLED);
    rail_follow(p.y);
    lv_indev_wait_release(indev);
    if (rail.timer == NULL)
        rail_stop();
}

bool meshcore_ui_rail_dragging(void) { return rail.obj != NULL; }

bool meshcore_ui_scroller(lv_obj_t *obj)
{
    /* Clickable, so a press on its empty space or on a passive child (text)
     * lands on it and a drag scrolls it, as a finger will on the Tab5. */
    lv_obj_set_clickable(obj, true);
    lv_obj_set_scrollable(obj, true);
    lv_obj_set_scroll_dir(obj, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_elastic(obj, false);
    lv_obj_set_style_pad_right(obj, 14, 0); /* content stays left of the rail */
    lv_obj_set_style_width(obj, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(obj, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(obj, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_ver(obj, 8, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xC99AFF), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x7B4FD0), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xE2CCFF), LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x9A6BE8), LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    return lv_obj_add_event_cb(obj, draw_rail, LV_EVENT_DRAW_MAIN_END, NULL) != NULL &&
           lv_obj_add_event_cb(obj, scroller_event, LV_EVENT_PRESSED, NULL) != NULL &&
           lv_obj_add_event_cb(obj, scroller_event, LV_EVENT_DELETE, NULL) != NULL;
}

void meshcore_ui_text_cursor(lv_obj_t * ta)
{
    if(ta == NULL)
        return;
    /* Local styles in the default and focused states: over the theme's. */
    static const lv_style_selector_t parts[] = {LV_PART_CURSOR, LV_PART_CURSOR | LV_STATE_FOCUSED};
    for(unsigned int i = 0; i < sizeof(parts) / sizeof(parts[0]); ++i) {
        lv_obj_set_style_anim_duration(ta, 0, parts[i]);
        lv_obj_set_style_border_side(ta, LV_BORDER_SIDE_LEFT, parts[i]);
        lv_obj_set_style_border_width(ta, 3, parts[i]);
        lv_obj_set_style_border_color(ta, lv_color_hex(0xF4EAFF), parts[i]);
        lv_obj_set_style_border_opa(ta, LV_OPA_COVER, parts[i]);
        lv_obj_set_style_bg_color(ta, lv_color_hex(0x9A6BE8), parts[i]);
        lv_obj_set_style_bg_opa(ta, 110, parts[i]);
        lv_obj_set_style_radius(ta, 2, parts[i]);
    }
}
