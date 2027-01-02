#include "meshcore_frame_watch.h"
#include <stdio.h>
#include <string.h>

void meshcore_frame_watch_init(meshcore_frame_watch_t *w, uint32_t limit_us)
{
    if (w == NULL)
        return;
    memset(w, 0, sizeof(*w));
    w->limit_us = limit_us;
}

void meshcore_frame_watch_frame(meshcore_frame_watch_t *w, int64_t now_us)
{
    if (w == NULL)
        return;
    if (w->last_us != 0 && now_us > w->last_us) {
        int64_t d = now_us - w->last_us;
        uint32_t gap = d > (int64_t)UINT32_MAX ? UINT32_MAX : (uint32_t)d;
        if (gap > w->longest_us)
            w->longest_us = gap;
        if (gap > w->limit_us) {
            uint32_t head = __atomic_load_n(&w->head, __ATOMIC_RELAXED);
            uint32_t tail = __atomic_load_n(&w->tail, __ATOMIC_ACQUIRE);
            if (head - tail < MESHCORE_FRAME_GAPS) {
                w->ring[head % MESHCORE_FRAME_GAPS] = (meshcore_frame_gap_t){now_us, gap};
                __atomic_store_n(&w->head, head + 1U, __ATOMIC_RELEASE);
            } else {
                ++w->dropped;
            }
        }
    }
    w->last_us = now_us;
    ++w->frames;
}

bool meshcore_frame_watch_take(meshcore_frame_watch_t *w, meshcore_frame_gap_t *out)
{
    if (w == NULL || out == NULL)
        return false;
    uint32_t tail = __atomic_load_n(&w->tail, __ATOMIC_RELAXED);
    if (__atomic_load_n(&w->head, __ATOMIC_ACQUIRE) == tail)
        return false;
    *out = w->ring[tail % MESHCORE_FRAME_GAPS];
    __atomic_store_n(&w->tail, tail + 1U, __ATOMIC_RELEASE);
    return true;
}

uint32_t meshcore_frame_watch_longest(meshcore_frame_watch_t *w)
{
    if (w == NULL)
        return 0;
    uint32_t l = w->longest_us; /* a frame may land between: one interval seen in the next period */
    w->longest_us = 0;
    return l;
}

static const char *const st1_names[32] = {
    [0] = "HS TX timeout",   [1] = "LP RX timeout",       [2] = "ECC single",        [3] = "ECC multi",
    [4] = "CRC",             [5] = "packet size",         [6] = "EoTp",              [7] = "DPI payload overflow",
    [8] = "cmd write",       [9] = "payload write",       [10] = "payload send",     [11] = "payload read",
    [12] = "payload receive", [19] = "DPI payload under",
};

static void add(char *out, size_t size, size_t *used, const char *text)
{
    if (*used >= size)
        return;
    int n = snprintf(out + *used, size - *used, "%s%s", *used ? ", " : "", text);
    if (n > 0)
        *used = *used + (size_t)n < size ? *used + (size_t)n : size;
}

void meshcore_dsi_errors_text(uint32_t st0, uint32_t st1, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    size_t used = 0;
    char part[40];
    if (st0 & 0xFFFFU) {
        snprintf(part, sizeof(part), "panel ack error 0x%04x", (unsigned)(st0 & 0xFFFFU));
        add(out, size, &used, part);
    }
    for (unsigned b = 16; b < 21; ++b)
        if (st0 & (1UL << b)) {
            snprintf(part, sizeof(part), "D-PHY error %u", b - 16U);
            add(out, size, &used, part);
        }
    for (unsigned b = 21; b < 32; ++b)
        if (st0 & (1UL << b)) {
            snprintf(part, sizeof(part), "bit %u of st0", b);
            add(out, size, &used, part);
        }
    for (unsigned b = 0; b < 32; ++b)
        if (st1 & (1UL << b)) {
            if (st1_names[b] != NULL)
                add(out, size, &used, st1_names[b]);
            else {
                snprintf(part, sizeof(part), "bit %u of st1", b);
                add(out, size, &used, part);
            }
        }
    if (used == 0)
        snprintf(out, size, "%s", "none");
}
