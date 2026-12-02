#include "imgload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "external/stb_prefix.h"
#include "external/stb_image.h"
#pragma GCC diagnostic pop

Texture2D texture_load_any(const char *path)
{
    if (!path || !path[0]) return (Texture2D){ 0 };
    if (IsFileExtension(path, ".png"))
        return LoadTexture(path);   /* PNG si esta soportado por raylib */

    FILE *f = fopen(path, "rb");
    if (!f) return (Texture2D){ 0 };
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 64 * 1024 * 1024) { fclose(f); return (Texture2D){ 0 }; }
    unsigned char *buf = malloc((size_t)sz);
    if (!buf || fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return (Texture2D){ 0 };
    }
    fclose(f);

    int w = 0, h = 0, comp = 0;
    unsigned char *px = stbi_load_from_memory(buf, (int)sz, &w, &h, &comp, 4);
    free(buf);
    if (!px) return (Texture2D){ 0 };

    Image img = {
        .data = px,
        .width = w,
        .height = h,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
    };
    Texture2D t = LoadTextureFromImage(img);
    stbi_image_free(px);
    return t;
}

/* decodifica un archivo a RGBA en RAM (sin tocar la GPU): pensado para el
 * hilo de fondo; la subida a textura (rapida) la hace el hilo principal */
unsigned char *image_decode_file_rgba(const char *path, int *out_w, int *out_h)
{
    *out_w = *out_h = 0;
    if (!path || !path[0]) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 64 * 1024 * 1024) { fclose(f); return NULL; }
    unsigned char *buf = malloc((size_t)sz);
    if (!buf || fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);

    int w = 0, h = 0, comp = 0;
    unsigned char *px = stbi_load_from_memory(buf, (int)sz, &w, &h, &comp, 4);
    free(buf);
    if (!px || w < 1 || h < 1) {
        if (px) stbi_image_free(px);
        return NULL;
    }
    *out_w = w;
    *out_h = h;
    return px;
}
