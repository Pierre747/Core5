#include "meshcore_nodes_file.h"
#include "meshcore_attr.h"
#include "meshcore_storage.h"
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The file's text: statics live in the scarce internal RAM on the Tab5. */
static char buffer[MESHCORE_NODES_MAX + 1] MESHCORE_PSRAM_BSS;

static int hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static bool unhex(const char *text, size_t len, uint8_t *out, size_t bytes)
{
    if (len < 2U * bytes)
        return false;
    for (size_t k = 0; k < bytes; ++k) {
        int hi = hex(text[2 * k]), lo = hex(text[2 * k + 1]);
        if (hi < 0 || lo < 0)
            return false;
        out[k] = (uint8_t)(hi * 16 + lo);
    }
    return true;
}

static bool path_of(const char *root, char *out, size_t size)
{
    if (root == NULL || root[0] == '\0')
        return false;
    int n = snprintf(out, size, "%s/%s", root, MESHCORE_NODES_PATH);
    return n > 0 && (size_t)n < size;
}

/* Appends; false (and nothing more written) once it does not fit. */
static bool put(char *out, size_t size, size_t *used, const char *format, ...)
    __attribute__((format(printf, 4, 5)));
static bool put(char *out, size_t size, size_t *used, const char *format, ...)
{
    if (*used >= size)
        return false;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(out + *used, size - *used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= size - *used)
        return false;
    *used += (size_t)n;
    return true;
}

static void hexify(const uint8_t *b, size_t n, char *out)
{
    for (size_t i = 0; i < n; ++i)
        snprintf(out + 2 * i, 3, "%02x", b[i]);
}

size_t meshcore_nodes_compose(const meshcore_model_t *m, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return 0;
    size_t used = 0;
    bool ok = put(out, size, &used,
                  "# CORE5: what was learned of repeaters, rooms and sensors (adverts, inquiries after DISCOVER).\n"
                  "# Kept in the Tab5's memory; never sent.\n");
    for (size_t i = 0; ok && i < meshcore_model_detail_count(m); ++i) {
        const meshcore_node_details_t *e = meshcore_model_detail_at(m, i);
        char key[2 * MESHCORE_MODEL_PUBLIC_KEY_SIZE + 1];
        hexify(e->key, MESHCORE_MODEL_KEY_PREFIX, key);
        ok = put(out, size, &used, "[node %s]\ntype=%d\nlearned=%" PRIu32 "\n", key, (int)e->type, e->learned_epoch);
        if (ok && e->name[0] != '\0')
            ok = put(out, size, &used, "name=%s\n", e->name);
        if (ok && e->has_location)
            ok = put(out, size, &used, "position=%" PRId32 " %" PRId32 "\n", e->latitude_e6, e->longitude_e6);
        if (ok && e->inquired_epoch != 0)
            ok = put(out, size, &used, "asked=%" PRIu32 "\nkept=%d\n", e->inquired_epoch, e->kept ? 1 : 0);
        if (ok && e->has_full_key) {
            hexify(e->full_key, MESHCORE_MODEL_PUBLIC_KEY_SIZE, key);
            ok = put(out, size, &used, "key=%s\n", key);
        }
        if (ok && e->firmware[0] != '\0')
            ok = put(out, size, &used, "firmware=%s\n", e->firmware);
        if (ok && e->owner[0] != '\0')
            ok = put(out, size, &used, "owner=%s\n", e->owner);
        if (ok && e->has_clock)
            ok = put(out, size, &used, "clock=%" PRId32 " %u\n", e->clock_offset_s, (unsigned)e->features);
        if (ok && e->has_advert_path)
            ok = put(out, size, &used, "advert=%" PRIu32 " %u\n", e->advert_epoch, (unsigned)e->advert_path_len);
        if (ok && e->guest != MESHCORE_GUEST_UNTRIED)
            ok = put(out, size, &used, "guest=%d\n", (int)e->guest);
        if (ok && e->has_stats) {
            const meshcore_repeater_stats_t *s = &e->stats;
            ok = put(out, size, &used,
                     "stats=%" PRIu32 " %u %u %d %d %d %" PRIu32 " %" PRIu32 " %" PRIu32 " %" PRIu32 " %" PRIu32
                     " %" PRIu32 " %" PRIu32 " %" PRIu32 " %u %u %u %" PRIu32 " %" PRIu32 " %d\n",
                     e->stats_epoch, (unsigned)s->battery_mv, (unsigned)s->tx_queue, (int)s->noise_floor_dbm,
                     (int)s->last_rssi_dbm, (int)s->last_snr_quarter_db, s->received, s->sent, s->airtime_s,
                     s->uptime_s, s->sent_flood, s->sent_direct, s->received_flood, s->received_direct,
                     (unsigned)s->errors, (unsigned)s->direct_dups, (unsigned)s->flood_dups, s->rx_airtime_s,
                     s->receive_errors, s->has_extended ? 1 : 0);
        }
        if (ok && e->has_neighbours) {
            ok = put(out, size, &used, "neighbours=%u", (unsigned)e->neighbour_total);
            for (uint8_t k = 0; ok && k < e->neighbour_count; ++k) {
                hexify(e->neighbours[k].prefix, MESHCORE_MODEL_KEY_PREFIX, key);
                ok = put(out, size, &used, " %s:%" PRIu32 ":%d", key, e->neighbours[k].heard_s_ago,
                         (int)e->neighbours[k].snr_quarter_db);
            }
            ok = ok && put(out, size, &used, "\n");
        }
    }
    if (!ok) {
        out[0] = '\0'; /* nothing half written */
        return 0;
    }
    return used;
}

