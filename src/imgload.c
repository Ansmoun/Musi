#include "imgload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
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
