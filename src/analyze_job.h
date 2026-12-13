/* analyze_job.h - analisis (decode + FFT + chart) en hilo de fondo
 *
 * El hilo de la UI sigue a 60/240 fps mientras analiza; el worker NO toca
 * raylib (ni texturas ni audio) y entrega SongData+Chart listos para que el
 * hilo principal cree el juego. Un analisis pendiente al salir se espera y
 * libera con analyze_job_shutdown(). */
#ifndef MUSI_ANALYZE_JOB_H
#define MUSI_ANALYZE_JOB_H

#include "analysis.h"
#include "audio.h"

#include <stdbool.h>

typedef struct {
    bool      done;
    char      err[256];
    SongData *song;
    Chart    *chart;
    double    decode_s;   /* segundos de audio_decode (medicion A/B) */
    double    total_s;    /* segundos del analisis completo */
} AnalyzeResult;

/* lanza el analisis (no bloquea); el worker usa el cache si existe y guarda
 * el chart generado; devuelve false si ya hay uno en curso */
bool analyze_job_start(const char *song_path, const char *cache_path,
                       int difficulty, int lanes, bool doubles, bool holds);

/* consume el resultado si termino (transfiere la propiedad de song/chart) */
bool analyze_job_poll(AnalyzeResult *out);

/* espera y libera todo (solo al cerrar la app) */
void analyze_job_shutdown(void);

#endif
