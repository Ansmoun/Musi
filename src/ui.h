/* ui.h - app flow: title, browser, options, analysis, results */
#ifndef MUSI_UI_H
#define MUSI_UI_H

#include <pthread.h>

#include "analysis.h"
#include "audio.h"
#include "game.h"
#include "util.h"

typedef enum {
    SCR_TITLE = 0,
    SCR_BROWSER,
    SCR_SONGINFO,
    SCR_OPTIONS,
    SCR_ANALYZE,
    SCR_GAME,
    SCR_RESULTS,
    SCR_ERROR,
    SCR_QUIT
} Screen;

typedef struct {
    Config    config;
    Screen    screen;

    char    **songs;
    int       song_count;
    int       song_sel;      /* indice dentro de fview */
    float     scroll_off;

    char      filter[48];    /* busqueda del navegador */
    int       filter_mode;   /* 0 todas, 1 jugadas, 2 sin jugar */
    int      *fview;         /* indices de songs que pasan el filtro */
    int       fview_n, fview_cap;

    char      current_song[1024];
    Chart    *chart;
    SongData *song_data;
    GameState *game;

    bool      analyze_started;
    char      analyze_err[512];

    /* analisis en hilo de fondo: el frame sigue vivo (animacion, musica) */
    bool      analyze_running;
    pthread_t analyze_thread;
    void     *analyze_job;     /* AnalyzeJob* (opaco aqui) */

    GameResult result;
    bool       new_best;
    int        prev_best;

    void     *menu_music;   /* Music (raylib), ruta de audio independiente del Player */
    bool      menu_music_paused;

    void     *cover_tex;         /* Texture2D* de la portada de cover_song */
    char      cover_song[1024];  /* ruta de la cancion cuya portada esta cargada */
    bool      cover_failed;      /* la portada de cover_song no se pudo cargar (no reintentar cada frame) */

    float     title_time;
    float     result_time;   /* animacion de la pantalla de resultados */
    int       title_sel;     /* boton del titulo */
    bool      quit_confirm;  /* dialogo de salida en el titulo */
    float     error_hold;
} App;

void app_init(App *app);
void app_shutdown(App *app);
void app_frame(App *app);   /* update + draw current screen */
void app_set_music_dir(App *app, const char *dir);
void ui_keyboard_set(bool on);   /* teclado en pantalla (Android) */

#endif
