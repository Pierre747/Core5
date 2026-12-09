#include "meshcore_motion.h"
/* LVGL 10-dev currently exposes cache eviction in this internal header. */
#include "lvgl/src/misc/cache/instance/lv_image_cache.h"
#include <math.h>
#include <string.h>

/* A reusable A8 field halves the background resolution while retaining the
 * native dot spacing. Two image tasks replace ~2600 per-dot draw tasks. */
#define FIELD_WIDTH 640
#define FIELD_HEIGHT 360
#define PULSE_COUNT 8

typedef struct {
    lv_point_t point;
    uint32_t start;
    bool used;
} pulse_t;
typedef struct {
    lv_obj_t *object;
    lv_timer_t *timer;
    uint32_t epoch;
    uint32_t last_render;
    int32_t rendered_width, rendered_height;
    uint8_t *pixels;
    lv_image_dsc_t image;
    pulse_t pulses[PULSE_COUNT];
    unsigned int next_pulse;
} motion_t;

static bool animated = true;

void meshcore_motion_set_animated(bool on)
{
    animated = on;
}

bool meshcore_motion_animated(void)
{
    return animated;
}

static void field(motion_t *s, int32_t w, int32_t h)
{
    memset(s->pixels, 0, FIELD_WIDTH * FIELD_HEIGHT);
    double seconds = (double)(lv_tick_get() - s->epoch) / 1000.0;
    float phase1 = (float)fmod(seconds * .56, 6.283185307179586);
    float phase2 = (float)fmod(seconds * .39, 6.283185307179586);
    float sx = (float)w / FIELD_WIDTH, sy = (float)h / FIELD_HEIGHT;
    float gap = fmaxf(14, (float)w / 67);
    for (float y = gap / 2; y < h; y += gap) {
        for (float x = gap / 2; x < w; x += gap) {
            float dx = x / w - .68f, dy = y / h - .55f;
            float env = fmaxf(0, 1 - sqrtf(dx * dx + dy * dy) * 1.8f);
            float angle = x * .024f + y * .021f + phase1;
            float wave = sinf(angle) * .5f + cosf(x * .016f - y * .031f - phase2) * .5f;
            float sh = 1.4f * sinf(angle) * env;
            float px = (x + sh) / sx, py = (y + sh * .7f) / sy;
            float alpha = fmaxf(.035f, fminf(.29f, .055f + .10f * env + .09f * env * wave));
            if (x / w <= .6f)
                alpha *= .8f;
            float radius = fmaxf(.55f, .7f + .75f * env + .25f * wave * env);
            int32_t ix = (int32_t)px, iy = (int32_t)py;
            for (int32_t yy = iy - 1; yy <= iy + 1; ++yy) {
                for (int32_t xx = ix - 1; xx <= ix + 1; ++xx) {
                    if (xx < 0 || xx >= FIELD_WIDTH || yy < 0 || yy >= FIELD_HEIGHT)
                        continue;
                    float ax = (xx + .5f - px) * sx, ay = (yy + .5f - py) * sy;
                    float coverage =
                        fmaxf(0, fminf(1, (radius + .5f - sqrtf(ax * ax + ay * ay)) / fmaxf(sx, sy) + .25f));
                    s->pixels[yy * FIELD_WIDTH + xx] = (uint8_t)(alpha * coverage * 255);
                }
            }
        }
    }
}
static void draw(lv_event_t *e)
{
    motion_t *s = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!s || !layer)
        return;
    lv_area_t a;
    lv_obj_get_coords(s->object, &a);
    int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    if (w <= 0 || h <= 0)
        return;
    uint32_t now = lv_tick_get();
    if (w != s->rendered_width || h != s->rendered_height || (animated && now - s->last_render >= 33)) {
        field(s, w, h);
        s->rendered_width = w;
        s->rendered_height = h;
        s->last_render = now;
    }
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = &s->image;
    d.scale_x = w * 256 / FIELD_WIDTH;
    d.scale_y = h * 256 / FIELD_HEIGHT;
    d.pivot = (lv_point_t){0, 0};
    d.recolor_opa = 255;
    d.antialias = true;
    /* LVGL documents this layer field as the clipping area saved in each task.
     * Restore it before emitting subsequent commands. */
    /* Draw coordinates describe the unscaled source, not the destination. */
    lv_area_t source_area = {a.x1, a.y1, a.x1 + FIELD_WIDTH - 1, a.y1 + FIELD_HEIGHT - 1};
    lv_area_t original = layer->_clip_area;
    lv_area_t clip = a;
    clip.x2 = a.x1 + w * 3 / 5 - 1;
    layer->_clip_area = (lv_area_t){LV_MAX(original.x1, clip.x1), LV_MAX(original.y1, clip.y1),
                                    LV_MIN(original.x2, clip.x2), LV_MIN(original.y2, clip.y2)};
    if (layer->_clip_area.x1 <= layer->_clip_area.x2 && layer->_clip_area.y1 <= layer->_clip_area.y2) {
        d.recolor = lv_color_hex(0x8455C1);
        lv_draw_image(layer, &d, &source_area);
    }
    clip = a;
    clip.x1 = a.x1 + w * 3 / 5;
    layer->_clip_area = (lv_area_t){LV_MAX(original.x1, clip.x1), LV_MAX(original.y1, clip.y1),
                                    LV_MIN(original.x2, clip.x2), LV_MIN(original.y2, clip.y2)};
    if (layer->_clip_area.x1 <= layer->_clip_area.x2 && layer->_clip_area.y1 <= layer->_clip_area.y2) {
        d.recolor = lv_color_hex(0x8368F4);
        lv_draw_image(layer, &d, &source_area);
    }
    layer->_clip_area = original;
    for (unsigned int i = 0; i < PULSE_COUNT; ++i) {
        pulse_t *p = &s->pulses[i];
        uint32_t age = lv_tick_get() - p->start;
        if (!p->used || age >= 1500)
            continue;
        lv_draw_arc_dsc_t ring;
        lv_draw_arc_dsc_init(&ring);
        ring.center = (lv_point_t){a.x1 + p->point.x, a.y1 + p->point.y};
        ring.radius = (uint16_t)(10 + age / 8);
        ring.start_angle = 0;
        ring.end_angle = 360;
        ring.width = 1;
        ring.color = lv_color_hex(0xB781FF);
        ring.opa = (lv_opa_t)(178 * (1500 - age) / 1500);
        lv_draw_arc(layer, &ring);
    }
}
static void tick(lv_timer_t *timer)
{
    motion_t *s = lv_timer_get_user_data(timer);
    if (!lv_obj_is_visible(s->object))
        return;
    if (animated) {
        lv_obj_invalidate(s->object);
        return;
    }
    /* Still field: only the rings, until the last one has faded, and one
     * more time to erase it. */
    lv_area_t a;
    lv_obj_get_coords(s->object, &a);
    for (unsigned int i = 0; i < PULSE_COUNT; ++i) {
        pulse_t *p = &s->pulses[i];
        if (!p->used)
            continue;
        uint32_t age = lv_tick_get() - p->start;
        if (age >= 1500 + 80)
            p->used = false;
        int32_t r = 10 + (int32_t)LV_MIN(age, 1500U) / 8 + 2;
        lv_area_t ring = {a.x1 + p->point.x - r, a.y1 + p->point.y - r, a.x1 + p->point.x + r,
                          a.y1 + p->point.y + r};
        lv_obj_invalidate_area(s->object, &ring);
    }
}
static void event(lv_event_t *e)
{
    motion_t *s = lv_event_get_user_data(e);
    if (!s)
        return;
    if (lv_event_get_code(e) != LV_EVENT_PRESSED && lv_event_get_target(e) != s->object)
        return;
    if (lv_event_get_code(e) == LV_EVENT_DELETE) {
        if (s->timer)
            lv_timer_delete(s->timer);
        lv_image_cache_drop(&s->image);
        lv_free(s->pixels);
        lv_free(s);
    } else if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN)
        draw(e);
    else if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        lv_indev_t *input = lv_indev_active();
        if (!input)
            return;
        pulse_t *p = &s->pulses[s->next_pulse];
        lv_indev_get_point(input, &p->point);
        lv_area_t a;
        lv_obj_get_coords(s->object, &a);
        p->point.x -= a.x1;
        p->point.y -= a.y1;
        p->start = lv_tick_get();
        p->used = true;
        s->next_pulse = (s->next_pulse + 1) % PULSE_COUNT;
    }
}
bool meshcore_motion_attach(lv_obj_t *obj)
{
    if (!obj)
        return false;
    motion_t *s = lv_zalloc(sizeof(*s));
    if (!s)
        return false;
    s->pixels = lv_malloc(FIELD_WIDTH * FIELD_HEIGHT);
    if (!s->pixels) {
        lv_free(s);
        LV_LOG_ERROR("Cannot allocate shared Vector field");
        return false;
    }
    s->object = obj;
    s->epoch = lv_tick_get();
    s->image.header.magic = LV_IMAGE_HEADER_MAGIC;
    s->image.header.cf = LV_COLOR_FORMAT_A8;
    s->image.header.w = FIELD_WIDTH;
    s->image.header.h = FIELD_HEIGHT;
    s->image.header.stride = FIELD_WIDTH;
    s->image.data = s->pixels;
    s->image.data_size = FIELD_WIDTH * FIELD_HEIGHT;
    s->timer = lv_timer_create(tick, 40, s);
    if (!s->timer) {
        lv_free(s->pixels);
        lv_free(s);
        return false;
    }
    if (!lv_obj_add_event_cb(obj, event, LV_EVENT_ALL, s)) {
        lv_timer_delete(s->timer);
        lv_free(s->pixels);
        lv_free(s);
        return false;
    }
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x080811), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return true;
}
static void opacity(void *obj, int32_t value) { lv_obj_set_style_opa_layered(obj, (lv_opa_t)value, 0); }
void meshcore_motion_enter(lv_obj_t *page)
{
    if (!page)
        return;
    lv_anim_delete(page, opacity);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, page);
    lv_anim_set_exec_cb(&a, opacity);
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_duration(&a, 500);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}
