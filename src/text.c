/* text.c - embedded Orbitron font wrapper */
#include "text.h"
#include "fontdata.h"

#include "diag.h"
#include <stdio.h>
#include <stdlib.h>

static Font g_font;
static bool g_loaded = false;

void text_init(void)
{
    /* latin + latin-1 + punctuation needed for Spanish UI text */
    int cp_count = 0;
    int *cps = malloc(sizeof(int) * 700);
    for (int c = 32; c <= 591; c++) cps[cp_count++] = c;
    cps[cp_count++] = 0x2018; cps[cp_count++] = 0x2019;
    cps[cp_count++] = 0x201C; cps[cp_count++] = 0x201D;
    cps[cp_count++] = 0x2022; cps[cp_count++] = 0x2026;

    int *heap_cps = malloc(sizeof(int) * cp_count);
    for (int i = 0; i < cp_count; i++) heap_cps[i] = cps[i];
    free(cps);

    diag_step("fuente: antes LoadFontFromMemory (%d codepoints, %.1fkB ttf)",
              cp_count, (double)MUSI_FONT_SIZE / 1024.0);
    g_font = LoadFontFromMemory(".ttf", MUSI_FONT_DATA, (int)MUSI_FONT_SIZE, 48, heap_cps, cp_count);
    diag_step("fuente: atlas %dx%d, %d glyphs",
              g_font.texture.width, g_font.texture.height, g_font.glyphCount);
    free(heap_cps);
    SetTextureFilter(g_font.texture, TEXTURE_FILTER_BILINEAR);
    g_loaded = true;
}

void text_draw(const char *s, int x, int y, int size, Color c)
{
    if (!g_loaded) { DrawText(s, x, y, size, c); return; }
    DrawTextEx(g_font, s, (Vector2){ (float)x, (float)y }, (float)size,
               (float)size * 0.03f, c);
}

void text_draw_centered(const char *s, int cx, int y, int size, Color c)
{
    text_draw(s, cx - text_measure(s, size) / 2, y, size, c);
}

int text_measure(const char *s, int size)
{
    if (!g_loaded) return MeasureText(s, size);
    Vector2 v = MeasureTextEx(g_font, s, (float)size, (float)size * 0.03f);
    return (int)(v.x + 0.5f);
}
