/* pcm_buffer.h - acumulador de PCM s16 para decodificadores por bloques
 * (MediaCodec entrega trozos s16 o float32; la logica es pura y testeable
 * en PC sin APIs de Android) */
#ifndef MUSI_PCM_BUFFER_H
#define MUSI_PCM_BUFFER_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int16_t *data;
    size_t   cap;    /* bytes reservados */
    size_t   used;   /* bytes ocupados (siempre par) */
} PcmBuffer;

void pcm_buffer_init(PcmBuffer *b);
void pcm_buffer_free(PcmBuffer *b);

/* Anade un trozo de salida del decodificador. pcm_enc 4 = float32 nativo
 * (se convierte a s16 con saturacion), cualquier otro valor = s16 crudo.
 * Devuelve 0 si ok, -1 si no hubo memoria (el buffer queda intacto). */
int  pcm_buffer_append(PcmBuffer *b, const uint8_t *chunk, size_t size, int pcm_enc);

#endif
