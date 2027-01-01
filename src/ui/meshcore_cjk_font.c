#include "meshcore_cjk_font.h"
#include "app/meshcore_cjk_file.h"
#include "app/meshcore_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One LVGL font per size of the file; everything points into the file's
 * copy (PSRAM on the Tab5: about 0.9 MB), kept as long as CORE5 runs. */
typedef struct {
    lv_font_t font;
    lv_font_fmt_txt_dsc_t dsc;
    lv_font_fmt_txt_cmap_t cmap;
    lv_font_fmt_txt_glyph_dsc_t * glyphs; /* count + 1: LVGL's glyph 0 is none */
    uint16_t * list;
    unsigned int size;
} loaded_t;

static struct {
    uint8_t * data;
    loaded_t fonts[MESHCORE_CJK_FILE_FONTS];
    unsigned int count;
    uint32_t chars;
    bool tried, ready;
} cjk;

void meshcore_cjk_font_unload(void)
{
    for(unsigned int i = 0; i < MESHCORE_CJK_FILE_FONTS; ++i) {
        free(cjk.fonts[i].glyphs);
        free(cjk.fonts[i].list);
    }
    free(cjk.data);
    memset(&cjk, 0, sizeof(cjk));
}

static bool build(loaded_t * l, const meshcore_cjk_file_font_t * f)
{
    memset(l, 0, sizeof(*l));
    /* The sparse list holds 16-bit offsets from the first code point. */
    l->glyphs = calloc((size_t)f->count + 1U, sizeof(*l->glyphs));
    l->list = calloc(f->count, sizeof(*l->list));
    if(l->glyphs == NULL || l->list == NULL)
        return false;
    for(uint32_t i = 0; i < f->count; ++i) {
        meshcore_cjk_file_glyph_t g;
        if(!meshcore_cjk_file_glyph(f, i, &g) || g.code - f->first > UINT16_MAX)
            return false;
        l->glyphs[i + 1].bitmap_index = g.bitmap_index;
        l->glyphs[i + 1].adv_w = g.adv_w;
        l->glyphs[i + 1].box_w = g.box_w;
        l->glyphs[i + 1].box_h = g.box_h;
        l->glyphs[i + 1].ofs_x = g.ofs_x;
        l->glyphs[i + 1].ofs_y = g.ofs_y;
        l->list[i] = (uint16_t)(g.code - f->first);
    }
    meshcore_cjk_file_glyph_t last;
    if(!meshcore_cjk_file_glyph(f, f->count - 1U, &last))
        return false;
    l->cmap.range_start = f->first;
    l->cmap.range_length = (uint16_t)(last.code - f->first + 1U);
    l->cmap.glyph_id_start = 1;
    l->cmap.unicode_list = l->list;
    l->cmap.glyph_id_ofs_list = NULL;
    l->cmap.list_length = (uint16_t)f->count;
    l->cmap.type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY;
    l->dsc.glyph_bitmap = f->bitmap;
    l->dsc.glyph_dsc = l->glyphs;
    l->dsc.cmaps = &l->cmap;
    l->dsc.cmap_num = 1;
    l->dsc.bpp = 4;
    l->dsc.bitmap_format = 0;
    l->font.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt;
    l->font.get_glyph_bitmap = lv_font_get_bitmap_fmt_txt;
    l->font.line_height = f->line_height;
    l->font.base_line = f->base_line;
    l->font.subpx = LV_FONT_SUBPX_NONE;
    l->font.static_bitmap = 1;
    l->font.dsc = &l->dsc;
    l->size = f->size;
    return true;
}

bool meshcore_cjk_font_take(uint8_t * data, size_t size)
{
    meshcore_cjk_font_unload();
    meshcore_cjk_file_t file;
    if(data == NULL || !meshcore_cjk_file_parse(data, size, &file)) {
        free(data);
        return false;
    }
    cjk.data = data;
    for(unsigned int i = 0; i < file.font_count; ++i) {
        /* range_length is 16 bits: a file wider than that is refused. */
        meshcore_cjk_file_glyph_t last;
        if(!meshcore_cjk_file_glyph(&file.fonts[i], file.fonts[i].count - 1U, &last) ||
           last.code - file.fonts[i].first > UINT16_MAX - 1U || !build(&cjk.fonts[i], &file.fonts[i])) {
            meshcore_cjk_font_unload();
            return false;
        }
        cjk.chars = file.fonts[i].count > cjk.chars ? file.fonts[i].count : cjk.chars;
    }
    cjk.count = file.font_count;
    cjk.tried = cjk.ready = true;
    return true;
}

bool meshcore_cjk_font_load(const char * root)
{
    if(cjk.tried)
        return cjk.ready;
    cjk.tried = true;
    char path[MESHCORE_STORAGE_PATH_SIZE + 48];
    if(root == NULL || !meshcore_cjk_file_path(root, path, sizeof(path)))
        return false;
    FILE * f = fopen(path, "rb");
    if(f == NULL)
        return false;
    uint8_t * data = NULL;
    long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if(size > 0 && (unsigned long)size <= MESHCORE_CJK_FILE_MAX && fseek(f, 0, SEEK_SET) == 0 &&
       (data = malloc((size_t)size)) != NULL && fread(data, 1, (size_t)size, f) != (size_t)size) {
        free(data);
        data = NULL;
    }
    fclose(f);
    if(data == NULL) {
        LV_LOG_WARN("Chinese characters: %s unreadable", path);
        return false;
    }
    bool ok = meshcore_cjk_font_take(data, (size_t)size);
    cjk.tried = true;
    if(!ok)
        LV_LOG_WARN("Chinese characters: %s refused (damaged or not a CORE5 font)", path);
    return ok;
}

const lv_font_t * meshcore_cjk_font_common(unsigned int size)
{
    for(unsigned int i = 0; cjk.ready && i < cjk.count; ++i)
        if(cjk.fonts[i].size == size)
            return &cjk.fonts[i].font;
    return NULL;
}

uint32_t meshcore_cjk_font_chars(void) { return cjk.chars; }
