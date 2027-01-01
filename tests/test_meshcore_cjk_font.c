/* 1.0.9: the full set of common Chinese characters (fonts/zh-common.font):
 * the file of the repository is read and chained after the firmware's
 * Chinese fonts; damaged files are refused whole. */
#include "app/meshcore_cjk_file.h"
#include "app/meshcore_storage.h"
#include "ui/meshcore_cjk_font.h"
#include "ui/meshcore_typography.h"
#include "lvgl/lvgl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static uint8_t *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = n > 0 ? malloc((size_t)n) : NULL;
    if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) {
        free(data);
        data = NULL;
    }
    fclose(f);
    *size = data != NULL ? (size_t)n : 0;
    return data;
}

/* The glyph of a code point in one font, without its fallbacks. */
static bool has(const lv_font_t *font, uint32_t code)
{
    lv_font_glyph_dsc_t g;
    lv_font_t copy = *font;
    copy.fallback = NULL;
    return lv_font_get_glyph_dsc(&copy, &g, code, 0) && g.box_w > 0;
}

static bool shown(const lv_font_t *font, uint32_t code)
{
    lv_font_glyph_dsc_t g;
    return lv_font_get_glyph_dsc(font, &g, code, 0) && g.box_w > 0;
}

int main(void)
{
    lv_init();
    size_t size = 0;
    uint8_t *data = read_all(MESHCORE_SOURCE_DIR "/fonts/zh-common.font", &size);
    CHECK(data != NULL && size > 500000 && size <= MESHCORE_CJK_FILE_MAX);
    if (data == NULL)
        return 1;
    meshcore_cjk_file_t file;
    CHECK(meshcore_cjk_file_parse(data, size, &file) && file.font_count == 2);
    CHECK(file.fonts[0].size == 13 && file.fonts[1].size == 20 && file.fonts[0].count > 3000 &&
          file.fonts[0].count == file.fonts[1].count);
    meshcore_cjk_file_glyph_t g;
    CHECK(meshcore_cjk_file_glyph(&file.fonts[1], 0, &g) && g.code == file.fonts[1].first);
    CHECK(!meshcore_cjk_file_glyph(&file.fonts[1], file.fonts[1].count, &g));
    CHECK(meshcore_cjk_file_crc32((const uint8_t *)"123456789", 9) == 0xCBF43926U);

    /* Damaged copies: refused whole (CRC, cut, magic, size). */
    uint8_t *bad = malloc(size);
    CHECK(bad != NULL);
    memcpy(bad, data, size);
    bad[size / 2] ^= 0x40;
    CHECK(!meshcore_cjk_file_parse(bad, size, &file) && file.font_count == 0);
    memcpy(bad, data, size);
    CHECK(!meshcore_cjk_file_parse(bad, size - 100, &file));
    bad[0] = 'X';
    CHECK(!meshcore_cjk_file_parse(bad, size, &file));
    CHECK(!meshcore_cjk_file_parse(NULL, size, &file) && !meshcore_cjk_file_parse(data, 10, &file));
    CHECK(!meshcore_cjk_file_parse(data, size, NULL));
    /* A font header saying more glyphs than the file holds, CRC made right:
     * still refused by the bounds. */
    memcpy(bad, data, size);
    bad[8 + 4 + 8] = 0xFF;
    bad[8 + 4 + 9] = 0x70;
    uint32_t crc = meshcore_cjk_file_crc32(bad, size - 4);
    for (int i = 0; i < 4; ++i)
        bad[size - 4 + (size_t)i] = (uint8_t)(crc >> (8 * i));
    CHECK(!meshcore_cjk_file_parse(bad, size, &file));
    free(bad);

    char path[256];
    CHECK(meshcore_cjk_file_path("/sd", path, sizeof(path)) && strcmp(path, "/sd/core5/fonts/zh-common.font") == 0);
    CHECK(meshcore_cjk_file_dir("/sd", path, sizeof(path)) && strcmp(path, "/sd/core5/fonts") == 0);
    CHECK(!meshcore_cjk_file_path("", path, sizeof(path)) && !meshcore_cjk_file_path("/sd", path, 8));

    /* A character of the file: not in the firmware's fonts. */
    CHECK(meshcore_cjk_file_parse(data, size, &file)); /* the refusals above left it empty */
    CHECK(meshcore_cjk_file_glyph(&file.fonts[1], file.fonts[1].count / 2U, &g));
    const uint32_t rare = g.code;
    CHECK(meshcore_cjk_font_common(20) == NULL && meshcore_cjk_font_chars() == 0);

    /* Loading: from a storage root; a missing file changes nothing. */
    char root[] = "/tmp/meshcore-cjk-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(!meshcore_cjk_font_load(root) && meshcore_cjk_font_common(20) == NULL);
    CHECK(!meshcore_cjk_font_load(root)); /* once only */
    meshcore_cjk_font_unload();
    char dir[300];
    CHECK(meshcore_cjk_file_dir(root, dir, sizeof(dir)) && meshcore_storage_make_dirs(dir));
    CHECK(meshcore_cjk_file_path(root, path, sizeof(path)) && meshcore_storage_write_atomic(path, data, size));
    CHECK(meshcore_cjk_font_load(root) && meshcore_cjk_font_chars() == file.fonts[0].count);
    const lv_font_t *small = meshcore_cjk_font_common(13), *mid = meshcore_cjk_font_common(20);
    CHECK(small != NULL && mid != NULL && meshcore_cjk_font_common(40) == NULL);
    CHECK(has(small, rare) && has(mid, rare) && !has(mid, 'A') && mid->line_height == 25);

    /* Chained after the firmware's Chinese: a text font shows it now. */
    CHECK(shown(meshcore_typography_message(), rare));
    CHECK(shown(meshcore_typography_message(), 0x4E2D)); /* 中, the firmware's */
    CHECK(shown(meshcore_typography_message(), 0x2070)); /* 1.0.9: "⁰" (a Polish node name, issue #8) */
    CHECK(shown(meshcore_typography_title(), rare));  /* the titles: 40 px, 20 px, then the file */

    /* A damaged file on the storage: refused, nothing loaded. */
    meshcore_cjk_font_unload();
    data[100] ^= 1;
    CHECK(meshcore_storage_write_atomic(path, data, size));
    CHECK(!meshcore_cjk_font_load(root) && meshcore_cjk_font_common(20) == NULL && meshcore_cjk_font_chars() == 0);
    /* Taken over and freed when refused (ASan: no leak). */
    uint8_t *copy = malloc(size);
    CHECK(copy != NULL);
    memcpy(copy, data, size);
    CHECK(!meshcore_cjk_font_take(copy, size));
    CHECK(!meshcore_cjk_font_take(NULL, 0));
    unlink(path);
    rmdir(dir);
    snprintf(dir, sizeof(dir), "%s/core5", root);
    rmdir(dir);
    rmdir(root);
    free(data);
    meshcore_cjk_font_unload();
    if (failures == 0)
        printf("meshcore_cjk_font: ok\n");
    return failures == 0 ? 0 : 1;
}
