/* cover.h - extraccion de portada embebida (M4A covr, MP3 APIC, FLAC PICTURE) */
#ifndef MUSI_COVER_H
#define MUSI_COVER_H

#include <stddef.h>
#include <stdbool.h>

/* Extrae la portada embebida de una cancion y la guarda en el cache.
 * Devuelve en out_path la imagen (existente o recien extraida).
 * out_path[0] = 0 si no hay portada. */
bool cover_extract_to_cache(const char *song_path, char *out_path, size_t out_cap);

#endif