/* A text value: printable, without a newline, cut whole at size - 1. */
static void text_value(const char *v, size_t len, char *out, size_t size)
{
    if (len >= size) { /* cut: never in the middle of a character */
        len = size - 1U;
        while (len > 0 && ((unsigned char)v[len] & 0xC0U) == 0x80U)
            --len;
    }
    size_t o = 0;
    for (size_t i = 0; i < len; ++i)
        out[o++] = (unsigned char)v[i] < 0x20U ? ' ' : v[i];
    out[o] = '\0';
}

static void parse_line(meshcore_node_details_t *e, const char *k, size_t klen, const char *v, size_t vlen)
{
    char num[400];
    size_t n = vlen < sizeof(num) - 1U ? vlen : sizeof(num) - 1U;
    memcpy(num, v, n);
    num[n] = '\0';
#define KEY(name) (klen == sizeof(name) - 1U && memcmp(k, name, klen) == 0)
    if (KEY("type")) {
        int t = atoi(num);
        if (t >= MESHCORE_NODE_UNKNOWN && t <= MESHCORE_NODE_SENSOR)
            e->type = (meshcore_node_type_t)t;
    } else if (KEY("learned")) {
        e->learned_epoch = (uint32_t)strtoul(num, NULL, 10);
    } else if (KEY("name")) {
        char name[MESHCORE_MODEL_NAME_SIZE] = {0}; /* the whole field copied below: nothing undefined */
        text_value(v, vlen, name, sizeof(name));
        if (meshcore_model_name_valid(name))
            memcpy(e->name, name, sizeof(name));
    } else if (KEY("position")) {
        long lat = 0, lon = 0;
        if (sscanf(num, "%ld %ld", &lat, &lon) == 2 && lat >= -90000000L && lat <= 90000000L &&
            lon >= -180000000L && lon <= 180000000L && (lat != 0 || lon != 0)) {
            e->has_location = true;
            e->latitude_e6 = (int32_t)lat;
            e->longitude_e6 = (int32_t)lon;
        }
    } else if (KEY("asked")) {
        e->inquired_epoch = (uint32_t)strtoul(num, NULL, 10);
    } else if (KEY("kept")) {
        e->kept = num[0] == '1';
    } else if (KEY("key")) {
        e->has_full_key = unhex(v, vlen, e->full_key, MESHCORE_MODEL_PUBLIC_KEY_SIZE) &&
                          memcmp(e->full_key, e->key, MESHCORE_MODEL_KEY_PREFIX) == 0;
    } else if (KEY("firmware")) {
        text_value(v, vlen, e->firmware, sizeof(e->firmware));
    } else if (KEY("owner")) {
        text_value(v, vlen, e->owner, sizeof(e->owner));
    } else if (KEY("clock")) {
        long off = 0;
        unsigned int features = 0;
        if (sscanf(num, "%ld %u", &off, &features) == 2) {
            e->has_clock = true;
            e->clock_offset_s = (int32_t)off;
            e->features = (uint8_t)features;
        }
    } else if (KEY("advert")) {
        unsigned long when = 0;
        unsigned int len = 0;
        if (sscanf(num, "%lu %u", &when, &len) == 2) {
            e->has_advert_path = true;
            e->advert_epoch = (uint32_t)when;
            e->advert_path_len = (uint8_t)len;
        }
    } else if (KEY("guest")) {
        int g = atoi(num);
        if (g == MESHCORE_GUEST_ACCEPTED || g == MESHCORE_GUEST_REFUSED)
            e->guest = (meshcore_guest_t)g;
    } else if (KEY("stats")) {
        unsigned long w[20] = {0};
        long sv[3] = {0};
        int got = sscanf(num, "%lu %lu %lu %ld %ld %ld %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", &w[0],
                         &w[1], &w[2], &sv[0], &sv[1], &sv[2], &w[3], &w[4], &w[5], &w[6], &w[7], &w[8], &w[9],
                         &w[10], &w[11], &w[12], &w[13], &w[14], &w[15], &w[16]);
        if (got == 20) {
            meshcore_repeater_stats_t *s = &e->stats;
            e->has_stats = true;
            e->stats_epoch = (uint32_t)w[0];
            s->battery_mv = (uint16_t)w[1];
            s->tx_queue = (uint16_t)w[2];
            s->noise_floor_dbm = (int16_t)sv[0];
            s->last_rssi_dbm = (int16_t)sv[1];
            s->last_snr_quarter_db = (int16_t)sv[2];
            s->received = (uint32_t)w[3];
            s->sent = (uint32_t)w[4];
            s->airtime_s = (uint32_t)w[5];
            s->uptime_s = (uint32_t)w[6];
            s->sent_flood = (uint32_t)w[7];
            s->sent_direct = (uint32_t)w[8];
            s->received_flood = (uint32_t)w[9];
            s->received_direct = (uint32_t)w[10];
            s->errors = (uint16_t)w[11];
            s->direct_dups = (uint16_t)w[12];
            s->flood_dups = (uint16_t)w[13];
            s->rx_airtime_s = (uint32_t)w[14];
            s->receive_errors = (uint32_t)w[15];
            s->has_extended = w[16] != 0;
        }
    } else if (KEY("neighbours")) {
        char *p = num;
        e->has_neighbours = true;
        e->neighbour_total = (uint16_t)strtoul(p, &p, 10);
        e->neighbour_count = 0;
        while (*p == ' ' && e->neighbour_count < MESHCORE_MODEL_MAX_NEIGHBOURS) {
            ++p;
            meshcore_neighbour_t *nb = &e->neighbours[e->neighbour_count];
            if (!unhex(p, strlen(p), nb->prefix, MESHCORE_MODEL_KEY_PREFIX) || p[12] != ':')
                break;
            p += 13;
            nb->heard_s_ago = (uint32_t)strtoul(p, &p, 10);
            if (*p != ':')
                break;
            ++p;
            nb->snr_quarter_db = (int8_t)strtol(p, &p, 10);
            ++e->neighbour_count;
        }
    }
#undef KEY
}

