/* Options › Storage › Content (0.9.19): measured in a thread when shown, the
 * free space of the card, CONFIRM before a clean-up, the map cache emptied
 * (the quota kept), buttons off when nothing is left, no storage at all,
 * at 1280 x 720 and 320 x 480. */
#define _POSIX_C_SOURCE 200809L
#include "ui_test_helpers.h"
#include "app/meshcore_storage.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_storage_view.h"
#include <stdlib.h>
#include <time.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }
static char root[256];

static void put(const char *rel, size_t bytes)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    static unsigned char data[2048];
    memset(data, 'x', bytes);
    CHECK(meshcore_storage_write_atomic(path, data, bytes));
}

static bool exists(const char *rel)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", root, rel);
    return meshcore_storage_is_file(path) || meshcore_storage_is_dir(path);
}

static bool card_space(meshcore_device_memory_t *out)
{
    out->card.total = 64ULL * 1024U * 1024U * 1024U;
    out->card.free = 60ULL * 1024U * 1024U * 1024U;
    return true;
}

/* Polls until the walk is over (it runs in its own thread). */
static void settle(lv_obj_t *view, meshcore_storage_view_snapshot_t *s)
{
    for (int i = 0; i < 500; ++i) {
        meshcore_storage_view_poll(view);
        CHECK(meshcore_storage_view_snapshot(view, s));
        if (!s->measuring && s->measured)
            return;
        struct timespec t = {0, 10 * 1000 * 1000};
        nanosleep(&t, NULL);
    }
    CHECK(false);
}

