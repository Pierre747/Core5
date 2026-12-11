#include "meshcore_gps_link.h"
#include "app/meshcore_gps.h"
#include "app/meshcore_geo_filter.h"
#include "app/meshcore_trace.h"
#include "meshcore_map.h"
#include "lvgl/lvgl.h"

#define POLL_MS 500U
#define TIME_EVERY_MS 60000U

static lv_timer_t *timer;
static uint32_t seen_serial, last_time_ms;
static bool fix_given, time_given;
static meshcore_geo_filter_t steady; /* what the map shows: no wander while still */
static const char *hint;
static void (*time_hook)(int64_t);

static meshcore_gps_link_state_t state_of(const meshcore_gps_snapshot_t *g, uint32_t now)
{
    if (!g->present)
        return MESHCORE_GPS_LINK_ABSENT;
    if (lv_tick_diff(now, g->last_sentence_ms) > MESHCORE_GPS_LINK_LOST_MS)
        return MESHCORE_GPS_LINK_SILENT;
    if (g->fix.valid && lv_tick_diff(now, g->last_fix_ms) <= MESHCORE_GPS_LINK_LOST_MS)
        return MESHCORE_GPS_LINK_FIX;
    return MESHCORE_GPS_LINK_SEARCHING;
}

void meshcore_gps_link_status(meshcore_gps_link_status_t *out)
{
    if (out == NULL)
        return;
    meshcore_gps_snapshot_t g;
    meshcore_gps_snapshot(&g);
    out->state = state_of(&g, lv_tick_get());
    out->point = g.fix.point;
    out->satellites = g.fix.satellites;
    out->in_view = meshcore_nmea_in_view(&g.fix);
    out->hdop = g.fix.hdop;
    out->has_time = g.fix.has_time && out->state != MESHCORE_GPS_LINK_ABSENT && out->state != MESHCORE_GPS_LINK_SILENT;
    out->hour = g.fix.hour;
    out->minute = g.fix.minute;
    out->second = g.fix.second;
    out->sentences = g.sentences;
    out->rejected = g.rejected;
}

void meshcore_gps_link_poll(void)
{
    meshcore_gps_snapshot_t g;
    meshcore_gps_snapshot(&g);
    uint32_t now = lv_tick_get();
    meshcore_gps_link_state_t st = state_of(&g, now);
    if (st == MESHCORE_GPS_LINK_FIX) {
        if (!fix_given)
            meshcore_geo_filter_reset(&steady); /* a new fix after a loss starts afresh */
        meshcore_geo_point_t shown;
        if (g.serial != seen_serial || !fix_given) {
            float speed = g.fix.has_motion ? g.fix.speed_kmh : -1.0f;
            if (meshcore_geo_filter_feed(&steady, g.fix.point, g.fix.hdop, speed, &shown))
                meshcore_map_set_position(shown, true);
        }
        if (!fix_given)
            meshcore_trace("gps", "GPS : fix avec %u satellites", (unsigned int)g.fix.satellites);
        fix_given = true;
    } else if (fix_given) {
        fix_given = false;
        meshcore_map_gps_lost();
        meshcore_trace("gps", "%s", st == MESHCORE_GPS_LINK_SILENT ? "GPS : module muet" : "GPS : fix perdu");
    }
    seen_serial = g.serial;
    if (time_hook != NULL && g.fix.has_time && st != MESHCORE_GPS_LINK_ABSENT && st != MESHCORE_GPS_LINK_SILENT &&
        (!time_given || lv_tick_diff(now, last_time_ms) >= TIME_EVERY_MS)) {
        int64_t epoch = meshcore_nmea_epoch(&g.fix);
        if (epoch > 0) {
            time_given = true;
            last_time_ms = now;
            time_hook(epoch);
        }
    }
}

static void tick(lv_timer_t *t)
{
    (void)t;
    meshcore_gps_link_poll();
}

bool meshcore_gps_link_start(void)
{
    if (timer != NULL)
        return true;
    timer = lv_timer_create(tick, POLL_MS, NULL);
    return timer != NULL;
}

void meshcore_gps_link_stop(void)
{
    if (timer != NULL)
        lv_timer_delete(timer);
    timer = NULL;
    fix_given = time_given = false;
    seen_serial = 0;
}

void meshcore_gps_link_set_hint(const char *h) { hint = h; }
const char *meshcore_gps_link_hint(void) { return hint; }
void meshcore_gps_link_set_time_hook(void (*hook)(int64_t epoch)) { time_hook = hook; }