size_t meshcore_nodes_parse(meshcore_model_t *m, const char *text)
{
    size_t taken = 0;
    meshcore_node_details_t *e = NULL;
    for (const char *line = text; m != NULL && line != NULL && *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t len = end != NULL ? (size_t)(end - line) : strlen(line);
        if (len > 0 && line[len - 1] == '\r')
            --len;
        uint8_t key[MESHCORE_MODEL_KEY_PREFIX];
        if (len == 6U + 2U * MESHCORE_MODEL_KEY_PREFIX + 1U && memcmp(line, "[node ", 6) == 0 && line[len - 1] == ']' &&
            unhex(line + 6, 2U * MESHCORE_MODEL_KEY_PREFIX, key, sizeof(key))) {
            e = meshcore_model_details_edit(m, key, true);
            if (e != NULL) {
                memset(e, 0, sizeof(*e));
                memcpy(e->key, key, sizeof(key));
                ++taken;
            }
        } else if (e != NULL && line[0] != '#') {
            const char *eq = memchr(line, '=', len);
            if (eq != NULL)
                parse_line(e, line, (size_t)(eq - line), eq + 1, len - (size_t)(eq - line) - 1U);
        }
        line = end != NULL ? end + 1 : NULL;
    }
    if (taken != 0)
        meshcore_model_details_changed(m, NULL);
    return taken;
}

bool meshcore_nodes_load(meshcore_model_t *m, const char *root)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    size_t size = 0;
    if (m == NULL || !path_of(root, path, sizeof(path)) ||
        !meshcore_storage_read(path, (uint8_t *)buffer, MESHCORE_NODES_MAX, &size))
        return false;
    buffer[size] = '\0';
    (void)meshcore_nodes_parse(m, buffer);
    return true;
}

bool meshcore_nodes_save(const meshcore_model_t *m, const char *root)
{
    char path[MESHCORE_STORAGE_PATH_SIZE + 32];
    if (m == NULL || !path_of(root, path, sizeof(path)))
        return false;
    if (meshcore_model_detail_count(m) == 0)
        return remove(path) == 0 || !meshcore_storage_is_file(path);
    size_t n = meshcore_nodes_compose(m, buffer, sizeof(buffer));
    return n > 0 && meshcore_storage_write_atomic(path, buffer, n);
}
