#include "meshcore_tiles.h"
#include "meshcore_geo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef MESHCORE_TILES_ALLOC /* the firmware can route it to PSRAM */
#define MESHCORE_TILES_ALLOC(size) malloc(size)
#define MESHCORE_TILES_FREE(pointer) free(pointer)
#endif

/* Exact key: zoom ≤ 17, so x and y < 2^17 fit in 20 bits each. */
static uint64_t pack(unsigned int z, uint32_t x, uint32_t y)
{
    return ((uint64_t)z << 40) | ((uint64_t)x << 20) | (uint64_t)y;
}

bool meshcore_tiles_init(meshcore_tiles_t *t, const char *root, size_t slot_count)
{
    if (t == NULL || root == NULL || strlen(root) >= sizeof(t->root) || slot_count == 0)
        return false;
    memset(t, 0, sizeof(*t));
    memcpy(t->root, root, strlen(root) + 1U);
    t->slots = calloc(slot_count, sizeof(*t->slots));
    if (t->slots == NULL)
        return false;
    t->slot_count = slot_count;
    for (size_t i = 0; i < slot_count; ++i) {
        t->slots[i].pixels = MESHCORE_TILES_ALLOC(MESHCORE_TILE_BYTES);
        if (t->slots[i].pixels == NULL) {
            meshcore_tiles_free(t);
            return false;
        }
    }
    return true;
}

void meshcore_tiles_free(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    for (size_t i = 0; t->slots != NULL && i < t->slot_count; ++i)
        MESHCORE_TILES_FREE(t->slots[i].pixels);
    free(t->slots);
    t->slots = NULL;
    t->slot_count = 0;
}

void meshcore_tiles_forget(meshcore_tiles_t *t)
{
    if (t == NULL)
        return;
    for (size_t i = 0; i < t->slot_count; ++i)
        t->slots[i].valid = false;
    t->missing_count = t->missing_next = 0;
}

bool meshcore_tiles_decode(const uint8_t *data, size_t size, uint16_t pixels[MESHCORE_TILE_PIXELS])
{
    if (data == NULL || pixels == NULL)
        return false;
    const uint8_t *body = data;
    if (size == MESHCORE_TILE_HEADER + MESHCORE_TILE_BYTES) {
        static const uint8_t zero[3] = {0, 0, 0};
        if (memcmp(data, "C5T1", 4) != 0 || data[4] != 0x00 || data[5] != 0x01 || data[6] != 0x00 ||
            data[7] != 0x01 || data[8] != 1 || memcmp(data + 9, zero, 3) != 0)
            return false;
        body = data + MESHCORE_TILE_HEADER;
    } else if (size != MESHCORE_TILE_BYTES) {
        return false;
    }
    for (size_t i = 0; i < MESHCORE_TILE_PIXELS; ++i)
        pixels[i] = (uint16_t)(body[2 * i] | (body[2 * i + 1] << 8));
    return true;
}

static bool path_of(const meshcore_tiles_t *t, unsigned int z, uint32_t x, uint32_t y, char *out, size_t size)
{
    int n = snprintf(out, size, "%s/%u/%lu/%lu.bin", t->root, z, (unsigned long)x, (unsigned long)y);
    return n > 0 && (size_t)n < size;
}

/* Reads the file straight into the slot (header checked first). */
static bool load(meshcore_tiles_t *t, unsigned int z, uint32_t x, uint32_t y, uint16_t *pixels)
{
    char path[MESHCORE_TILES_ROOT_SIZE + 48];
    if (!path_of(t, z, x, y, path, sizeof(path)))
        return false;
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    bool ok = false;
    long size = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        size = ftell(f);
    if ((size == MESHCORE_TILE_BYTES || size == MESHCORE_TILE_HEADER + MESHCORE_TILE_BYTES) &&
        fseek(f, 0, SEEK_SET) == 0) {
        uint8_t header[MESHCORE_TILE_HEADER];
        bool header_ok = true;
        if (size != MESHCORE_TILE_BYTES) {
            header_ok = fread(header, 1, sizeof(header), f) == sizeof(header);
            static const uint8_t expected[MESHCORE_TILE_HEADER] = {'C', '5', 'T', '1', 0x00, 0x01, 0x00, 0x01, 1, 0, 0, 0};
            header_ok = header_ok && memcmp(header, expected, sizeof(expected)) == 0;
        }
        /* Little-endian bytes: on a little-endian CPU (ESP32-P4, x86, ARM)
         * the file is the pixel array itself; otherwise swap. */
        if (header_ok && fread(pixels, 1, MESHCORE_TILE_BYTES, f) == MESHCORE_TILE_BYTES) {
            const uint16_t probe = 1;
            if (*(const uint8_t *)&probe == 0)
                for (size_t i = 0; i < MESHCORE_TILE_PIXELS; ++i)
                    pixels[i] = (uint16_t)((pixels[i] >> 8) | (pixels[i] << 8));
            ok = true;
        }
    }
    fclose(f);
    return ok;
}

static bool known_missing(const meshcore_tiles_t *t, uint64_t key)
{
    for (size_t i = 0; i < t->missing_count; ++i)
        if (t->missing[i] == key)
            return true;
    return false;
}

const uint16_t *meshcore_tiles_get(meshcore_tiles_t *t, unsigned int z, uint32_t x, uint32_t y)
{
    if (t == NULL || t->slots == NULL || z > MESHCORE_GEO_MAX_ZOOM)
        return NULL;
    uint32_t n = 1u << z;
    if (x >= n || y >= n)
        return NULL;
    uint64_t key = pack(z, x, y);
    meshcore_tile_slot_t *victim = &t->slots[0];
    for (size_t i = 0; i < t->slot_count; ++i) {
        meshcore_tile_slot_t *s = &t->slots[i];
        if (s->valid && s->key == key) {
            s->used = ++t->clock;
            return s->pixels;
        }
        if (!s->valid || (victim->valid && s->used < victim->used))
            victim = s;
    }
    if (known_missing(t, key))
        return NULL;
    ++t->loads;
    victim->valid = false;
    if (!load(t, z, x, y, victim->pixels)) {
        ++t->failures;
        t->missing[t->missing_next] = key;
        t->missing_next = (t->missing_next + 1U) % (sizeof(t->missing) / sizeof(t->missing[0]));
        if (t->missing_count < sizeof(t->missing) / sizeof(t->missing[0]))
            ++t->missing_count;
        return NULL;
    }
    victim->valid = true;
    victim->key = key;
    victim->used = ++t->clock;
    return victim->pixels;
}

bool meshcore_tiles_has_zoom(const meshcore_tiles_t *t, unsigned int z)
{
    if (t == NULL || t->root[0] == '\0')
        return false;
    char path[MESHCORE_TILES_ROOT_SIZE + 8];
    int n = snprintf(path, sizeof(path), "%s/%u", t->root, z);
    struct stat st;
    return n > 0 && (size_t)n < sizeof(path) && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}
