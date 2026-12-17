/* theme.c - temas data-driven: assets/themes/<nombre>.theme
 * Formato: lineas "clave = valor". Colores #RRGGBB o #RRGGBBAA.
 * Fallback: tema sobrio compilado (el juego funciona sin assets/themes). */
#include "theme.h"
#include "diag.h"

#include <stdio.h>
#include <string.h>

static Theme g_theme;
static bool  g_loaded = false;

/* tema sobrio por defecto (docs/DIRECCION-VISUAL.md) */
static void theme_builtin(Theme *t)
{
    memset(t, 0, sizeof(*t));
    snprintf(t->name, sizeof(t->name), "sobrio");
    t->bg          = (Color){ 0x0B, 0x0C, 0x10, 255 };
    t->panel       = (Color){ 0x14, 0x16, 0x1C, 240 };
    t->panel_hi    = (Color){ 255, 255, 255, 12 };
    t->border      = (Color){ 0x2A, 0x2E, 0x38, 210 };
    t->text        = (Color){ 0xE8, 0xEA, 0xED, 255 };
    t->text_sub    = (Color){ 0x9A, 0xA0, 0xA6, 255 };
    t->accent      = (Color){ 0xC8, 0xCD, 0xD8, 255 };
    t->accent_soft = (Color){ 0xC8, 0xCD, 0xD8, 70 };
    t->gold        = (Color){ 0xD9, 0xB4, 0x5B, 255 };
    t->lane[0]     = (Color){ 0xA9, 0x8F, 0xE8, 255 };
    t->lane[1]     = (Color){ 0x6F, 0xB8, 0xE8, 255 };
    t->lane[2]     = (Color){ 0xE8, 0xCE, 0x7A, 255 };
    t->lane[3]     = (Color){ 0xE8, 0x87, 0xA8, 255 };
    t->lane[4]     = (Color){ 0x85, 0xE0, 0xA6, 255 };
    t->judg[0]     = (Color){ 0x7D, 0xE8, 0xC8, 255 };
    t->judg[1]     = (Color){ 0x6F, 0xA8, 0xDC, 255 };
    t->judg[2]     = (Color){ 0xE0, 0xB4, 0x5E, 255 };
    t->judg[3]     = (Color){ 0xE8, 0x6A, 0x72, 255 };
}

static bool parse_hex(const char *s, Color *out)
{
    if (s[0] == '#') s++;
    size_t n = strlen(s);
    if (n != 6 && n != 8) return false;
    for (size_t i = 0; i < n; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f') ||
              (s[i] >= 'A' && s[i] <= 'F')))
            return false;
    unsigned v = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        unsigned d = c <= '9' ? (unsigned)(c - '0')
                              : (unsigned)((c | 0x20) - 'a' + 10);
        v = v * 16u + d;
    }
    if (n == 6) v = (v << 8) | 0xFFu;
    *out = (Color){
        (unsigned char)((v >> 24) & 0xFF), (unsigned char)((v >> 16) & 0xFF),
        (unsigned char)((v >> 8) & 0xFF),  (unsigned char)(v & 0xFF)
    };
    return true;
}

static void theme_apply_line(Theme *t, const char *key, const char *val)
{
    Color c;
    if (parse_hex(val, &c)) {
        if      (!strcmp(key, "bg"))          t->bg = c;
        else if (!strcmp(key, "panel"))       t->panel = c;
        else if (!strcmp(key, "panel_hi"))    t->panel_hi = c;
        else if (!strcmp(key, "border"))      t->border = c;
        else if (!strcmp(key, "text"))        t->text = c;
        else if (!strcmp(key, "text_sub"))    t->text_sub = c;
        else if (!strcmp(key, "accent"))      t->accent = c;
        else if (!strcmp(key, "accent_soft")) t->accent_soft = c;
        else if (!strcmp(key, "gold"))        t->gold = c;
        else if (!strcmp(key, "lane0"))       t->lane[0] = c;
        else if (!strcmp(key, "lane1"))       t->lane[1] = c;
        else if (!strcmp(key, "lane2"))       t->lane[2] = c;
        else if (!strcmp(key, "lane3"))       t->lane[3] = c;
        else if (!strcmp(key, "lane4"))       t->lane[4] = c;
        else if (!strcmp(key, "judg_perfect")) t->judg[0] = c;
        else if (!strcmp(key, "judg_great"))   t->judg[1] = c;
        else if (!strcmp(key, "judg_good"))    t->judg[2] = c;
        else if (!strcmp(key, "judg_miss"))    t->judg[3] = c;
        return;
    }
    if      (!strcmp(key, "font_display")) snprintf(t->font_display, sizeof(t->font_display), "%s", val);
    else if (!strcmp(key, "font_hud"))     snprintf(t->font_hud, sizeof(t->font_hud), "%s", val);
    else if (!strcmp(key, "font_ui"))      snprintf(t->font_ui, sizeof(t->font_ui), "%s", val);
}

static bool theme_load_file(Theme *t, const char *name)
{
    char path[300];
    snprintf(path, sizeof(path), "assets/themes/%s.theme", name);
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char *nl = strpbrk(line, "\r\n");
        if (nl) *nl = 0;
        char *hash = strchr(line, '#');
        if (hash && strcspn(line, "#") == 0) continue; /* comentario */
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line;
        while (*key == ' ' || *key == '\t') key++;
        char *kend = key + strlen(key);
        while (kend > key && (kend[-1] == ' ' || kend[-1] == '\t')) *--kend = 0;
        char *val = eq + 1;
        while (*val == ' ' || *val == '\t') val++;
        if (key[0] && val[0]) theme_apply_line(t, key, val);
    }
    fclose(f);
    snprintf(t->name, sizeof(t->name), "%s", name);
    return true;
}

void theme_init(const char *name)
{
    theme_builtin(&g_theme);
    bool ok = false;
    if (name && name[0])
        ok = theme_load_file(&g_theme, name);
    else
        ok = theme_load_file(&g_theme, "sobrio");   /* default del disco (incluye fuentes) */
    if (!ok) snprintf(g_theme.name, sizeof(g_theme.name), "sobrio");
    diag_step("tema: %s%s", g_theme.name,
              ok ? " (assets/themes)" : " (compilado; pedido no encontrado)");
    g_loaded = true;
}

void theme_set(const char *name)
{
    Theme t;
    theme_builtin(&t);
    if (!name || !name[0] || !theme_load_file(&t, name)) return;
    g_theme = t;
    diag_step("tema: cambiado a %s", name);
}

const Theme *theme_get(void)
{
    if (!g_loaded) theme_init("");
    return &g_theme;
}

const char *theme_current_name(void)
{
    return g_theme.name;
}

int theme_available(char names[][THEME_NAME_MAX], int cap)
{
    if (!DirectoryExists("assets/themes")) return 0;
    FilePathList files = LoadDirectoryFiles("assets/themes");
    int n = 0;
    for (unsigned i = 0; i < files.count && n < cap; i++) {
        const char *fn = GetFileName(files.paths[i]);
        if (!IsFileExtension(fn, ".theme")) continue;
        char base[THEME_NAME_MAX];
        snprintf(base, sizeof(base), "%s", fn);
        char *dot = strrchr(base, '.');
        if (dot) *dot = 0;
        snprintf(names[n++], THEME_NAME_MAX, "%s", base);
    }
    UnloadDirectoryFiles(files);
    return n;
}
