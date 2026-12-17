/* platform_input.h - entrada dependiente de plataforma (teclado virtual,
 * boton atras de Android, texto) + coordenadas de puntero en espacio virtual */
#ifndef MUSI_PLATFORM_INPUT_H
#define MUSI_PLATFORM_INPUT_H

#include <raylib.h>
#include <stdbool.h>

/* ESC o el boton atras del sistema (Android KEY_BACK) */
bool ui_back_pressed(void);

/* teclado en pantalla (Android: no-ops en escritorio) */
void platform_keyboard_show(void);
void platform_keyboard_hide(void);

/* siguiente caracter introducido (GetCharPressed; en Android traduce las
 * teclas del teclado virtual porque raylib no llena la cola de chars) */
int platform_next_char(void);

/* traduccion pura tecla raylib -> caracter (sin estado, testeable en PC) */
int platform_key_to_char(int k, bool shift);

/* registro de eventos de teclado en el log (Android siempre; escritorio con
 * MUSI_INPUT_LOG=1): test de input "que se pulso vs que recibio el juego" */
void input_diag_frame(void);

/* posicion del raton/primer toque transformada al espacio virtual de la UI
 * (en Android el juego se renderiza a un lienzo 720xH y se escala a pantalla) */
Vector2 ui_mouse_virt(void);
Vector2 ui_touch_virt(int index);

/* dimensiones del lienzo de la UI (virtuales en Android, reales en escritorio) */
int ui_w(void);
int ui_h(void);

#endif
