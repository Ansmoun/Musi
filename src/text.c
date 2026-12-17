/* text.c - fuentes por rol: display (Orbitron embebida), HUD (mono) y UI (sans).
 * Las rutas por rol vienen del tema (theme_get()->font_*): cambiar la fuente
 * no toca codigo. Fallback: Orbitron embebida en todos los roles. */
#include "text.h"
#include "fontdata.h"
#include "theme.h"
#include "diag.h"

#include <stdio.h>
#include <stdlib.h>

static Font g_fonts[TEXT_ROLE_COUNT];
static bool g_file_loaded[TEXT_ROLE_COUNT];   /* la cargo de archivo (puedo descargarla) */
static bool g_ready = false;

static void load_codepoints(int **out, int *out_n)
{
    int cap = 700, n = 0;
    int *cps = malloc(sizeof(int) * (size_t)cap);
    for (int c = 32; c <= 591 && n < cap; c++) cps[n++] = c;
    if (n < cap) cps[n++] = 0x2018;
    if (n < cap) cps[n++] = 0x2019;
    if (n < cap) cps[n++] = 0x201C;
    if (n < cap) cps[n++] = 0x201D;
    if (n < cap) cps[n++] = 0x2022;
    if (n < cap) cps[n++] = 0x2026;
    *out = cps;
    *out_n = n;
}

static void text_load_role(TextRole role, const char *path)
{
    static Font embedded;
    static bool embedded_ready = false;
    int *cps = NULL, n = 0;
    load_codepoints(&cps, &n);

    Font f = { 0 };
    if (path && path[0] && FileExists(path))
        f = LoadFontEx(path, 48, cps, n);

    if (f.texture.id > 0) {
        if (g_file_loaded[role]) UnloadFont(g_fonts[role]);
        g_fonts[role] = f;
        g_file_loaded[role] = true;
        SetTextureFilter(g_fonts[role].texture, TEXTURE_FILTER_BILINEAR);
        diag_step("fuente[%d]: %s (atlas %dx%d)", (int)role, path,
                  g_fonts[role].texture.width, g_fonts[role].texture.height);
    } else {
        if (path && path[0])
            diag_step("fuente[%d]: %s no disponible, uso Orbitron embebida",
                      (int)role, path);
        if (!embedded_ready) {
            embedded = LoadFontFromMemory(".ttf", MUSI_FONT_DATA, (int)MUSI_FONT_SIZE,
                                          48, cps, n);
            SetTextureFilter(embedded.texture, TEXTURE_FILTER_BILINEAR);
            embedded_ready = true;
            diag_step("fuente: Orbitron embebida (atlas %dx%d)",
                      embedded.texture.width, embedded.texture.height);
        }
        g_fonts[role] = embedded;   /* la embebida nunca se descarga */
        g_file_loaded[role] = false;
    }
    free(cps);
}

void text_init(void)
{
    text_load_role(TEXT_UI, NULL);
    text_load_role(TEXT_HUD, NULL);
    text_load_role(TEXT_DISPLAY, NULL);
    g_ready = true;
}

void text_reload(void)
{
    if (!g_ready) { text_init(); return; }
    const Theme *t = theme_get();
    text_load_role(TEXT_UI, t->font_ui[0] ? t->font_ui : NULL);
    text_load_role(TEXT_HUD, t->font_hud[0] ? t->font_hud : NULL);
    text_load_role(TEXT_DISPLAY, t->font_display[0] ? t->font_display : NULL);
}

void text_draw(const char *s, int x, int y, int size, Color c)
{
    text_draw_role(TEXT_UI, s, x, y, size, c);
}

void text_draw_role(TextRole role, const char *s, int x, int y, int size, Color c)
{
    if (!g_ready) { DrawText(s, x, y, size, c); return; }
    if (role < 0 || role >= TEXT_ROLE_COUNT) role = TEXT_UI;
    DrawTextEx(g_fonts[role], s, (Vector2){ (float)x, (float)y }, (float)size,
               (float)size * 0.03f, c);
}

void text_draw_centered(const char *s, int cx, int y, int size, Color c)
{
    text_draw(s, cx - text_measure(s, size) / 2, y, size, c);
}

int text_measure(const char *s, int size)
{
    return text_measure_role(TEXT_UI, s, size);
}

int text_measure_role(TextRole role, const char *s, int size)
{
    if (!g_ready) return MeasureText(s, size);
    if (role < 0 || role >= TEXT_ROLE_COUNT) role = TEXT_UI;
    Vector2 v = MeasureTextEx(g_fonts[role], s, (float)size, (float)size * 0.03f);
    return (int)(v.x + 0.5f);
}
