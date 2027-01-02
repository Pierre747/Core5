#include "meshcore_sound.h"
#include <math.h>

typedef struct {
    float hz;
    uint16_t start_ms, length_ms;
} note_t;

/* Notes high enough for a small speaker (its low end is weak). */
static const note_t message[] = {{1046.5f, 0, 160}, {1568.0f, 110, 340}};                            /* C6, G6 */
static const note_t contact[] = {{784.0f, 0, 120}, {1046.5f, 90, 120}, {1318.5f, 180, 300}};        /* G5, C6, E6 */
static const note_t update[] = {{880.0f, 0, 380}};                                                   /* A5 */
/* 1.2.1: pointing, the notes of a major chord going up (easy to tell
 * apart, none shrill on the small speaker): E5, A5, C#6, E6, A6. */
static const note_t point[5][1] = {{{659.3f, 0, 90}}, {{880.0f, 0, 90}}, {{1108.7f, 0, 90}}, {{1318.5f, 0, 90}}, {{1760.0f, 0, 90}}};

static const note_t *notes(meshcore_sound_t s, size_t *n)
{
    switch (s) {
    case MESHCORE_SOUND_MESSAGE: *n = sizeof(message) / sizeof(message[0]); return message;
    case MESHCORE_SOUND_CONTACT: *n = sizeof(contact) / sizeof(contact[0]); return contact;
    case MESHCORE_SOUND_UPDATE: *n = sizeof(update) / sizeof(update[0]); return update;
    case MESHCORE_SOUND_POINT_0:
    case MESHCORE_SOUND_POINT_1:
    case MESHCORE_SOUND_POINT_2:
    case MESHCORE_SOUND_POINT_3:
    case MESHCORE_SOUND_POINT_4: *n = 1; return point[s - MESHCORE_SOUND_POINT_0];
    default: *n = 0; return NULL;
    }
}

#define CLICK_MS 18U

/* Noise that depends only on the frame: any chunk size, same sound. */
static float noise_at(uint32_t i)
{
    uint32_t x = i * 0x9E3779B1U + 0x7F4A7C15U;
    x ^= x >> 15;
    x *= 0x2C1B3C6DU;
    x ^= x >> 12;
    x *= 0x297A2D39U;
    x ^= x >> 15;
    return (float)(x & 0xFFFFU) / 32768.0f - 1.0f;
}

static float click_at(uint32_t frame, uint32_t rate)
{
    const float two_pi = 6.28318530718f;
    float t = (float)frame / (float)rate, len = CLICK_MS / 1000.0f;
    if (t >= len)
        return 0.0f;
    /* High-passed noise (a difference of two): the "t" of the tick. */
    float hiss = (noise_at(frame) - noise_at(frame + 0x55555U)) * 0.5f * expf(-t / 0.0010f);
    float ring = sinf(two_pi * 3400.0f * t) * expf(-t / 0.0022f);  /* the plastic "ick" */
    float knock = sinf(two_pi * 1350.0f * t) * expf(-t / 0.0040f); /* a little body */
    float v = 0.55f * hiss + 0.50f * ring + 0.15f * knock;
    if (t < 0.00025f) /* a quarter of a millisecond up: crisp, no DC step */
        v *= t / 0.00025f;
    if (len - t < 0.002f)
        v *= (len - t) / 0.002f;
    return v;
}

size_t meshcore_sound_frames(meshcore_sound_t s, uint32_t rate)
{
    if (s == MESHCORE_SOUND_CLICK)
        return rate == 0 ? 0 : (size_t)((uint64_t)CLICK_MS * rate / 1000U);
    size_t n;
    const note_t *list = notes(s, &n);
    if (list == NULL || rate == 0)
        return 0;
    uint32_t end = 0;
    for (size_t i = 0; i < n; ++i)
        if ((uint32_t)list[i].start_ms + list[i].length_ms > end)
            end = (uint32_t)list[i].start_ms + list[i].length_ms;
    return (size_t)((uint64_t)end * rate / 1000U);
}

size_t meshcore_sound_render(meshcore_sound_t s, uint32_t rate, size_t offset, int16_t *out, size_t count)
{
    size_t n, total = meshcore_sound_frames(s, rate);
    if (s == MESHCORE_SOUND_CLICK) {
        if (out == NULL || offset >= total)
            return 0;
        if (count > total - offset)
            count = total - offset;
        for (size_t f = 0; f < count; ++f) {
            float sample = click_at((uint32_t)(offset + f), rate) * 0.60f * 32767.0f;
            if (sample > 16383.0f)
                sample = 16383.0f;
            if (sample < -16384.0f)
                sample = -16384.0f;
            out[f] = (int16_t)lrintf(sample);
        }
        return count;
    }
    const note_t *list = notes(s, &n);
    if (list == NULL || out == NULL || offset >= total)
        return 0;
    if (count > total - offset)
        count = total - offset;
    const float two_pi = 6.28318530718f;
    for (size_t f = 0; f < count; ++f) {
        float t = (float)(offset + f) / (float)rate, v = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            float u = t - list[i].start_ms / 1000.0f, len = list[i].length_ms / 1000.0f;
            if (u < 0.0f || u >= len)
                continue;
            /* Bell: a quick rise (no click), a decay, then a short fade to 0 at the end. */
            float env = (u < 0.004f ? u / 0.004f : 1.0f) * expf(-u / 0.12f);
            if (len - u < 0.010f)
                env *= (len - u) / 0.010f;
            float phase = two_pi * list[i].hz * u;
            v += env * (sinf(phase) + 0.25f * sinf(2.0f * phase));
        }
        float sample = v * 0.28f * 32767.0f; /* two notes overlapping stay under 0.5 full scale */
        if (sample > 16383.0f)
            sample = 16383.0f;
        if (sample < -16384.0f)
            sample = -16384.0f;
        out[f] = (int16_t)lrintf(sample);
    }
    return count;
}

uint8_t meshcore_sound_dac_volume(unsigned int volume)
{
    if (volume == 0)
        return 0xC0;
    if (volume >= 100)
        return 0x00;
    float db = 40.0f * log10f((float)volume / 100.0f); /* < 0 */
    long reg = lrintf(-2.0f * db);
    return (uint8_t)(reg > 0xC0 ? 0xC0 : reg);
}
