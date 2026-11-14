#include "meshcore_radar.h"
#include "meshcore_ui_common.h"
#include <math.h>
#include "lvgl/src/misc/cache/instance/lv_image_cache.h"

typedef struct {
    uint32_t bearing_ms;
    uint32_t detections;
    uint16_t age_ms;
} radar_echo_t;

typedef struct {
    lv_obj_t * object;
    lv_timer_t * timer;
    meshcore_radar_node_t nodes[MESHCORE_RADAR_MAX_NODES];
    radar_echo_t echoes[MESHCORE_RADAR_MAX_NODES];
    size_t count;
    uint32_t phase_ms;
    uint32_t last_tick;
    uint32_t updates;
    bool vector_style;
    lv_opa_t opacity;
    uint8_t * decor;
    lv_image_dsc_t decor_image;
} radar_state_t;

static const meshcore_radar_node_t demo_nodes[] = {
    {-650, -220}, {-180, 460}, {350, -500}, {520, 210}, {120, -750}
};

static void echo_envelope(const radar_echo_t * echo, meshcore_radar_echo_snapshot_t * output)
{
    *output = (meshcore_radar_echo_snapshot_t){0};
    output->detections = echo->detections;
    output->age_ms = echo->age_ms;
    output->active = echo->age_ms < MESHCORE_RADAR_ECHO_MS;
    output->brightness = 12; /* Almost invisible at rest; no permanent halo. */
    if(output->active) {
        uint32_t remaining = MESHCORE_RADAR_ECHO_MS - echo->age_ms;
        output->brightness = (lv_opa_t)(12U + 243U * remaining * remaining /
            (MESHCORE_RADAR_ECHO_MS * MESHCORE_RADAR_ECHO_MS));
    }
    uint32_t wave_age = LV_MIN(echo->age_ms, MESHCORE_RADAR_WAVE_MS);
    output->wave_progress = (uint16_t)(wave_age * 1000U / MESHCORE_RADAR_WAVE_MS);
    output->wave_opacity = (lv_opa_t)(110U * (MESHCORE_RADAR_WAVE_MS - wave_age) /
                                     MESHCORE_RADAR_WAVE_MS);
}

static void advance_echoes(radar_state_t * state, uint32_t elapsed)
{
    for(size_t i = 0; i < state->count; ++i) {
        radar_echo_t * echo = &state->echoes[i];
        uint32_t distance = (echo->bearing_ms + MESHCORE_RADAR_REVOLUTION_MS -
                             state->phase_ms) % MESHCORE_RADAR_REVOLUTION_MS;
        /* Exclude an already-detected start point, so a hit never retriggers
         * on the following tick. A newly added node under the beam can hit once. */
        if(distance == 0 && echo->detections != 0) distance = MESHCORE_RADAR_REVOLUTION_MS;
        if(elapsed != 0 && elapsed >= distance) {
            uint32_t after_first = elapsed - distance;
            uint32_t hits = 1U + after_first / MESHCORE_RADAR_REVOLUTION_MS;
            echo->detections = UINT32_MAX - echo->detections < hits ? UINT32_MAX : echo->detections + hits;
            echo->age_ms = (uint16_t)LV_MIN(after_first % MESHCORE_RADAR_REVOLUTION_MS,
                                           MESHCORE_RADAR_ECHO_MS);
        }
        else {
            /* Saturating age also handles long delays without overflow. */
            uint32_t remaining = MESHCORE_RADAR_ECHO_MS - echo->age_ms;
            echo->age_ms += (uint16_t)LV_MIN(elapsed, remaining);
        }
    }
}

static lv_point_t polar(lv_point_t center, int32_t radius, int32_t angle)
{
    angle = (angle % 360 + 360) % 360;
    lv_point_t point = {
        center.x + (int32_t)((int64_t)lv_trigo_cos((int16_t)angle) * radius / LV_TRIGO_SIN_MAX),
        center.y + (int32_t)((int64_t)lv_trigo_sin((int16_t)angle) * radius / LV_TRIGO_SIN_MAX)
    };
    return point;
}

static void line(lv_layer_t * layer, radar_state_t * state, lv_point_t a, lv_point_t b, lv_opa_t opacity, int32_t width)
{
    lv_draw_line_dsc_t descriptor;
    lv_draw_line_dsc_init(&descriptor);
    descriptor.p1.x = a.x; descriptor.p1.y = a.y;
    descriptor.p2.x = b.x; descriptor.p2.y = b.y;
    descriptor.color = lv_color_hex(0x9865FF);
    descriptor.opa = (lv_opa_t)((uint32_t)opacity * state->opacity / 255);
    descriptor.width = width;
    lv_draw_line(layer, &descriptor);
}

