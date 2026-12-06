#include "meshcore_map_reticle.h"
#include "meshcore_map_draw.h"
#include "meshcore_typography.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define GPS_GREEN 0x7FE0B0U
#define W3W_RED 0xE11F26U  /* the colour of what3words' "///" */
#define SNAP_MS 550U        /* brackets reach the point */
#define TAU 6.28318530718f

void meshcore_reticle_lock(meshcore_reticle_t *r, uint32_t now)
{
    if (r == NULL)
        return;
    r->lock_start = now;
    r->locked_once = true;
}

bool meshcore_reticle_locking(const meshcore_reticle_t *r, uint32_t now)
{
    return r != NULL && r->locked_once && now - r->lock_start < MESHCORE_RETICLE_LOCK_MS + 500U; /* plate typing */
}

bool meshcore_reticle_animating(const meshcore_reticle_t *r, uint32_t now)
{
    if (r == NULL || !r->locked_once)
        return false;
    if (meshcore_reticle_locking(r, now))
        return true;
    uint32_t t = (now - r->lock_start - MESHCORE_RETICLE_LOCK_MS) % MESHCORE_RETICLE_PULSE_PERIOD_MS;
    return t < MESHCORE_RETICLE_PULSE_MS + 60U; /* one more frame to clear the last ring */
}

static float scale(bool compact) { return compact ? 0.62f : 1.0f; }

#define PLATE_W 270 /* widest plate at 1280 × 720 */

void meshcore_reticle_area(int32_t x, int32_t y, bool compact, lv_area_t *out)
{
    float k = scale(compact);
    int32_t r = (int32_t)(96 * k) + 4, hair = (int32_t)(180 * k), plate = (int32_t)(52 * k) + (int32_t)(PLATE_W * k) + 8;
    int32_t side = r > hair ? r : hair;
    if (plate > side)
        side = plate; /* the plate may go left or right */
    out->x1 = x - side;
    out->x2 = x + side;
    out->y1 = y - (r > hair ? r : hair);
    out->y2 = y + (r > hair ? r : hair) + (int32_t)(70 * k); /* or under it */
}

static float ease_out(float t)
{
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}

static void rot(float x, float y, float a, int32_t cx, int32_t cy, int32_t *ox, int32_t *oy)
{
    float c = cosf(a), s = sinf(a);
    *ox = cx + (int32_t)lroundf(x * c - y * s);
    *oy = cy + (int32_t)lroundf(x * s + y * c);
}

/* Four corners of half-side d turned by angle a around x, y. */
static void turned_brackets(lv_layer_t *layer, int32_t x, int32_t y, float d, float len, float a, int32_t w, uint32_t c,
                            lv_opa_t opa)
{
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {
            int32_t x0, y0, x1, y1, x2, y2;
            rot((float)sx * d, (float)sy * d, a, x, y, &x0, &y0);
            rot((float)sx * (d - len), (float)sy * d, a, x, y, &x1, &y1);
            rot((float)sx * d, (float)sy * (d - len), a, x, y, &x2, &y2);
            meshcore_draw_stroke(layer, x0, y0, x1, y1, w, c, opa);
            meshcore_draw_stroke(layer, x0, y0, x2, y2, w, c, opa);
        }
}

static void diamond(lv_layer_t *layer, int32_t x, int32_t y, int32_t r, uint32_t c, lv_opa_t opa)
{
    meshcore_draw_stroke(layer, x - r, y, x, y - r, 2, c, opa);
    meshcore_draw_stroke(layer, x, y - r, x + r, y, 2, c, opa);
    meshcore_draw_stroke(layer, x + r, y, x, y + r, 2, c, opa);
    meshcore_draw_stroke(layer, x, y + r, x - r, y, 2, c, opa);
}

