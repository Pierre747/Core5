#include "meshcore_storage_view.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_trace.h"
#include "meshcore_device.h"
#include "meshcore_form.h"
#include "meshcore_map.h"
#include "meshcore_memory_view.h"
#include <stdio.h>
#include <string.h>

#define TICK_MS 500U
#define CONFIRM_MS 4000U
#define NOTE 0x81758E
#define VALUE 0xCBB8EA

/* The page names, translated here (the module keeps English for the log). */
static const char *const names[MESHCORE_USAGE_COUNT] = {
    N_("Map cache"), N_("Permanent maps"), N_("Message history"), N_("Logs"),
    N_("Backups"),   N_("Languages"),      N_("Settings and keys"),
};
static const char *const actions[MESHCORE_USAGE_COUNT] = {
    N_("EMPTY"), NULL, NULL, N_("ERASE"), N_("KEEP THE LATEST"), NULL, NULL,
};

typedef struct {
    lv_obj_t *section, *summary, *status, *again;
    lv_obj_t *value[MESHCORE_USAGE_COUNT], *clean[MESHCORE_USAGE_COUNT];
    uint32_t armed_at[MESHCORE_USAGE_COUNT];
    lv_timer_t *timer;
    bool measuring, measured, compact;
    unsigned int generation; /* of the card, at the last measure */
    meshcore_usage_t usage;
} view_t;

static meshcore_usage_job_t job; /* one view at a time: one thread */
static bool job_ready;

static view_t *state(lv_obj_t *view) { return view != NULL ? lv_obj_get_user_data(view) : NULL; }

static void deleted(lv_event_t *e)
{
    lv_obj_t *root = lv_event_get_current_target(e);
    view_t *v = state(root);
    if (v != NULL && v->timer != NULL)
        lv_timer_delete(v->timer);
    lv_obj_set_user_data(root, NULL);
    lv_free(v);
    /* A walk under way stops between two files; its thread is waited for. */
    if (job_ready)
        meshcore_usage_job_deinit(&job);
    job_ready = false;
}

static void set_label(lv_obj_t *label, const char *text)
{
    if (label != NULL && strcmp(lv_label_get_text(label), text) != 0)
        lv_label_set_text(label, text);
}

static void value_text(const view_t *v, unsigned int k, char *out, size_t size)
{
    if (!v->measured) {
        snprintf(out, size, "%s", "…");
        return;
    }
    char amount[24];
    if (v->usage.bytes[k] < 1024U) /* "0 KB" for a few bytes read as nothing */
        snprintf(amount, sizeof(amount), "%s", _("under 1 KB"));
    else
        meshcore_memory_view_size(v->usage.bytes[k], amount, sizeof(amount));
    unsigned int files = v->usage.files[k];
    if (files == 0)
        snprintf(out, size, "%s", _("empty"));
    else
        snprintf(out, size, files > 1 ? _("%s, %u files") : _("%s, %u file"), amount, files);
}

/* Where, how much CORE5 takes, what is left. */
static void summary_text(const view_t *v, char *out, size_t size)
{
    const char *root = meshcore_device_storage();
    bool internal = meshcore_device_storage_internal();
    if (root == NULL || root[0] == '\0') {
        snprintf(out, size, "%s", _("No microSD and no internal storage: nothing is kept."));
        return;
    }
    uint64_t used = 0;
    for (unsigned int k = 0; k < MESHCORE_USAGE_COUNT; ++k)
        used += v->usage.bytes[k];
    char core5[24] = "…", free_text[24], total_text[24];
    if (v->measured)
        meshcore_memory_view_size(used, core5, sizeof(core5));
    meshcore_device_memory_t mem;
    meshcore_device_memory(&mem);
    const meshcore_space_t *space = internal ? &mem.flash : &mem.card;
    const char *where = internal ? _("Tab5 memory (no microSD)") : _("microSD");
    if (space->total != 0) {
        meshcore_memory_view_size(space->free, free_text, sizeof(free_text));
        meshcore_memory_view_size(space->total, total_text, sizeof(total_text));
        snprintf(out, size, _("%s: CORE5 uses %s%s; %s free of %s."), where, core5,
                 v->usage.partial ? _(" (at least)") : "", free_text, total_text);
    } else {
        snprintf(out, size, _("%s: CORE5 uses %s%s."), where, core5, v->usage.partial ? _(" (at least)") : "");
    }
}

