/* imgload.h - carga de texturas sin depender de los formatos con los que se
 * compilo raylib. La raylib del usuario puede venir sin SUPPORT_FILEFORMAT_JPG
 * (asi se construye por defecto), lo que deja a raylib incapaz de abrir .jpg:
 * aqui los JPEG se decodifican con stb_image (dominio publico, vendido en
 * src/external/) y la textura se crea con LoadTextureFromImage, que no pasa
 * por el dispatcher de formatos. */
#ifndef IMGLOAD_H
#define IMGLOAD_H

#include "raylib.h"

/* como LoadTexture(path), pero funciona aunque la raylib no soporte el
 * formato del archivo (JPEG cubierto; PNG va por la via nativa) */
Texture2D texture_load_any(const char *path);
unsigned char *image_decode_file_rgba(const char *path, int *out_w, int *out_h);

#endif
