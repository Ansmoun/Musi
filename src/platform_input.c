/* platform_input.c - teclado en pantalla, boton atras y texto por plataforma */
#include "platform_input.h"

#include <raylib.h>

bool ui_back_pressed(void)
{
    return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK);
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
    if (k < 32) return 0;
    bool sh = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (k >= KEY_A && k <= KEY_Z) return (k - KEY_A) + (sh ? 'A' : 'a');
    if (k >= KEY_ZERO && k <= KEY_NINE && !sh) return (k - KEY_ZERO) + '0';
    switch (k) {
    case KEY_SPACE:      return ' ';
    case KEY_MINUS:      return sh ? '_' : '-';
    case KEY_EQUAL:      return '=';
    case KEY_PERIOD:     return '.';
    case KEY_COMMA:      return ',';
    case KEY_SLASH:      return '/';
    case KEY_SEMICOLON:  return ';';
    case KEY_APOSTROPHE: return '\'';
    default:             return 0;
    }
}

#else

void platform_keyboard_show(void) {}
void platform_keyboard_hide(void) {}

int platform_next_char(void)
{
    return GetCharPressed();
}

#endif
