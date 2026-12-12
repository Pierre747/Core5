#include "meshcore_map_acquire.h"
#include "app/meshcore_i18n.h"
#include "meshcore_map_draw.h"
#include "meshcore_typography.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define VIOLET MESHCORE_DRAW_VIOLET
#define VIOLET_DEEP MESHCORE_DRAW_VIOLET_DEEP
#define PALE MESHCORE_DRAW_PALE
#define WHITE MESHCORE_DRAW_WHITE
#define TEXT MESHCORE_DRAW_TEXT
#define PINK MESHCORE_DRAW_PINK
#define hash meshcore_draw_hash
#define opa_of meshcore_draw_opa
#define stroke meshcore_draw_stroke
#define fill meshcore_draw_fill
#define ring meshcore_draw_ring
#define text meshcore_draw_text
#define width_of meshcore_draw_text_width
#define typed meshcore_draw_typed
#define brackets meshcore_draw_brackets
#define TAU 6.28318530718f

/* ---- State ------------------------------------------------------------------ */

void meshcore_acquire_init(meshcore_acquire_t *a)
{
    if (a != NULL)
        memset(a, 0, sizeof(*a));
}

void meshcore_acquire_force(meshcore_acquire_t *a)
{
    if (a != NULL)
        a->forced = true;
}

bool meshcore_acquire_active(const meshcore_acquire_t *a) { return a != NULL && a->phase != MESHCORE_ACQUIRE_IDLE; }

static void upper_copy(char *out, size_t size, const char *in)
{
    size_t n = 0;
    for (; in != NULL && *in != '\0' && n + 1 < size; ++in)
        out[n++] = (*in >= 'a' && *in <= 'z') ? (char)(*in - 'a' + 'A') : *in;
    /* Never end inside a UTF-8 character. */
    while (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0x80)
        --n;
    if (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0xC0)
        --n;
    out[n] = '\0';
}

/* Bracket opening while hunting: breathing between tight and wide. */
static float spread_at(uint32_t t) { return 0.35f + 0.65f * (0.5f + 0.5f * cosf(TAU * (float)(t % 1300U) / 1300.0f)); }

static void enter(meshcore_acquire_t *a, meshcore_acquire_phase_t phase, uint32_t now)
{
    if (phase == MESHCORE_ACQUIRE_LOCK)
        a->spread = a->phase == MESHCORE_ACQUIRE_SEARCH ? spread_at(now - a->start) : 0.5f;
    if (phase == MESHCORE_ACQUIRE_SEARCH) {
        a->start = now;
        a->quiet = false;
        a->forced = false;
    }
    a->phase = phase;
    a->phase_start = now;
}

void meshcore_acquire_update(meshcore_acquire_t *a, const meshcore_acquire_input_t *in, uint32_t now)
{
    if (a == NULL || in == NULL)
        return;
    upper_copy(a->basemap, sizeof(a->basemap), in->basemap);
    snprintf(a->link, sizeof(a->link), "%s", in->link ? in->link : "");
    snprintf(a->sector, sizeof(a->sector), "%s", in->sector ? in->sector : "");
    a->wanted = in->wanted;
    a->drawn = in->drawn;
    bool big = in->wanted > 0 && in->drawn * 2U < in->wanted;
    bool complete = in->wanted > 0 && in->drawn >= in->wanted;
    switch (a->phase) {
    case MESHCORE_ACQUIRE_IDLE:
        if (in->loading && (big || (a->forced && !complete)))
            enter(a, MESHCORE_ACQUIRE_SEARCH, now);
        else if (complete)
            a->forced = false; /* the new basemap was there at once */
        break;
    case MESHCORE_ACQUIRE_SEARCH: {
        if (in->loading)
            a->quiet = false;
        else if (!a->quiet) {
            a->quiet = true;
            a->quiet_since = now;
        }
        bool shown = now - a->start >= MESHCORE_ACQUIRE_MIN_SEARCH_MS;
        bool stalled = a->quiet && now - a->quiet_since >= MESHCORE_ACQUIRE_QUIET_MS;
        if (shown && (complete || (stalled && in->drawn > 0)))
            enter(a, MESHCORE_ACQUIRE_LOCK, now);
        else if (shown && stalled)
            enter(a, MESHCORE_ACQUIRE_FAIL, now);
        break;
    }
    case MESHCORE_ACQUIRE_LOCK:
        if (in->loading && big && now - a->phase_start > 300U)
            enter(a, MESHCORE_ACQUIRE_SEARCH, now); /* somewhere else already */
        else if (now - a->phase_start >= MESHCORE_ACQUIRE_LOCK_MS)
            a->phase = MESHCORE_ACQUIRE_IDLE;
        break;
    case MESHCORE_ACQUIRE_FAIL:
        if (in->loading && big)
            enter(a, MESHCORE_ACQUIRE_SEARCH, now);
        else if (now - a->phase_start >= MESHCORE_ACQUIRE_FAIL_MS)
            a->phase = MESHCORE_ACQUIRE_IDLE;
        break;
    }
}