void meshcore_reticle_draw(const meshcore_reticle_t *r, lv_layer_t *layer, int32_t x, int32_t y, bool compact,
                           meshcore_reticle_kind_t kind, const char *coordinates, const char *words,
                           const lv_area_t *free, uint32_t now)
{
    if (r == NULL || layer == NULL || !r->locked_once)
        return;
    float k = scale(compact);
    uint32_t t = now - r->lock_start;
    uint32_t accent = kind == MESHCORE_RETICLE_GPS ? GPS_GREEN : MESHCORE_DRAW_VIOLET;
    float tight = 20.0f * k, len = 9.0f * k;
    bool locking = t < MESHCORE_RETICLE_LOCK_MS;

    if (locking) {
        float e = ease_out((float)t / (float)SNAP_MS);
        /* Hairlines from far away down to the brackets, fading. */
        if (t < SNAP_MS) {
            float reach = (180.0f - 150.0f * e) * k, gap = tight + 6.0f * k + (60.0f * (1.0f - e)) * k;
            lv_opa_t ho = meshcore_draw_opa(1.0f - 0.6f * e, 200);
            meshcore_draw_stroke(layer, x - (int32_t)(gap + reach), y, x - (int32_t)gap, y, 1, MESHCORE_DRAW_PALE, ho);
            meshcore_draw_stroke(layer, x + (int32_t)gap, y, x + (int32_t)(gap + reach), y, 1, MESHCORE_DRAW_PALE, ho);
            meshcore_draw_stroke(layer, x, y - (int32_t)(gap + reach), x, y - (int32_t)gap, 1, MESHCORE_DRAW_PALE, ho);
            meshcore_draw_stroke(layer, x, y + (int32_t)gap, x, y + (int32_t)(gap + reach), 1, MESHCORE_DRAW_PALE, ho);
            /* Dashed ring closing in and turning. */
            int32_t rr = (int32_t)((88.0f - 50.0f * e) * k), turn = (int32_t)(t * 36U / 100U % 360U);
            for (int i = 0; i < 12; ++i)
                meshcore_draw_ring(layer, x, y, rr, turn + i * 30, turn + i * 30 + 14, 2, accent,
                                   meshcore_draw_opa(0.4f + 0.6f * e, 200));
        }
        /* Brackets: from far and turned 45°, snapping on the point, one bounce. */
        float d, a;
        if (t < SNAP_MS) {
            d = tight + (78.0f * k) * (1.0f - e);
            a = (TAU / 8.0f) * (1.0f - e);
        } else {
            float b = (float)(t - SNAP_MS) / 160.0f;
            d = tight + (b < 1.0f ? 5.0f * k * sinf(b * TAU / 2.0f) : 0.0f);
            a = 0.0f;
        }
        bool blink = t < SNAP_MS && (t / 70U) % 2U == 1U;
        turned_brackets(layer, x, y, d, len * 1.3f, a, t < SNAP_MS ? 2 : 3,
                        t < SNAP_MS ? accent : MESHCORE_DRAW_WHITE, blink ? 120 : 255);
        /* Snap: flash and a ring bursting out. */
        if (t >= SNAP_MS) {
            uint32_t s = t - SNAP_MS;
            if (s < 180U)
                meshcore_draw_ring(layer, x, y, (int32_t)(tight * 0.8f), 0, 360, (int32_t)(tight * 0.8f), accent,
                                   meshcore_draw_opa(1.0f - (float)s / 180.0f, 150));
            if (s < 350U)
                meshcore_draw_ring(layer, x, y, (int32_t)((tight + (float)s * 0.2f) * 1.0f), 0, 360, 2, MESHCORE_DRAW_PALE,
                                   meshcore_draw_opa(1.0f - (float)s / 350.0f, 230));
        }
    } else {
        /* Steady: tight brackets, a thin ring with four ticks, a pulse. */
        turned_brackets(layer, x, y, tight, len, 0.0f, 2, MESHCORE_DRAW_PALE, 235);
        int32_t rr = (int32_t)(32 * k);
        for (int i = 0; i < 4; ++i) {
            meshcore_draw_ring(layer, x, y, rr, i * 90 + 12, i * 90 + 78, 1, accent, 150);
        }
        int32_t tick = (int32_t)(7 * k);
        meshcore_draw_stroke(layer, x + rr - 2, y, x + rr + tick, y, 2, accent, 220);
        meshcore_draw_stroke(layer, x - rr - tick, y, x - rr + 2, y, 2, accent, 220);
        meshcore_draw_stroke(layer, x, y - rr - tick, x, y - rr + 2, 2, accent, 220);
        meshcore_draw_stroke(layer, x, y + rr - 2, x, y + rr + tick, 2, accent, 220);
        uint32_t p = (t - MESHCORE_RETICLE_LOCK_MS) % MESHCORE_RETICLE_PULSE_PERIOD_MS;
        if (p < MESHCORE_RETICLE_PULSE_MS) {
            float f = (float)p / (float)MESHCORE_RETICLE_PULSE_MS;
            meshcore_draw_ring(layer, x, y, (int32_t)((12.0f + 46.0f * f) * k), 0, 360, 2, accent,
                               meshcore_draw_opa(1.0f - f, 170));
        }
    }
    /* Centre: diamond and dot. */
    diamond(layer, x, y, (int32_t)(6 * k), accent, 255);
    meshcore_draw_fill(layer, x - 1, y - 1, x + 1, y + 1, MESHCORE_DRAW_WHITE, 255);

    /* Plate: typed in after the snap. */
    int32_t pt = (int32_t)t - (int32_t)SNAP_MS - 60;
    if (pt <= 0)
        return;
    const lv_font_t *head = compact ? meshcore_typography_micro() : meshcore_typography_mono();
    const lv_font_t *body = compact ? meshcore_typography_micro() : meshcore_typography_mono();
    int32_t lh = lv_font_get_line_height(body) + (compact ? 1 : 3);
    const char *tag = kind == MESHCORE_RETICLE_GPS     ? "POSITION GPS"
                      : kind == MESHCORE_RETICLE_FIXED ? "POSITION FIXE"
                                                       : "POSITION POINTÉE";
    char w3w[96];
    snprintf(w3w, sizeof(w3w), "%s", words != NULL ? words : "");
    const char *coords = coordinates != NULL ? coordinates : "";
    int lines = w3w[0] != '\0' ? 3 : 2;
    int32_t px = x + (int32_t)(52 * k), py = y - (int32_t)(tight) - (int32_t)(2 * k);
    int32_t slash = meshcore_draw_text_width("///", 3, body, 1);
    int32_t pw = meshcore_draw_text_width(tag, strlen(tag), head, 2);
    int32_t cw = meshcore_draw_text_width(coords, strlen(coords), body, 1);
    int32_t ww = w3w[0] != '\0' ? slash + meshcore_draw_text_width(w3w, strlen(w3w), body, 1) : 0;
    if (cw > pw)
        pw = cw;
    if (ww > pw)
        pw = ww;
    int32_t pad = (int32_t)(8 * k);
    bool left = false;
    if (free != NULL && px + pw + pad > free->x2) { /* no room on the right */
        int32_t lx = x - (int32_t)(52 * k) - pw;
        if (lx - pad >= free->x1) {
            px = lx;
            left = true;
        } else { /* nor on the left: under the reticle */
            px = x - pw / 2;
            if (px + pw + pad > free->x2)
                px = free->x2 - pw - pad;
            if (px - pad < free->x1)
                px = free->x1 + pad;
            py = y + (int32_t)(tight + 16 * k);
        }
    }
    float fade = pt >= 160 ? 1.0f : (float)pt / 160.0f;
    meshcore_draw_fill(layer, px - pad, py - pad / 2, px + pw + pad, py + lines * lh + pad / 2, MESHCORE_DRAW_PLATE,
                       meshcore_draw_opa(fade, 200));
    int32_t edge = left ? px + pw + pad - 1 : px - pad;
    meshcore_draw_fill(layer, edge, py - pad / 2, edge + 1, py + lines * lh + pad / 2, accent, meshcore_draw_opa(fade, 230));
    /* Leader from the reticle to the plate (none when it is under it). */
    if (py < y)
        meshcore_draw_stroke(layer, x + (left ? -1 : 1) * (int32_t)(tight + 4 * k), y - (int32_t)(tight + 4 * k), edge,
                             py + lh / 2, 1, accent, meshcore_draw_opa(fade, 160));
    size_t n0 = meshcore_draw_typed(tag, pt);
    meshcore_draw_text(layer, head, px, py, tag, n0, accent, 255, 2);
    size_t n1 = meshcore_draw_typed(coords, pt - 120);
    meshcore_draw_text(layer, body, px, py + lh, coords, n1, MESHCORE_DRAW_TEXT, 230, 1);
    if (lines == 3) {
        int32_t wt = pt - 240;
        if (wt > 0) {
            meshcore_draw_text(layer, body, px, py + 2 * lh, "///", 3, W3W_RED, 255, 1);
            meshcore_draw_text(layer, body, px + slash, py + 2 * lh, w3w, meshcore_draw_typed(w3w, wt), MESHCORE_DRAW_WHITE,
                               255, 1);
        }
    }
    /* Cursor while typing. */
    if (locking && (t / 200U) % 2U == 0U) {
        int32_t cy = py + (lines - 1) * lh;
        meshcore_draw_fill(layer, px + pw + 2, cy + 2, px + pw + 2 + (int32_t)(6 * k), cy + lh - 3, accent, 200);
    }
}

void meshcore_reticle_draw_square(lv_layer_t *layer, int32_t x, int32_t y, bool compact, uint32_t now)
{
    if (layer == NULL)
        return;
    float k = scale(compact);
    int32_t d = (int32_t)(12 * k), len = (int32_t)(5 * k);
    (void)now; /* still: no redraw needed while the card is open */
    meshcore_draw_fill(layer, x - d, y - d, x + d, y + d, W3W_RED, 36);
    meshcore_draw_brackets(layer, x, y, d, len, 2, W3W_RED, 255);
    meshcore_draw_fill(layer, x - 2, y - 2, x + 2, y + 2, MESHCORE_DRAW_WHITE, 255);
}
