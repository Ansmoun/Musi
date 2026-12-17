#include "pcm_buffer.h"

#include <stdlib.h>
#include <string.h>

#define PCM_BUFFER_CAP_INICIAL (1 << 20)

void pcm_buffer_init(PcmBuffer *b)
{
    b->data = NULL;
    b->cap = 0;
    b->used = 0;
}

void pcm_buffer_free(PcmBuffer *b)
{
    free(b->data);
    b->data = NULL;
    b->cap = 0;
    b->used = 0;
}

static int16_t clamp_s16(float v)
{
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return (int16_t)(v * 32767.0f);
}

int pcm_buffer_append(PcmBuffer *b, const uint8_t *chunk, size_t size, int pcm_enc)
{
    if (!chunk || size == 0) return 0;
    if (pcm_enc == 4) {
        if (size % 4 != 0) size -= size % 4; /* trozo incompleto: se descarta */
    } else {
        if (size % 2 != 0) size -= 1;        /* s16 incompleto: se descarta */
    }
    if (size == 0) return 0;

    size_t add = pcm_enc == 4 ? (size / 4) * 2 : size;
    if (b->used + add > b->cap) {
        size_t ncap = b->cap ? b->cap : PCM_BUFFER_CAP_INICIAL;
        while (ncap < b->used + add) ncap <<= 1;
        int16_t *nd = realloc(b->data, ncap);
        if (!nd) return -1;
        b->data = nd;
        b->cap = ncap;
    }

    if (pcm_enc == 4) {
        const float *f = (const float *)chunk;
        size_t n = size / 4;
        for (size_t i = 0; i < n; i++)
            b->data[b->used / 2 + i] = clamp_s16(f[i]);
    } else {
        memcpy((uint8_t *)b->data + b->used, chunk, size);
    }
    b->used += add;
    return 0;
}
