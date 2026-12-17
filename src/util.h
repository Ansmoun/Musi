/* util.h - config, scores, song discovery, paths */
#ifndef MUSI_UTIL_H
#define MUSI_UTIL_H

#include <stdbool.h>
#include "analysis.h"

typedef struct {
    int   offset_ms;      /* audio latency compensation */
    int   scroll_speed;   /* 1..10 */
    float volume;         /* 0..1 */
    Difficulty difficulty;
    int   key_mode;       /* 0 = 3K, 1 = 4K, 2 = 5K */
    float sfx_volume;     /* 0..1 efectos (juicios y menus) */
    float dim;            /* 0..1 oscurecer fondo en el juego */
    int   doubles;        /* 0/1: permitir tabs dobles en el chart */
    int   holds;          /* 0/1: permitir notas sostenidas en el chart */
    char  theme[40];      /* nombre del tema en assets/themes/ (vacío = sobrio) */
    char  music_dir[512];
} Config;

typedef struct {
    char  key[1024];      /* "path|difficulty" */
    int   score;
    float accuracy;
    int   max_combo;
    int   rank;           /* 0=SS 1=S 2=A 3=B 4=C 5=D */
    int   plays;          /* partidas jugadas en esta variante */
} BestScore;

void config_load(Config *c);
void config_save(const Config *c);

void scores_init(void);
void scores_shutdown(void);

/* List audio files (m4a, mp3, flac, ogg, wav, aac, opus, wma, aiff) in dir.
 * Caller frees each string and the array. */
char **list_songs(const char *dir, int *out_count);
bool   is_audio_file(const char *name);

/* Cache path for an analyzed song: <cache>/musi/<hash>.chart (incluye estilo) */
char *chart_cache_path(const char *song_path, Difficulty d, int lanes,
                       int doubles, int holds);
/* key modes: 0 = 3K, 1 = 4K, 2 = 5K */
int   key_mode_lanes(int mode);
const char *key_mode_name(int mode);
const char *key_mode_keys(int mode);
const BestScore *scores_find(const char *path, Difficulty d, int lanes);
int   scores_plays_total(const char *path);
int   scores_version(void);   /* se incrementa en cada cambio de puntuaciones */
/* mejores marcas globales ordenadas por puntaje (para el menu); devuelve cuantas escribio */
int   scores_top(BestScore *out, int cap);
void scores_record(const char *path, Difficulty d, int lanes, int score, float acc,
                   int max_combo, int rank);

/* user dirs (allocated) */
char *user_config_dir(void);
char *user_cache_dir(void);
char *user_data_dir(void);
char *make_temp_path(const char *prefix);

/* utils */
unsigned long long fnv1a(const char *s);
void util_mkdir_p(const char *path);
char *str_dup(const char *s);

#endif
