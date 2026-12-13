/* Helper of supplement.py: one glyph as FreeType renders it for lv_font_conv
 * 1.5.3 (light autohinting). Prints the unhinted advance (16.16), the box
 * and the 8-bit coverage. Usage: ft_render font.ttf size codepoint */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    FT_Library lib;
    FT_Face face;
    if (argc != 4 || FT_Init_FreeType(&lib) != 0 || FT_New_Face(lib, argv[1], 0, &face) != 0)
        return 1;
    if (FT_Set_Pixel_Sizes(face, 0, (FT_UInt)atoi(argv[2])) != 0 ||
        FT_Load_Char(face, strtoul(argv[3], NULL, 0), FT_LOAD_RENDER | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT) != 0)
        return 2;
    FT_GlyphSlot g = face->glyph;
    printf("%ld %u %u %d %d\n", (long)g->linearHoriAdvance, g->bitmap.width, g->bitmap.rows, g->bitmap_left, g->bitmap_top);
    for (unsigned int y = 0; y < g->bitmap.rows; ++y) {
        for (unsigned int x = 0; x < g->bitmap.width; ++x)
            printf("%u ", g->bitmap.buffer[y * (unsigned int)g->bitmap.pitch + x]);
        printf("\n");
    }
    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}