static void dot(lv_layer_t * layer, radar_state_t * state, lv_point_t point, int32_t radius, lv_opa_t opacity)
{
    lv_draw_rect_dsc_t descriptor;
    lv_draw_rect_dsc_init(&descriptor);
    descriptor.bg_color = lv_color_hex(0x9865FF);
    descriptor.bg_opa = (lv_opa_t)((uint32_t)opacity * state->opacity / 255);
    descriptor.radius = LV_RADIUS_CIRCLE;
    lv_area_t area = {point.x - radius, point.y - radius, point.x + radius, point.y + radius};
    lv_draw_rect(layer, &descriptor, &area);
}

static void draw_radar(lv_obj_t * object, radar_state_t * state, lv_layer_t * layer)
{
    lv_area_t area;
    lv_obj_get_content_coords(object, &area);
    int32_t width = lv_area_get_width(&area), height = lv_area_get_height(&area);
    int32_t radius = LV_MIN(LV_MIN(width, height) / 2 - 18, 32000);
    if(radius < 12 || layer == NULL) return;
    lv_point_t center = {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
    int32_t angle = (int32_t)(state->phase_ms * 360U / MESHCORE_RADAR_REVOLUTION_MS);

    /* Four quiet rings, crosshair and clock-like geometry, all stack descriptors. */
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.center = center;
    ring.color = lv_color_hex(0x9865FF);
    ring.width = 1;
    ring.start_angle = 0; ring.end_angle = 360;
    if(state->vector_style) {
        lv_draw_image_dsc_t d;lv_draw_image_dsc_init(&d);
        d.src=&state->decor_image;d.recolor=lv_color_hex(0x9868FF);d.recolor_opa=255;
        d.opa=state->opacity;d.scale_x=radius*256/118;d.scale_y=d.scale_x;
        d.pivot=(lv_point_t){0,0};d.antialias=true;
        int32_t offset=128*d.scale_x/256;
        lv_area_t bounds={center.x-offset,center.y-offset,center.x-offset+255,center.y-offset+255};
        lv_draw_image(layer,&d,&bounds);
    }
    else {
        for(int32_t i=1;i<=4;++i) {
            ring.radius=(uint16_t)(radius*i/4);ring.opa=(lv_opa_t)((uint32_t)(i==4?110:45)*state->opacity/255);lv_draw_arc(layer,&ring);
        }
        for(int32_t a=0;a<360;a+=15) line(layer, state,polar(center,radius+5,a),polar(center,radius+(a%90==0?12:8),a),100,1);
    }
    line(layer, state,polar(center,radius,0),polar(center,radius,180),38,1);
    line(layer, state,polar(center,radius,90),polar(center,radius,270),38,1);

    /* Discrete decay behind a brighter leading ray, without textures or shadows. */
    static const lv_opa_t trail[] = {60, 48, 36, 26, 18, 12, 7, 4};
    for(size_t slice = 0; slice < sizeof(trail) / sizeof(trail[0]); ++slice) {
        lv_draw_triangle_dsc_t triangle;
        lv_draw_triangle_dsc_init(&triangle);
        lv_point_t a = polar(center, radius - 2, angle - 4 * (int32_t)slice);
        lv_point_t b = polar(center, radius - 2, angle - 4 * (int32_t)(slice + 1));
        triangle.p[0].x = center.x; triangle.p[0].y = center.y;
        triangle.p[1].x = a.x; triangle.p[1].y = a.y;
        triangle.p[2].x = b.x; triangle.p[2].y = b.y;
        triangle.color = lv_color_hex(0x9865FF);
        triangle.opa = (lv_opa_t)((uint32_t)trail[slice]*state->opacity/255);
        lv_draw_triangle(layer, &triangle);
    }
    line(layer, state, center, polar(center, radius - 2, angle), 28, 5);
    line(layer, state, center, polar(center, radius - 2, angle), 245, 2);
    for(size_t i = 0; i < state->count; ++i) {
        lv_point_t point = {center.x + state->nodes[i].x * radius / 1000,
                            center.y + state->nodes[i].y * radius / 1000};
        meshcore_radar_echo_snapshot_t echo;
        echo_envelope(&state->echoes[i], &echo);
        if(echo.wave_opacity != LV_OPA_TRANSP) {
            lv_draw_arc_dsc_t wave;
            lv_draw_arc_dsc_init(&wave);
            wave.center = point;
            wave.color = lv_color_hex(0x9865FF);
            wave.start_angle = 0; wave.end_angle = 360;
            wave.width = 1;
            wave.opa = (lv_opa_t)((uint32_t)echo.wave_opacity*state->opacity/255);
            /* Smaller waves on compact layouts; keep the entire ring inside
             * the object even if an input node lies on the disc's edge. */
            int32_t limit = 4 + LV_CLAMP(8, radius / 10, 24);
            limit = LV_MIN(limit, LV_MIN(point.x - area.x1, area.x2 - point.x) - 1);
            limit = LV_MIN(limit, LV_MIN(point.y - area.y1, area.y2 - point.y) - 1);
            if(limit > 3) {
                wave.radius = (uint16_t)(3 + (limit - 3) * echo.wave_progress / 1000);
                lv_draw_arc(layer, &wave);
            }
        }
        if(echo.active) dot(layer, state, point, 7, (lv_opa_t)(echo.brightness / 6));
        dot(layer, state, point, echo.active ? 3 : 2, echo.brightness);
    }
    dot(layer, state, center, 2, 100);
}

static void tick(lv_timer_t * timer)
{
    radar_state_t * state = lv_timer_get_user_data(timer);
    if(state == NULL) return;
    if(!lv_obj_is_visible(state->object)) {
        lv_timer_pause(timer);
        return;
    }
    uint32_t now = lv_tick_get();
    uint32_t elapsed = now - state->last_tick;
    state->last_tick = now;
    advance_echoes(state, elapsed);
    state->phase_ms = (state->phase_ms + elapsed % MESHCORE_RADAR_REVOLUTION_MS) %
                      MESHCORE_RADAR_REVOLUTION_MS;
    ++state->updates;
    /* Only the radar's bounds are invalidated, not the header, sidebar or tabs. */
    lv_obj_invalidate(state->object);
}

static void radar_event(lv_event_t * event)
{
    lv_obj_t * object = lv_event_get_current_target(event);
    if(lv_event_get_target(event) != object) return;
    radar_state_t * state = lv_obj_get_user_data(object);
    if(state == NULL) return;
    if(lv_event_get_code(event) == LV_EVENT_DELETE) {
        lv_obj_set_user_data(object, NULL);
        lv_timer_delete(state->timer);
        if(state->decor) {lv_image_cache_drop(&state->decor_image);lv_free(state->decor);}
        state->timer = NULL;
        state->object = NULL;
        lv_free(state);
    }
    else if(lv_event_get_code(event) == LV_EVENT_DRAW_MAIN) {
        draw_radar(object, state, lv_event_get_layer(event));
    }
}

lv_obj_t * meshcore_radar_create(lv_obj_t * parent)
{
    if(parent == NULL) {
        LV_LOG_ERROR("Radar requires a live parent");
        return NULL;
    }
    lv_obj_t * object = meshcore_ui_panel(parent);
    if(object == NULL) return NULL;
    radar_state_t * state = lv_zalloc(sizeof(*state));
    if(state == NULL) {
        LV_LOG_ERROR("Cannot allocate radar state");
        lv_obj_delete(object);
        return NULL;
    }
    state->object = object;
    state->opacity = 255;
    lv_obj_set_user_data(object, state);
    if(lv_obj_add_event_cb(object, radar_event, LV_EVENT_ALL, NULL) == NULL) {
        lv_obj_set_user_data(object, NULL);
        lv_free(state);
        lv_obj_delete(object);
        LV_LOG_ERROR("Cannot register radar lifetime callback");
        return NULL;
    }
    state->timer = lv_timer_create(tick, MESHCORE_RADAR_PERIOD_MS, state);
    if(state->timer == NULL) {
        LV_LOG_ERROR("Cannot allocate radar timer");
        lv_obj_delete(object);
        return NULL;
    }
    lv_timer_pause(state->timer);
    if(!meshcore_radar_set_nodes(object, demo_nodes, sizeof(demo_nodes) / sizeof(demo_nodes[0]))) {
        lv_obj_delete(object);
        return NULL;
    }
    return object;
}

void meshcore_radar_set_active(lv_obj_t * object, bool active)
{
    if(object == NULL) return;
    radar_state_t * state = lv_obj_get_user_data(object);
    if(state == NULL || state->timer == NULL) return;
    if(!active) lv_timer_pause(state->timer);
    else if(lv_timer_get_paused(state->timer)) {
        state->last_tick = lv_tick_get();
        lv_timer_reset(state->timer);
        lv_timer_resume(state->timer);
    }
}

bool meshcore_radar_set_nodes(lv_obj_t * object, const meshcore_radar_node_t * nodes, size_t count)
{
    if(object == NULL || count > MESHCORE_RADAR_MAX_NODES || (count != 0 && nodes == NULL)) return false;
    radar_state_t * state = lv_obj_get_user_data(object);
    if(state == NULL) return false;
    for(size_t i = 0; i < count; ++i) {
        int32_t x = nodes[i].x, y = nodes[i].y;
        if(x < -1000 || x > 1000 || y < -1000 || y > 1000 || x*x + y*y > 1000000) {
            LV_LOG_WARN("Invalid illustrative radar position");
            return false;
        }
    }
    if(count != 0) lv_memcpy(state->nodes, nodes, count * sizeof(*nodes));
    for(size_t i = 0; i < count; ++i) {
        /* LVGL's integer atan2 takes (y,x) for our clockwise screen bearings.
         * The centre is handled explicitly: atan2(0,0) is undefined. */
        uint32_t bearing = (nodes[i].x == 0 && nodes[i].y == 0) ? 0 :
                            lv_atan2(nodes[i].y, nodes[i].x) % 360U;
        state->echoes[i] = (radar_echo_t){
            .bearing_ms = bearing * MESHCORE_RADAR_REVOLUTION_MS / 360U,
            .detections = 0,
            .age_ms = MESHCORE_RADAR_ECHO_MS
        };
    }
    state->count = count;
    lv_obj_invalidate(object);
    return true;
}

bool meshcore_radar_echo_snapshot(lv_obj_t * object, size_t index,
                                  meshcore_radar_echo_snapshot_t * output)
{
    if(object == NULL || output == NULL) return false;
    radar_state_t * state = lv_obj_get_user_data(object);
    if(state == NULL || index >= state->count) return false;
    echo_envelope(&state->echoes[index], output);
    return true;
}

bool meshcore_radar_snapshot(lv_obj_t * object, meshcore_radar_snapshot_t * output)
{
    if(object == NULL || output == NULL) return false;
    radar_state_t * state = lv_obj_get_user_data(object);
    if(state == NULL || state->timer == NULL) return false;
    output->node_count = state->count;
    output->updates = state->updates;
    output->angle_tenths = (uint16_t)(state->phase_ms * 3600U / MESHCORE_RADAR_REVOLUTION_MS);
    output->running = !lv_timer_get_paused(state->timer);
    return true;
}

static void decor_dot(uint8_t * pixels,float x,float y,float radius,lv_opa_t opacity)
{
    int32_t ix=(int32_t)x,iy=(int32_t)y;
    for(int32_t yy=iy-1;yy<=iy+1;++yy) {
        for(int32_t xx=ix-1;xx<=ix+1;++xx) {
            if(xx<0 || xx>=256 || yy<0 || yy>=256) continue;
            float dx=xx-x,dy=yy-y;
            float coverage=fmaxf(0,fminf(1,radius+.5f-sqrtf(dx*dx+dy*dy)));
            uint8_t value=(uint8_t)(opacity*coverage);
            pixels[yy*256+xx]=LV_MAX(pixels[yy*256+xx],value);
        }
    }
}
bool meshcore_radar_set_vector_style(lv_obj_t * radar,bool enabled)
{
    if(!radar) return false;
    radar_state_t * s=lv_obj_get_user_data(radar);if(!s) return false;
    if(enabled && !s->decor) {
        s->decor=lv_zalloc(256U*256U);
        if(!s->decor) {LV_LOG_ERROR("Cannot allocate Vector radar decoration");return false;}
        for(int32_t i=1;i<=3;++i) {
            float r=118*(i==1?.38f:i==2?.68f:1);
            for(int32_t a=0;a<360;a+=4) {
                float angle=a*.0174532925f;
                decor_dot(s->decor,128+r*cosf(angle),128+r*sinf(angle),.55f,i==3?45:80);
            }
        }
        for(int32_t k=0;k<270;++k) {
            float a=k*2.39996f,r=(11+sqrtf((float)k/270)*120)*118/125;
            decor_dot(s->decor,128+r*cosf(a),128+r*sinf(a),k%7==0?1.2f:.7f,(lv_opa_t)(20+(k%13)*8));
        }
        s->decor_image.header.magic=LV_IMAGE_HEADER_MAGIC;s->decor_image.header.cf=LV_COLOR_FORMAT_A8;
        s->decor_image.header.w=256;s->decor_image.header.h=256;s->decor_image.header.stride=256;
        s->decor_image.data=s->decor;s->decor_image.data_size=256U*256U;
    }
    s->vector_style=enabled;lv_obj_invalidate(radar);return true;
}

void meshcore_radar_set_opacity(lv_obj_t * radar,lv_opa_t opacity)
{
    if(!radar) return;
    radar_state_t * s=lv_obj_get_user_data(radar);if(!s || s->opacity==opacity) return;
    s->opacity=opacity;lv_obj_invalidate(radar);
}