static void refresh(view_t *v)
{
    char line[MESHCORE_STORAGE_VIEW_LINE];
    summary_text(v, line, sizeof(line));
    set_label(v->summary, line);
    bool any = meshcore_device_storage()[0] != '\0';
    for (unsigned int k = 0; k < MESHCORE_USAGE_COUNT; ++k) {
        value_text(v, k, line, sizeof(line));
        set_label(v->value[k], line);
        if (v->clean[k] == NULL)
            continue;
        bool armed = meshcore_form_armed(v->armed_at[k], CONFIRM_MS);
        if (!armed)
            v->armed_at[k] = 0;
        meshcore_form_set_button(v->clean[k], armed ? _("CONFIRM") : _(actions[k]));
        bool nothing = v->measured && v->usage.files[k] == 0;
        /* The newest backup always stays: one alone leaves nothing to do. */
        if (k == MESHCORE_USAGE_BACKUPS)
            nothing = v->measured && v->usage.files[k] <= 1;
        lv_obj_set_state(v->clean[k], LV_STATE_DISABLED, !any || v->measuring || nothing);
    }
    meshcore_form_set_button(v->again, v->measuring ? _("MEASURING…") : _("MEASURE AGAIN"));
    lv_obj_set_state(v->again, LV_STATE_DISABLED, !any || v->measuring);
}

static void start(view_t *v, bool clean, meshcore_usage_kind_t kind)
{
    const char *root = meshcore_device_storage();
    if (root == NULL || root[0] == '\0' || v->measuring)
        return;
    if (!job_ready)
        job_ready = meshcore_usage_job_init(&job);
    if (job_ready && meshcore_usage_job_start(&job, root, clean, kind)) {
        v->measuring = true;
        v->generation = meshcore_device_card_generation();
        if (clean)
            meshcore_notice("storage", "%s: clean-up started", meshcore_usage_name(kind));
    } else if (clean) {
        meshcore_form_set(v->status, _("Busy: try again in a moment."));
    }
    refresh(v);
}

void meshcore_storage_view_poll(lv_obj_t *view)
{
    view_t *v = state(view);
    if (v == NULL)
        return;
    if (v->measuring && job_ready) {
        meshcore_usage_result_t r = meshcore_usage_job_result(&job);
        if (r.state == MESHCORE_USAGE_DONE) {
            v->measuring = false;
            v->measured = r.scan_ok;
            v->usage = r.usage;
            if (r.cleaned) {
                char line[MESHCORE_STORAGE_VIEW_LINE];
                snprintf(line, sizeof(line), r.clean_ok ? _("%s: done.") : _("%s: some files could not be removed."),
                         _(names[r.kind]));
                meshcore_form_set(v->status, line);
                meshcore_notice("storage", "%s: clean-up %s", meshcore_usage_name(r.kind), r.clean_ok ? "done" : "incomplete");
                if (r.kind == MESHCORE_USAGE_MAP_CACHE)
                    meshcore_map_cache_cleared();
            }
        }
    }
    /* Measured when it comes into view, and again after a card change. */
    bool shown = lv_obj_is_visible(v->section);
    if (shown && !v->measuring && (!v->measured || v->generation != meshcore_device_card_generation()))
        start(v, false, MESHCORE_USAGE_COUNT);
    if (shown)
        refresh(v);
}

static void tick(lv_timer_t *timer) { meshcore_storage_view_poll(lv_timer_get_user_data(timer)); }

