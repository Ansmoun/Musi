/* platform_input.c - teclado en pantalla, boton atras y texto por plataforma */
#include "platform_input.h"

#include "diag.h"

#include <raylib.h>
#include <stdlib.h>

bool ui_back_pressed(void)
{
    return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK);
}

/* traduccion pura tecla raylib -> caracter (testeable en PC): en Android el
 * IME entrega eventos de tecla fisica y raylib no rellena la cola de chars */
int platform_key_to_char(int k, bool shift)
{
    if (k < 32) return 0;
    if (k >= KEY_A && k <= KEY_Z) return (k - KEY_A) + (shift ? 'A' : 'a');
    if (k >= KEY_ZERO && k <= KEY_NINE) {
        if (!shift) return (k - KEY_ZERO) + '0';
        static const char SIMB[] = { ')', '!', '@', '#', '$', '%', '^', '&', '*', '(' };
        return SIMB[k - KEY_ZERO];
    }
    switch (k) {
    case KEY_SPACE:        return ' ';
    case KEY_MINUS:        return shift ? '_' : '-';
    case KEY_EQUAL:        return shift ? '+' : '=';
    case KEY_PERIOD:       return shift ? '>' : '.';
    case KEY_COMMA:        return shift ? '<' : ',';
    case KEY_SLASH:        return shift ? '?' : '/';
    case KEY_SEMICOLON:    return shift ? ':' : ';';
    case KEY_APOSTROPHE:   return shift ? '"' : '\'';
    case KEY_LEFT_BRACKET: return shift ? '{' : '[';
    case KEY_RIGHT_BRACKET:return shift ? '}' : ']';
    case KEY_BACKSLASH:    return shift ? '|' : '\\';
    case KEY_GRAVE:        return shift ? '~' : '`';
    default:               return 0;
    }
}

/* registro de eventos de teclado para el test de input en Android: cada flanco
 * de subida queda en el log de arranque ("que se pulso vs que recibio el
 * juego"); en escritorio solo con MUSI_INPUT_LOG=1 */
void input_diag_frame(void)
{
    static int activado = -1;
    if (activado < 0) {
#if defined(PLATFORM_ANDROID)
        activado = 1;
#else
        activado = getenv("MUSI_INPUT_LOG") ? 1 : 0;
#endif
    }
    if (!activado) return;

    static bool prev[342] = { 0 };
    static bool init = false;
    if (!init) {
        for (int k = 0; k < 342; k++) prev[k] = IsKeyDown(k);
        init = true;
        return;
    }
    for (int k = 1; k < 342; k++) {
        bool now = IsKeyDown(k);
        if (now && !prev[k]) diag_step("input: tecla %d PULSADA (char='%c')", k,
                                       platform_key_to_char(k, IsKeyDown(KEY_LEFT_SHIFT) ||
                                                            IsKeyDown(KEY_RIGHT_SHIFT)) ?: '?');
        prev[k] = now;
    }
}

#if defined(PLATFORM_ANDROID)

#include <android_native_app_glue.h>

struct android_app *GetAndroidApp(void);

static struct android_app *android_app(void)
{
    struct android_app *app = GetAndroidApp();
    return app && app->activity ? app : NULL;
}

void platform_keyboard_show(void)
{
    struct android_app *app = android_app();
    if (app)
        /* FORCED: IMPLICIT suele ser ignorado por los IME en Android 12+ */
        ANativeActivity_showSoftInput(app->activity,
                                      ANATIVEACTIVITY_SHOW_SOFT_INPUT_FORCED);
}

void platform_keyboard_hide(void)
{
    struct android_app *app = android_app();
    if (app)
        ANativeActivity_hideSoftInput(app->activity,
                                      ANATIVEACTIVITY_HIDE_SOFT_INPUT_NOT_ALWAYS);
}

/* raylib-Android no rellena charPressedQueue: traducir las teclas del
 * teclado virtual a caracteres; las teclas de navegacion devuelven 0 */
int platform_next_char(void)
{
    int c = GetCharPressed();
    if (c > 0) return c;

    int k = GetKeyPressed();
    if (k <= 0) return 0;
    bool sh = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    return platform_key_to_char(k, sh);
}

#else

void platform_keyboard_show(void) {}
void platform_keyboard_hide(void) {}

int platform_next_char(void)
{
    return GetCharPressed();
}

#endif
