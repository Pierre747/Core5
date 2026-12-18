#include "meshcore_battery_log.h"
#include "meshcore_i18n.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EPOCH_2026 1767225600LL /* 1 January 2026: before, the date is not known */
#define RATE_WINDOW_S (3 * 3600)
#define RATE_MIN_SPAN_S (30 * 60)
#define RATE_MIN_DROP 2
#define STALE_S (15 * 60)
#define LEFT_MAX_MIN (99 * 60)

void meshcore_battery_log_init(meshcore_battery_log_t *log)
{
    if (log != NULL)
        memset(log, 0, sizeof(*log));
}

size_t meshcore_battery_log_count(const meshcore_battery_log_t *log) { return log != NULL ? log->count : 0; }

const meshcore_battery_sample_t *meshcore_battery_log_at(const meshcore_battery_log_t *log, size_t i)
{
    if (log == NULL || i >= log->count)
        return NULL;
    return &log->samples[(log->start + i) % MESHCORE_BATTERY_LOG_SAMPLES];
}

static void push(meshcore_battery_log_t *log, const meshcore_battery_sample_t *s)
{
    if (log->count == MESHCORE_BATTERY_LOG_SAMPLES) { /* full: the oldest goes */
        log->start = (log->start + 1) % MESHCORE_BATTERY_LOG_SAMPLES;
        --log->count;
    }
    log->samples[(log->start + log->count) % MESHCORE_BATTERY_LOG_SAMPLES] = *s;
    ++log->count;
}

bool meshcore_battery_log_offer(meshcore_battery_log_t *log, int64_t epoch, uint8_t level, bool charging,
                                bool external)
{
    if (log == NULL || epoch < EPOCH_2026)
        return false;
    if (level > 100)
        level = 100;
    const meshcore_battery_sample_t *last = meshcore_battery_log_at(log, log->count ? log->count - 1 : 0);
    if (log->count > 0) {
        if (epoch < last->epoch) /* the clock went back: what follows would be out of order */
            meshcore_battery_log_init(log);
        else if (epoch - last->epoch < MESHCORE_BATTERY_LOG_PERIOD_S && last->charging == charging &&
                 last->external == external)
            return false;
    }
    meshcore_battery_sample_t s;
    memset(&s, 0, sizeof(s)); /* padding zeroed too (0.9.44) */
    s.epoch = epoch;
    s.level = level;
    s.charging = charging;
    s.external = external;
    push(log, &s);
    return true;
}

int meshcore_battery_log_minutes_left(const meshcore_battery_log_t *log, int64_t now)
{
    if (log == NULL || log->count < 2)
        return -1;
    const meshcore_battery_sample_t *last = meshcore_battery_log_at(log, log->count - 1);
    if (last->charging || last->external || now - last->epoch > STALE_S)
        return -1;
    /* Back from the last reading while on battery, within the window. */
    const meshcore_battery_sample_t *first = last;
    for (size_t i = log->count - 1; i-- > 0;) {
        const meshcore_battery_sample_t *s = meshcore_battery_log_at(log, i);
        if (s->charging || s->external || last->epoch - s->epoch > RATE_WINDOW_S)
            break;
        first = s;
    }
    int64_t span = last->epoch - first->epoch;
    int drop = (int)first->level - (int)last->level;
    if (span < RATE_MIN_SPAN_S || drop < RATE_MIN_DROP)
        return -1;
    int64_t minutes = (int64_t)last->level * span / drop / 60;
    return minutes > LEFT_MAX_MIN ? LEFT_MAX_MIN : (int)minutes;
}

void meshcore_battery_log_left_text(int minutes, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (minutes < 0) {
        out[0] = '\0';
    } else if (minutes < 60) {
        snprintf(out, size, _("About %d min left"), minutes < 5 ? 5 : minutes / 5 * 5);
    } else if (minutes < 600) { /* to the half hour */
        int h = minutes / 60, r = minutes % 60;
        if (r >= 45)
            snprintf(out, size, _("About %d h left"), h + 1);
        else if (r >= 15)
            snprintf(out, size, _("About %d h 30 left"), h);
        else
            snprintf(out, size, _("About %d h left"), h);
    } else {
        snprintf(out, size, _("About %d h left"), (minutes + 30) / 60);
    }
}

size_t meshcore_battery_log_write(const meshcore_battery_log_t *log, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return 0;
    out[0] = '\0';
    size_t used = 0;
    for (size_t i = 0; i < meshcore_battery_log_count(log); ++i) {
        const meshcore_battery_sample_t *s = meshcore_battery_log_at(log, i);
        int n = snprintf(out + used, size - used, "%" PRId64 " %u %u\n", s->epoch, (unsigned int)s->level,
                         (unsigned int)((s->charging ? 1U : 0U) | (s->external ? 2U : 0U)));
        if (n < 0 || (size_t)n >= size - used) {
            out[0] = '\0';
            return 0;
        }
        used += (size_t)n;
    }
    return used;
}

/* "<epoch> <level> <flags>", digits only, nothing else on the line. */
static bool parse(const char *line, meshcore_battery_sample_t *s)
{
    char *end = NULL;
    if (line[0] < '0' || line[0] > '9')
        return false;
    long long epoch = strtoll(line, &end, 10);
    if (end == line || *end != ' ')
        return false;
    const char *p = end + 1;
    if (*p < '0' || *p > '9')
        return false;
    unsigned long level = strtoul(p, &end, 10);
    if (end == p || *end != ' ' || level > 100)
        return false;
    p = end + 1;
    if (*p < '0' || *p > '9')
        return false;
    unsigned long flags = strtoul(p, &end, 10);
    if (end == p || *end != '\0' || flags > 3)
        return false;
    s->epoch = (int64_t)epoch;
    s->level = (uint8_t)level;
    s->charging = (flags & 1U) != 0;
    s->external = (flags & 2U) != 0;
    return true;
}

size_t meshcore_battery_log_read(meshcore_battery_log_t *log, const char *text, int64_t now)
{
    if (log == NULL || text == NULL)
        return 0;
    size_t taken = 0;
    while (*text != '\0') {
        const char *eol = strchr(text, '\n');
        size_t len = eol ? (size_t)(eol - text) : strlen(text);
        char line[MESHCORE_BATTERY_LOG_LINE];
        meshcore_battery_sample_t s;
        memset(&s, 0, sizeof(s)); /* 0.9.44: no stack bytes in the padding */
        if (len < sizeof(line)) {
            memcpy(line, text, len);
            line[len] = '\0';
            if (len > 0 && line[len - 1] == '\r')
                line[len - 1] = '\0';
            const meshcore_battery_sample_t *last = meshcore_battery_log_at(log, log->count ? log->count - 1 : 0);
            if (parse(line, &s) && s.epoch >= EPOCH_2026 && s.epoch <= now &&
                now - s.epoch <= MESHCORE_BATTERY_LOG_SPAN_S && (log->count == 0 || s.epoch > last->epoch)) {
                push(log, &s);
                ++taken;
            }
        }
        text += len;
        if (*text == '\n')
            ++text;
    }
    return taken;
}