/* ---- Drawing ------------------------------------------------------------------ */

void meshcore_acquire_draw(const meshcore_acquire_t *a, lv_layer_t *layer, const lv_area_t *area, bool compact,
                           uint32_t now)
{
    if (a == NULL || layer == NULL || area == NULL || a->phase == MESHCORE_ACQUIRE_IDLE)
        return;
    float k = compact ? 0.55f : 1.0f;
    int32_t cx = (area->x1 + area->x2) / 2, cy = (area->y1 + area->y2) / 2;
    int32_t dmin = (int32_t)(34 * k), dmax = (int32_t)(150 * k), len = (int32_t)(26 * k);
    int32_t box = dmax + (int32_t)(18 * k);
    uint32_t t = now - a->start, tp = now - a->phase_start;
    bool search = a->phase == MESHCORE_ACQUIRE_SEARCH, lock = a->phase == MESHCORE_ACQUIRE_LOCK,
         fail = a->phase == MESHCORE_ACQUIRE_FAIL;
    /* Overall fade at the end of LOCK and FAIL. */
    float f = 1.0f;
    uint32_t total = lock ? MESHCORE_ACQUIRE_LOCK_MS : MESHCORE_ACQUIRE_FAIL_MS;
    if (!search && tp + 400U > total)
        f = tp >= total ? 0.0f : (float)(total - tp) / 400.0f;

    /* Sector: dimmed, scanlines, a scan line going down. */
    fill(layer, cx - box, cy - box, cx + box, cy + box, 0x05040A, opa_of(f, 110));
    for (int32_t y = cy - box; y <= cy + box; y += compact ? 4 : 5)
        stroke(layer, cx - box, y, cx + box, y, 1, VIOLET, opa_of(f, 22));
    if (search) {
        int32_t sy = cy - box + (int32_t)((t % 1600U) * (uint32_t)(2 * box) / 1600U);
        fill(layer, cx - box, sy - 1, cx + box, sy + 1, PALE, opa_of(f, 120));
        fill(layer, cx - box, sy - (int32_t)(14 * k), cx + box, sy - 2, VIOLET, opa_of(f, 28));
    }

    /* Brackets: hunting, then snapping tight; pink and blinking on failure. */
    int32_t d, hx = 0, hy = 0, w = 2;
    uint32_t colour = VIOLET;
    lv_opa_t bopa = opa_of(f, 255);
    if (search) {
        d = dmin + (int32_t)((float)(dmax - dmin) * spread_at(t));
        uint32_t h = hash(t / 140U);
        hx = (int32_t)((int)(h % 17U) - 8);
        hy = (int32_t)((int)((h >> 8) % 17U) - 8);
        hx = (int32_t)(hx * k);
        hy = (int32_t)(hy * k);
    } else if (lock) {
        int32_t from = dmin + (int32_t)((float)(dmax - dmin) * a->spread), tight = (int32_t)(dmin * 0.7f);
        if (tp < 140U)
            d = from + (tight - from) * (int32_t)tp / 140;
        else if (tp < 230U)
            d = tight + (int32_t)(6 * k) * (int32_t)(230U - tp) / 90; /* small rebound */
        else
            d = tight;
        colour = WHITE;
        w = 3;
        len = (int32_t)(len * 1.2f);
    } else {
        d = (int32_t)(dmax * 0.7f);
        colour = PINK;
        if (tp < 1080U && (tp / 180U) % 2U == 1U)
            bopa = 0;
    }
    brackets(layer, cx + hx, cy + hy, d, len, w, colour, bopa);

    /* Dashed ring turning around the reticle while hunting. */
    if (search) {
        int32_t r = (int32_t)(62 * k), turn = (int32_t)((t * 12U / 100U) % 360U);
        for (int i = 0; i < 10; ++i)
            ring(layer, cx, cy, r, turn + i * 36, turn + i * 36 + 18, 2, VIOLET_DEEP, opa_of(f, 170));
    }

    /* Lock: flash over the sector, ring going out, the word. */
    const lv_font_t *big = meshcore_typography_controls();
    if (lock) {
        if (tp < 260U)
            fill(layer, cx - box, cy - box, cx + box, cy + box, VIOLET, opa_of(f, 110.0f * (1.0f - (float)tp / 260.0f)));
        if (tp < 560U)
            ring(layer, cx, cy, (int32_t)((20.0f + (float)tp * 0.45f) * k), 0, 360, 3, PALE,
                 opa_of(f, 220.0f * (1.0f - (float)tp / 560.0f)));
        const char *word = _("LOCKED");
        int32_t ww = width_of(word, strlen(word), big, 4);
        text(layer, big, cx - ww / 2, cy - d - lv_font_get_line_height(big) - (int32_t)(10 * k), word, strlen(word),
             WHITE, opa_of(f, 255), 4);
    } else if (fail) {
        const char *word = _("ACQUISITION FAILED");
        int32_t ww = width_of(word, strlen(word), big, 3);
        text(layer, big, cx - ww / 2, cy - d - lv_font_get_line_height(big) - (int32_t)(8 * k), word, strlen(word),
             PINK, opa_of(f, 255), 3);
    }

    /* Status block, typed with the real values; glitch bursts. */
    const lv_font_t *mono = compact ? meshcore_typography_micro() : meshcore_typography_terminal();
    int32_t lh = lv_font_get_line_height(mono) + (compact ? 2 : 4);
    char lines[5][96];
    static const char dots[4][4] = {"", ".", "..", "..."};
    snprintf(lines[0], sizeof(lines[0]), "%s%s",
             search ? _("ACQUISITION") : lock ? _("TARGET ACQUIRED") : _("NO TILE RECEIVED"), search ? dots[(t / 300U) % 4U] : "");
    snprintf(lines[1], sizeof(lines[1]), _("MAP      %s"), a->basemap);
    snprintf(lines[2], sizeof(lines[2]), _("LINK     %s"), a->link);
    snprintf(lines[3], sizeof(lines[3]), _("TILES    %02u/%02u"), a->drawn, a->wanted);
    snprintf(lines[4], sizeof(lines[4]), _("SECTOR   %s"), a->sector);
    /* Layout: measure the text block, then put it to the right of the sector
       without reaching the zoom column, else to its left, else under it. A dark plate keeps it readable
       over any basemap. */
    unsigned int segs = a->wanted < 24U ? a->wanted : 24U;
    int32_t block_w = 0;
    for (int i = 0; i < 5; ++i) {
        int32_t lw = width_of(lines[i], strlen(lines[i]), mono, 1);
        if (lw > block_w)
            block_w = lw;
    }
    /* The segmented bar gets its own row, as wide as the text. */
    int32_t gap = compact ? 1 : 3, pitch = segs ? block_w / (int32_t)segs : 0, sw = pitch - gap;
    if (sw < 2)
        segs = 0;
    int32_t bar_h = compact ? 3 : 6;
    int32_t block_h = 6 * lh, controls = compact ? 8 : 84, margin = compact ? 6 : 16;
    int32_t bx, by = cy - 3 * lh;
    if (compact) {
        bx = area->x1 + 10;
        by = area->y2 - block_h - 34;
    } else if (cx + box + margin + block_w <= area->x2 - controls) {
        bx = cx + box + margin;
    } else if (cx - box - margin - block_w >= area->x1 + 12) {
        bx = cx - box - margin - block_w;
    } else {
        bx = cx - box;
        by = cy + box + 12;
        if (by + block_h > area->y2 - 34)
            by = area->y2 - 34 - block_h;
    }
    fill(layer, bx - (int32_t)(14 * k), by - (int32_t)(8 * k), bx + block_w + (int32_t)(12 * k), by + block_h + (int32_t)(4 * k),
         0x05040A, opa_of(f, 205));
    fill(layer, bx - (int32_t)(14 * k), by - (int32_t)(8 * k), bx - (int32_t)(14 * k) + 1, by + block_h + (int32_t)(4 * k),
         fail ? PINK : VIOLET, opa_of(f, 200));
    bool glitch = search && (hash(t / 380U) & 3U) == 0U && t % 380U < 80U;
    int32_t last_x = bx, last_y = by;
    for (int i = 0; i < 5; ++i) {
        size_t n = search ? typed(lines[i], (int32_t)t - 140 * i) : strlen(lines[i]);
        if (n == 0)
            continue;
        int32_t gx = glitch ? (int32_t)(((int)(hash((uint32_t)i * 977U + t / 40U) % 17U) - 8) * k) : 0;
        int32_t y = by + (i >= 4 ? i + 1 : i) * lh;
        uint32_t c = i == 0 ? (fail ? PINK : WHITE) : TEXT;
        text(layer, mono, bx + gx, y, lines[i], n, c, opa_of(f, i == 0 ? 255 : 220), 1);
        if (i == 0)
            fill(layer, bx - (int32_t)(10 * k), y + lh / 2 - 3, bx - (int32_t)(5 * k), y + lh / 2 + 2,
                 fail ? PINK : VIOLET, (t / 250U) % 2U == 0U || !search ? opa_of(f, 255) : 0);
        last_x = bx + gx + width_of(lines[i], n, mono, 1);
        last_y = y;
        if (i == 3 && n == strlen(lines[i])) { /* segmented bar on the next row */
            unsigned int on = a->wanted ? (a->drawn * segs + a->wanted - 1U) / a->wanted : 0U;
            int32_t ry = y + lh + (lh - bar_h) / 2;
            for (unsigned int s = 0; s < segs; ++s)
                fill(layer, bx + (int32_t)s * pitch, ry, bx + (int32_t)s * pitch + sw - 1, ry + bar_h - 1,
                     s < on ? VIOLET : 0x2A2038, opa_of(f, 230));
        }
    }
    if (search && (t / 260U) % 2U == 0U) /* cursor */
        fill(layer, last_x + 3, last_y + 2, last_x + 3 + (compact ? 4 : 8), last_y + lh - 4, VIOLET, opa_of(f, 230));
    if (glitch) { /* tears across the sector */
        uint32_t h = hash(t / 40U);
        for (int i = 0; i < 3; ++i) {
            int32_t y = cy - box + (int32_t)((h >> (i * 8)) % (uint32_t)(2 * box));
            fill(layer, cx - box, y, cx + box, y + 1 + (int32_t)((h >> (i * 3)) % 3U), PALE, 90);
        }
    }
}
