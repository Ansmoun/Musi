/* test_platform_input.c - traduccion tecla->caracter y cola de texto
 * (regresion del teclado Android: raylib no llena charPressedQueue y las
 * teclas sin mapear no deben perderse) */
#include "../src/platform_input.h"

#include <assert.h>
#include <stdio.h>

/* helpers de los stubs */
void stub_key_set(int key, bool down);
void stub_key_push(int key);
void stub_char_push(int c);

static int fallos = 0;
#define CHECK(cond) do { \
    if (!(cond)) { printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); fallos++; } \
} while (0)

static void test_letras(void)
{
    CHECK(platform_key_to_char(KEY_D, false) == 'd');
    CHECK(platform_key_to_char(KEY_D, true) == 'D');
    CHECK(platform_key_to_char(KEY_Z, false) == 'z');
    CHECK(platform_key_to_char(KEY_A, true) == 'A');
}

static void test_digitos_simbolos(void)
{
    CHECK(platform_key_to_char(KEY_ONE, false) == '1');
    CHECK(platform_key_to_char(KEY_ONE, true) == '!');
    CHECK(platform_key_to_char(KEY_NINE, true) == '(');
    CHECK(platform_key_to_char(KEY_ZERO, true) == ')');
    CHECK(platform_key_to_char(KEY_SPACE, false) == ' ');
    CHECK(platform_key_to_char(KEY_MINUS, false) == '-');
    CHECK(platform_key_to_char(KEY_MINUS, true) == '_');
    CHECK(platform_key_to_char(KEY_SLASH, true) == '?');
    CHECK(platform_key_to_char(KEY_SEMICOLON, true) == ':');
    CHECK(platform_key_to_char(KEY_APOSTROPHE, true) == '"');
    CHECK(platform_key_to_char(KEY_LEFT_BRACKET, false) == '[');
    CHECK(platform_key_to_char(KEY_GRAVE, true) == '~');
}

static void test_navegacion_no_caracter(void)
{
    /* las teclas de navegacion/escape no producen caracter (pero en
     * platform_next_char ya no se pierden: quedan para IsKeyPressed) */
    CHECK(platform_key_to_char(KEY_UP, false) == 0);
    CHECK(platform_key_to_char(KEY_ENTER, false) == 0);
    CHECK(platform_key_to_char(KEY_BACKSPACE, false) == 0);
    CHECK(platform_key_to_char(KEY_ESCAPE, false) == 0);
    CHECK(platform_key_to_char(0, false) == 0);
}

static void test_cola_mixta(void)
{
    /* escritorio: platform_next_char = GetCharPressed puro; la cola de teclas
     * queda intacta para que IsKeyPressed/navegacion la use la UI */
    stub_char_push('x');
    stub_char_push('y');
    CHECK(platform_next_char() == 'x');
    CHECK(platform_next_char() == 'y');
    CHECK(platform_next_char() == 0);
    stub_key_push(KEY_F);
    CHECK(platform_next_char() == 0);
}

int main(void)
{
    test_letras();
    test_digitos_simbolos();
    test_navegacion_no_caracter();
    test_cola_mixta();
    if (fallos == 0) printf("test_platform_input: TODO OK\n");
    return fallos == 0 ? 0 : 1;
}