static void clicked(lv_event_t *e)
{
    view_t *v = lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_current_target(e);
    if (t == v->again) {
        meshcore_form_set(v->status, "");
        start(v, false, MESHCORE_USAGE_COUNT);
        return;
    }
    for (unsigned int k = 0; k < MESHCORE_USAGE_COUNT; ++k) {
        if (t != v->clean[k])
            continue;
        if (!meshcore_form_armed(v->armed_at[k], CONFIRM_MS)) {
            v->armed_at[k] = meshcore_form_arm(); /* a second touch within 4 s confirms */
            refresh(v);
        } else {
            v->armed_at[k] = 0;
            meshcore_form_set(v->status, "");
            start(v, true, (meshcore_usage_kind_t)k);
        }
    }
}

lv_obj_t *meshcore_storage_view_create(lv_obj_t *column, bool compact)
{
    if (column == NULL)
        return NULL;
    view_t *v = lv_zalloc(sizeof(*v));
    if (v == NULL)
        return NULL;
    v->compact = compact;
    bool c = compact;
    v->section = meshcore_form_section(column, _("Content"), c);
    if (v->section == NULL || lv_obj_add_event_cb(v->section, deleted, LV_EVENT_DELETE, v) == NULL) {
        if (v->section != NULL)
            lv_obj_delete(v->section);
        lv_free(v);
        return NULL;
    }
    lv_obj_set_user_data(v->section, v);
    bool ok = (v->summary = meshcore_form_text(v->section, "", false, VALUE, true, c)) != NULL &&
              meshcore_form_text(v->section,
                                 _("What CORE5 keeps, by kind. Permanent maps, the message history and the settings are "
                                   "never erased from here."),
                                 true, NOTE, true, c) != NULL;
    for (unsigned int k = 0; ok && k < MESHCORE_USAGE_COUNT; ++k) {
        lv_obj_t *row = meshcore_form_row(v->section, c);
        if (row != NULL && !c) { /* one line, the same height with or without a button */
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_height(row, 46);
        }
        lv_obj_t *name = row != NULL ? meshcore_form_text(row, _(names[k]), false, 0xF0E8FF, false, c) : NULL;
        ok = name != NULL && (v->value[k] = meshcore_form_text(row, "…", true, VALUE, false, c)) != NULL;
        if (ok) {
            lv_obj_set_width(name, c ? lv_pct(100) : 260);
            lv_obj_set_flex_grow(v->value[k], 1);
        }
        if (ok && actions[k] != NULL)
            ok = (v->clean[k] = meshcore_form_button(row, _(actions[k]), false, c, clicked, v)) != NULL;
    }
    lv_obj_t *row = ok ? meshcore_form_row(v->section, c) : NULL;
    ok = ok && row != NULL && (v->again = meshcore_form_button(row, _("MEASURE AGAIN"), true, c, clicked, v)) != NULL &&
         (v->status = meshcore_form_text(v->section, "", true, VALUE, true, c)) != NULL &&
         (v->timer = lv_timer_create(tick, TICK_MS, v->section)) != NULL;
    if (!ok) {
        lv_obj_delete(v->section); /* frees v */
        return NULL;
    }
    refresh(v);
    return v->section;
}

bool meshcore_storage_view_snapshot(lv_obj_t *view, meshcore_storage_view_snapshot_t *out)
{
    view_t *v = state(view);
    if (v == NULL || out == NULL)
        return false;
    memset(out, 0, sizeof(*out));
    out->measuring = v->measuring;
    out->measured = v->measured;
    out->usage = v->usage;
    out->again = v->again;
    snprintf(out->summary, sizeof(out->summary), "%s", lv_label_get_text(v->summary));
    snprintf(out->status, sizeof(out->status), "%s", lv_label_get_text(v->status));
    for (unsigned int k = 0; k < MESHCORE_USAGE_COUNT; ++k) {
        snprintf(out->value[k], sizeof(out->value[k]), "%s", lv_label_get_text(v->value[k]));
        out->clean[k] = v->clean[k];
    }
    return true;
}
