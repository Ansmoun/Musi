/* theme.h - temas data-driven (assets/themes/<nombre>.theme) */
#ifndef MUSI_THEME_H
#define MUSI_THEME_H

#include <raylib.h>

#define THEME_MAX_LANES 5
#define THEME_NAME_MAX  40

typedef struct {
    char  name[THEME_NAME_MAX];
    Color bg, panel, panel_hi, border;
    Color text, text_sub, accent, accent_soft, gold;
    Color lane[THEME_MAX_LANES];   /* color por carril (solo notas/receptores) */
    Color judg[4];                 /* PERFECT, GREAT, GOOD, MISS */
    char  font_display[128];       /* ruta ttf; vacio = Orbitron embebida */
    char  font_hud[128];
    char  font_ui[128];
} Theme;

/* carga el tema pedido; si no existe o falla, queda el sobrio compilado */
void        theme_init(const char *name);
/* cambio en caliente (menus); si el tema no existe, deja el actual */
void        theme_set(const char *name);
const Theme *theme_get(void);
const char *theme_current_name(void);
/* lista los temas de assets/themes/ (nombres sin extension); devuelve cuantos */
int         theme_available(char names[][THEME_NAME_MAX], int cap);

#endif
