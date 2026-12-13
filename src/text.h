/* text.h - sistema de fuentes por rol (data-driven via tema) */
#ifndef MUSI_TEXT_H
#define MUSI_TEXT_H

#include <raylib.h>

typedef enum {
    TEXT_UI = 0,       /* texto general: listas, opciones, ayuda */
    TEXT_HUD,          /* numeros y contadores (monoespaciada: no baila) */
    TEXT_DISPLAY,      /* titulos, logo, juicios y rank */
    TEXT_ROLE_COUNT
} TextRole;

void text_init(void);                                   /* tras InitWindow */
void text_reload(void);   /* relee las fuentes del tema activo */
void text_draw(const char *s, int x, int y, int size, Color c);   /* rol UI */
void text_draw_role(TextRole role, const char *s, int x, int y, int size, Color c);
void text_draw_centered(const char *s, int cx, int y, int size, Color c);
int  text_measure(const char *s, int size);
int  text_measure_role(TextRole role, const char *s, int size);

#endif