static void run(int32_t w, int32_t h, bool compact)
{
    lv_display_t *display = lv_display_create(w, h);
    CHECK(display);
    lv_obj_t *column = lv_obj_create(lv_display_get_screen_active(display));
    lv_obj_set_size(column, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *view = meshcore_storage_view_create(column, compact);
    CHECK(view && lv_obj_get_parent(view) == column);
    meshcore_storage_view_snapshot_t s;
    lv_obj_update_layout(column);
    settle(view, &s);
    CHECK(s.usage.files[MESHCORE_USAGE_MAP_CACHE] == 3 && s.usage.files[MESHCORE_USAGE_LOGS] == 1 &&
          s.usage.files[MESHCORE_USAGE_BACKUPS] == 2 && s.usage.files[MESHCORE_USAGE_HISTORY] == 1);
    CHECK(strcmp(s.value[MESHCORE_USAGE_LOGS], "1 KB, 1 file") == 0);
    CHECK(strcmp(s.value[MESHCORE_USAGE_MAPS], "empty") == 0);
    CHECK(strstr(s.summary, "microSD: CORE5 uses") != NULL && strstr(s.summary, "60.0 GB free of 64.0 GB") != NULL);
    /* Offered for three kinds only. */
    CHECK(s.clean[MESHCORE_USAGE_MAP_CACHE] && s.clean[MESHCORE_USAGE_LOGS] && s.clean[MESHCORE_USAGE_BACKUPS]);
    CHECK(!s.clean[MESHCORE_USAGE_HISTORY] && !s.clean[MESHCORE_USAGE_MAPS] && !s.clean[MESHCORE_USAGE_SETTINGS]);
    lv_obj_update_layout(column);
    check_inside(s.clean[MESHCORE_USAGE_BACKUPS], view);
    check_inside(s.again, view);

    /* EMPTY asks CONFIRM first; nothing goes on the first touch. */
    lv_obj_t *empty = s.clean[MESHCORE_USAGE_MAP_CACHE];
    lv_obj_send_event(empty, LV_EVENT_CLICKED, NULL);
    CHECK(find_text(empty, "CONFIRM") != NULL && exists("core5/cache/carto/dark_all/5/16/11.png"));
    lv_obj_send_event(empty, LV_EVENT_CLICKED, NULL);
    settle(view, &s);
    CHECK(!exists("core5/cache/carto/dark_all") && !exists("core5/cache/osm/standard") &&
          exists("core5/cache/geoapify/quota.txt"));
    CHECK(strcmp(s.status, "Map cache: done.") == 0 && s.usage.files[MESHCORE_USAGE_MAP_CACHE] == 1);
    /* The confirmation lapses after 4 s. */
    lv_obj_t *logs = s.clean[MESHCORE_USAGE_LOGS];
    lv_obj_send_event(logs, LV_EVENT_CLICKED, NULL);
    now += 4500;
    meshcore_storage_view_poll(view);
    CHECK(find_text(logs, "ERASE") != NULL);
    lv_obj_send_event(logs, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(logs, LV_EVENT_CLICKED, NULL);
    settle(view, &s);
    CHECK(!exists("core5/logs/core5-log-001.txt") && lv_obj_has_state(logs, LV_STATE_DISABLED));
    /* Backups: the newest stays, then nothing more to do. */
    lv_obj_t *backups = s.clean[MESHCORE_USAGE_BACKUPS];
    lv_obj_send_event(backups, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(backups, LV_EVENT_CLICKED, NULL);
    settle(view, &s);
    CHECK(!exists("core5/backup/core5-backup-001.txt") && exists("core5/backup/core5-backup-002.txt"));
    CHECK(lv_obj_has_state(backups, LV_STATE_DISABLED));
    CHECK(exists("core5/history/k0102030405aa.bin")); /* never from here */
    /* MEASURE AGAIN sees a new file. */
    put("core5/logs/core5-log-002.txt", 1000);
    lv_obj_send_event(s.again, LV_EVENT_CLICKED, NULL);
    settle(view, &s);
    CHECK(s.usage.files[MESHCORE_USAGE_LOGS] == 1 && !lv_obj_has_state(logs, LV_STATE_DISABLED));
    lv_obj_delete(view);
    lv_obj_delete(column);
    lv_display_delete(display);
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(clock_now);
    snprintf(root, sizeof(root), "/tmp/core5-view-XXXXXX");
    CHECK(mkdtemp(root) != NULL);
    CHECK(meshcore_storage_view_create(NULL, false) == NULL);
    meshcore_device_set_memory_hook(card_space);
    for (int pass = 0; pass < 2; ++pass) {
        char core5[300];
        snprintf(core5, sizeof(core5), "%s/core5", root);
        CHECK(meshcore_storage_remove_tree(core5) || !exists("core5"));
        put("core5/cache/carto/dark_all/5/16/11.png", 1000);
        put("core5/cache/osm/standard/7/64/45.png", 500);
        put("core5/cache/geoapify/quota.txt", 10);
        put("core5/history/k0102030405aa.bin", 2000);
        put("core5/logs/core5-log-001.txt", 1500);
        put("core5/backup/core5-backup-001.txt", 200);
        put("core5/backup/core5-backup-002.txt", 210);
        meshcore_device_set_storage(root);
        if (pass == 0)
            run(1280, 720, false);
        else
            run(320, 480, true);
    }
    /* No storage at all: said, and nothing to press. */
    meshcore_device_set_storage(NULL);
    lv_display_t *display = lv_display_create(1280, 720);
    lv_obj_t *view = meshcore_storage_view_create(lv_display_get_screen_active(display), false);
    meshcore_storage_view_snapshot_t s;
    meshcore_storage_view_poll(view);
    CHECK(meshcore_storage_view_snapshot(view, &s) && !s.measuring && !s.measured);
    CHECK(strstr(s.summary, "nothing is kept") != NULL && lv_obj_has_state(s.again, LV_STATE_DISABLED) &&
          lv_obj_has_state(s.clean[MESHCORE_USAGE_LOGS], LV_STATE_DISABLED));
    lv_obj_delete(view);
    lv_display_delete(display);
    meshcore_device_set_memory_hook(NULL);
    CHECK(meshcore_storage_remove_tree(root));
    lv_deinit();
    return 0;
}
