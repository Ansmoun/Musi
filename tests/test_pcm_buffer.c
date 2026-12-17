/* test_pcm_buffer.c - acumulador PCM del decodificador por bloques (Android) */
#include "../src/pcm_buffer.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int fallos = 0;
#define CHECK(cond) do { \
    if (!(cond)) { printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); fallos++; } \
} while (0)

static void test_s16_basico(void)
{
    PcmBuffer b;
    pcm_buffer_init(&b);
    const int16_t datos[] = { 100, -200, 300, -400, 500, -600 };
    CHECK(pcm_buffer_append(&b, (const uint8_t *)datos, sizeof(datos), 2) == 0);
    CHECK(b.used == sizeof(datos));
    CHECK(b.data[0] == 100 && b.data[1] == -200 && b.data[5] == -600);
    pcm_buffer_free(&b);
}

static void test_float_conversion(void)
{
    PcmBuffer b;
    pcm_buffer_init(&b);
    const float datos[] = { 0.5f, -0.5f, 2.0f, -2.0f, 0.0f };
    CHECK(pcm_buffer_append(&b, (const uint8_t *)datos, sizeof(datos), 4) == 0);
    CHECK(b.used == 5 * 2);
    CHECK(b.data[0] == (int16_t)(0.5f * 32767.0f));
    CHECK(b.data[1] == -(int16_t)(0.5f * 32767.0f));
    CHECK(b.data[2] == 32767);
    CHECK(b.data[3] == -32767);
    CHECK(b.data[4] == 0);
    pcm_buffer_free(&b);
}

static void test_trozos_impares(void)
{
    PcmBuffer b;
    pcm_buffer_init(&b);
    uint8_t impares3[] = { 1, 2, 3 };
    CHECK(pcm_buffer_append(&b, impares3, 3, 2) == 0);
    CHECK(b.used == 2); /* byte impar descartado, nunca queda s16 a medias */
    uint8_t f5[] = { 1, 2, 3, 4, 5 }; /* 1 float valido + 1 byte incompleto */
    CHECK(pcm_buffer_append(&b, f5, 5, 4) == 0);
    CHECK(b.used == 4); /* el float completo entra, el byte suelto se descarta */
    pcm_buffer_free(&b);
}

static void test_crecimiento(void)
{
    PcmBuffer b;
    pcm_buffer_init(&b);
    const size_t TOTAL = 300000;
    int16_t trozo[1000];
    for (int i = 0; i < 1000; i++) trozo[i] = (int16_t)(i % 30000);
    for (size_t n = 0; n < TOTAL / 1000; n++)
        CHECK(pcm_buffer_append(&b, (const uint8_t *)trozo, sizeof(trozo), 2) == 0);
    CHECK(b.used == TOTAL * 2);
    CHECK(b.cap >= b.used);
    for (size_t k = 0; k < TOTAL; k += 12345)
        CHECK(b.data[k] == (int16_t)((int)(k % 1000) % 30000));
    pcm_buffer_free(&b);
}

static void test_mezcla_formatos(void)
{
    PcmBuffer b;
    pcm_buffer_init(&b);
    const int16_t s16[] = { 1000, 2000 };
    CHECK(pcm_buffer_append(&b, (const uint8_t *)s16, sizeof(s16), 2) == 0);
    const float f32[] = { 0.25f };
    CHECK(pcm_buffer_append(&b, (const uint8_t *)f32, sizeof(f32), 4) == 0);
    CHECK(b.used == 6);
    CHECK(b.data[0] == 1000 && b.data[1] == 2000);
    CHECK(b.data[2] == (int16_t)(0.25f * 32767.0f));
    pcm_buffer_free(&b);
}

static void test_vacio_y_nulo(void)
{
    PcmBuffer b;
    pcm_buffer_init(&b);
    CHECK(pcm_buffer_append(&b, NULL, 100, 2) == 0);
    CHECK(pcm_buffer_append(&b, (const uint8_t *)"x", 0, 2) == 0);
    CHECK(b.used == 0);
    pcm_buffer_free(&b);
    pcm_buffer_free(&b); /* doble free segura */
}

int main(void)
{
    test_s16_basico();
    test_float_conversion();
    test_trozos_impares();
    test_crecimiento();
    test_mezcla_formatos();
    test_vacio_y_nulo();
    if (fallos == 0) printf("test_pcm_buffer: TODO OK\n");
    return fallos == 0 ? 0 : 1;
}
