/* ui.c - screens and app flow */
#include "ui.h"
#include <raylib.h>
#include "compat.h"
#include "text.h"
#include "sfx.h"
#include "diag.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const Color ACCENT      = { 150, 110, 255, 255 };
static const Color ACCENT_DIM  = { 150, 110, 255, 90 };
static const Color TEXT_MAIN   = { 235, 233, 245, 255 };
static const Color TEXT_SUB    = { 175, 172, 195, 255 };

static const char *RANK_NAME[6] = { "SS", "S", "A", "B", "C", "D" };
static const Color RANK_COLOR[6] = {
    { 255, 215, 100, 255 },
    { 255, 215, 100, 230 },
    { 130, 230, 180, 255 },
    { 120, 190, 255, 255 },
    { 200, 170, 255, 255 },
    { 170, 170, 180, 255 }
};

/* ------------------------------ helpers ------------------------------ */

static void center_text(const char *s, int y, int size, Color c)
{
    text_draw(s, GetScreenWidth() / 2 - text_measure(s, size) / 2, y, size, c);
}

static void free_songs(App *app)
{
    for (int i = 0; i < app->song_count; i++) free(app->songs[i]);
    free(app->songs);
    app->songs = NULL;
    app->song_count = 0;
}

static void load_music_dir(App *app)
{
    free_songs(app);
    app->songs = list_songs(app->config.music_dir, &app->song_count);
    if (!app->songs) { app->songs = malloc(sizeof(char *)); app->song_count = 0; }
    if (app->song_sel >= app->song_count) app->song_sel = 0;
    app->scroll_off = 0;
}

static void start_analysis(App *app)
{
    snprintf(app->current_song, sizeof(app->current_song), "%s", app->songs[app->song_sel]);
    app->analyze_started = false;
    app->analyze_err[0] = 0;
    app->screen = SCR_ANALYZE;
}

static void handle_dropped(App *app)
{
    if (!IsFileDropped()) return;
    FilePathList files = LoadDroppedFiles();
    for (unsigned i = 0; i < files.count; i++) {
        const char *p = files.paths[i];
        if (DirectoryExists(p)) {
            snprintf(app->config.music_dir, sizeof(app->config.music_dir), "%s", p);
            load_music_dir(app);
            break;
        }
        if (FileExists(p) && is_audio_file(p)) {
            free_songs(app);
            app->songs = malloc(sizeof(char *));
            app->songs[0] = str_dup(p);
            app->song_count = 1;
            app->song_sel = 0;
            start_analysis(app);
            break;
        }
    }
    UnloadDroppedFiles(files);
}

/* ------------------------------ menu music ------------------------------ */
/* Usa LoadMusicStream (pipeline propio de raylib/miniaudio), no nuestro Player.
 * Sirve ademas de prueba de aislamiento: si esto suena y el juego no, el fallo
 * esta en la reproduccion del juego; si tampoco suena, es el backend. */
static void menu_music_load(App *app)
{
    app->menu_music = NULL;
    if (!FileExists("music/demo.wav")) {
        diag_step("menu-music: music/demo.wav no encontrado, sin musica de fondo");
        return;
    }
    Music *m = malloc(sizeof(Music));
    *m = LoadMusicStream("music/demo.wav");
    if (!IsMusicValid(*m)) {
        diag_step("menu-music: no se pudo cargar music/demo.wav");
        free(m);
        return;
    }
    m->looping = true;
    SetMusicVolume(*m, app->config.volume);
    PlayMusicStream(*m);
    app->menu_music = m;
    app->menu_music_paused = false;
    if (app->config.volume <= 0.001f)
        diag_step("menu-music: AVISO volumen 0 en config, no se oira (subelo en opciones [O])");
    diag_step("menu-music: demo.wav sonando, %.0fs, volumen=%.2f",
              (double)m->frameCount / m->stream.sampleRate, app->config.volume);
}

static void menu_music_update(App *app)
{
    Music *m = app->menu_music;
    if (!m) return;
    bool quiet = app->screen == SCR_GAME || app->screen == SCR_ANALYZE || app->screen == SCR_QUIT;
    if (quiet) {
        if (!app->menu_music_paused) {
            PauseMusicStream(*m);
            app->menu_music_paused = true;
        }
        return;
    }
    if (app->menu_music_paused) {
        ResumeMusicStream(*m);
        app->menu_music_paused = false;
    }
    SetMusicVolume(*m, app->config.volume);
    UpdateMusicStream(*m);
}

/* ------------------------------ init/shutdown ------------------------------ */

void app_init(App *app)
{
    memset(app, 0, sizeof(*app));
    diag_step("app_init: config_load");
    config_load(&app->config);
    diag_step("app_init: config (dir=%s, volumen=%.2f, offset=%dms)",
              app->config.music_dir, app->config.volume, app->config.offset_ms);
    scores_init();
    diag_step("app_init: puntuaciones");
    load_music_dir(app);
    diag_step("app_init: %d canciones en %s", app->song_count, app->config.music_dir);
    menu_music_load(app);
    app->screen = SCR_TITLE;
    app->title_time = 0;
}

void app_set_music_dir(App *app, const char *dir)
{
    snprintf(app->config.music_dir, sizeof(app->config.music_dir), "%s", dir);
    load_music_dir(app);
}

void app_shutdown(App *app)
{
    if (app->game) { game_free(app->game); app->game = NULL; }
    if (app->chart) { chart_free(app->chart); app->chart = NULL; }
    if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }
    if (app->menu_music) {
        Music *m = app->menu_music;
        StopMusicStream(*m);
        UnloadMusicStream(*m);
        free(m);
        app->menu_music = NULL;
    }
    free_songs(app);
    scores_shutdown();
    config_save(&app->config);
}

/* ------------------------------ title ------------------------------ */

static void draw_title(App *app)
{
    app->title_time += GetFrameTime();
    ClearBackground((Color){ 16, 15, 24, 255 });
    int w = GetScreenWidth(), h = GetScreenHeight();

    float pulse = 0.5f + 0.5f * sinf(app->title_time * 2.0f);
    Color glow = ACCENT;
    glow.a = (unsigned char)(40 + 40 * pulse);
    DRAW_CIRCLE_GRADIENT(w / 2, h / 2 - 60, 300.0f, glow,
                         ((Color){ 16, 15, 24, 0 }));

    int fs = 110;
    const char *name = "MUSI";
    int tw = text_measure(name, fs);
    text_draw(name, w / 2 - tw / 2 + 4, h / 2 - 190, fs, (Color){ 0, 0, 0, 120 });
    text_draw(name, w / 2 - tw / 2, h / 2 - 194, fs, TEXT_MAIN);
    center_text("Tu musica, tu ritmo", h / 2 - 60, 24, ACCENT);

    double t = app->title_time;
    if (fmod(t, 1.2) < 0.8)
        center_text("[ENTER] empezar", h / 2 + 60, 26, TEXT_MAIN);
    center_text("Arrastra una cancion (M4A, MP3, FLAC, OGG, WAV) o mira en ./music",
                h / 2 + 110, 16, TEXT_SUB);
    center_text("[O] opciones   |   [ESC] salir", h / 2 + 145, 16, TEXT_SUB);
    center_text("v1.0", h - 34, 14, (Color){ 120, 118, 140, 160 });

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) app->screen = SCR_BROWSER;
    if (IsKeyPressed(KEY_O)) app->screen = SCR_OPTIONS;
    if (IsKeyPressed(KEY_ESCAPE)) app->screen = SCR_QUIT;
    if (IsFileDropped()) handle_dropped(app);
}

/* ------------------------------ browser ------------------------------ */

static void draw_browser(App *app)
{
    ClearBackground((Color){ 16, 15, 24, 255 });
    int w = GetScreenWidth(), h = GetScreenHeight();

    int prev_sel = app->song_sel;
    int prev_diff = (int)app->config.difficulty;

    if (IsKeyPressed(KEY_ESCAPE)) { sfx_play(SFX_BACK, 0.8f); app->screen = SCR_TITLE; }
    if (IsKeyPressed(KEY_O)) { sfx_play(SFX_CONFIRM, 0.7f); app->screen = SCR_OPTIONS; }
    if (IsKeyPressed(KEY_R)) { sfx_play(SFX_CLICK, 0.7f); load_music_dir(app); }

    int visible = (h - 190) / 34;
    if (visible < 1) visible = 1;
    int n = app->song_count;
    if (n > 0) {
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) app->song_sel++;
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) app->song_sel--;
        if (IsKeyPressed(KEY_PAGE_DOWN)) app->song_sel += visible;
        if (IsKeyPressed(KEY_PAGE_UP)) app->song_sel -= visible;
        if (app->song_sel < 0) app->song_sel = 0;
        if (app->song_sel >= n) app->song_sel = n - 1;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { sfx_play(SFX_CONFIRM, 0.9f); start_analysis(app); }
        if (IsFileDropped()) handle_dropped(app);
        float wheel = GetMouseWheelMove();
        app->song_sel -= (int)wheel;
        if (app->song_sel < 0) app->song_sel = 0;
        if (app->song_sel >= n) app->song_sel = n - 1;
    } else if (IsFileDropped()) handle_dropped(app);

    /* raton: flechas de dificultad y filas de canciones */
    Vector2 m = GetMousePosition();
    Rectangle da = { (float)w / 2 - 250, 70, 40, 30 };
    Rectangle db = { (float)w / 2 + 210, 70, 40, 30 };
    if (CheckCollisionPointRec(m, da) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) app->config.difficulty--;
    if (CheckCollisionPointRec(m, db) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) app->config.difficulty++;
    if (app->config.difficulty < 0) app->config.difficulty = DIFF_COUNT - 1;
    if (app->config.difficulty >= DIFF_COUNT) app->config.difficulty = 0;
    if (n > 0) {
        int first0 = 0;
        if (n > visible) {
            first0 = app->song_sel - visible / 2;
            if (first0 > n - visible) first0 = n - visible;
            if (first0 < 0) first0 = 0;
        }
        int yy = 130;
        for (int i = first0; i < n && i < first0 + visible; i++, yy += 34) {
            Rectangle row = { 60, (float)yy - 7, (float)w - 120, 30 };
            if (!CheckCollisionPointRec(m, row)) continue;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (i == app->song_sel) { sfx_play(SFX_CONFIRM, 0.9f); start_analysis(app); }
                else app->song_sel = i;
            }
        }
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT))
        app->config.difficulty = (app->config.difficulty +
                                 (IsKeyPressed(KEY_RIGHT) ? 1 : DIFF_COUNT - 1)) % DIFF_COUNT;
    if (app->song_sel != prev_sel || (int)app->config.difficulty != prev_diff)
        sfx_play(SFX_CLICK, 0.5f);

    /* keep selection visible */
    int first = 0;
    if (n > visible) {
        first = app->song_sel - visible / 2;
        if (first > n - visible) first = n - visible;
        if (first < 0) first = 0;
    }

    center_text("Elige una cancion", 34, 30, TEXT_MAIN);
    {
        const char *dn = difficulty_name(app->config.difficulty);
        int dnw = text_measure(dn, 22);
        int cx = w / 2;
        Vector2 m2 = GetMousePosition();
        Rectangle da2 = { (float)cx - 250, 70, 40, 30 };
        Rectangle db2 = { (float)cx + 210, 70, 40, 30 };
        Color ca = CheckCollisionPointRec(m2, da2) ? ACCENT : ACCENT_DIM;
        Color cb = CheckCollisionPointRec(m2, db2) ? ACCENT : ACCENT_DIM;
        text_draw("<<", (int)(cx - dnw / 2 - 62), 74, 22, ca);
        text_draw(dn, cx - dnw / 2, 74, 22, ACCENT);
        text_draw(">>", (int)(cx + dnw / 2 + 28), 74, 22, cb);
    }

    if (n == 0) {
        center_text("No hay canciones aqui.", h / 2 - 30, 22, TEXT_SUB);
        char hint[600];
        snprintf(hint, sizeof(hint),
                 "Copia musica en '%s', arrastra archivos a la ventana o pulsa [O] para cambiar de carpeta.",
                 app->config.music_dir);
        center_text(hint, h / 2 + 6, 17, TEXT_SUB);
    }

    int y = 130;
    for (int i = first; i < n && i < first + visible; i++, y += 34) {
        bool sel = i == app->song_sel;
        if (sel) DrawRectangle(60, y - 7, w - 120, 30, (Color){ 150, 110, 255, 36 });
        const BestScore *best = scores_find(app->songs[i], app->config.difficulty,
                                        key_mode_lanes(app->config.key_mode));
        char entry[512];
        char shortname[448];
        snprintf(shortname, sizeof(shortname), "%s", GetFileName(app->songs[i]));
        if (best)
            snprintf(entry, sizeof(entry), "%s   -   %d (%.1f%% %s)", shortname,
                     best->score, best->accuracy, RANK_NAME[best->rank]);
        else
            snprintf(entry, sizeof(entry), "%s", shortname);
        Color c = sel ? TEXT_MAIN : TEXT_SUB;
        text_draw(entry, 76, y, 20, c);
        if (best) {
            Color rc = RANK_COLOR[best->rank];
            text_draw(RANK_NAME[best->rank], w - 110, y, 20, rc);
        }
    }
    /* scroll indicators */
    if (first > 0) center_text("^", 116, 16, TEXT_SUB);
    if (first + visible < n) center_text("v", h - 70, 16, TEXT_SUB);

    char hint[256];
    snprintf(hint, sizeof(hint),
             "UP/DOWN elegir  |  ENTER jugar  |  LEFT/RIGHT dificultad  |  [O]pciones  |  [R] refrescar  |  ESC atras");
    center_text(hint, h - 44, 15, TEXT_SUB);
}

/* ------------------------------ options ------------------------------ */

static void draw_options(App *app)
{
    ClearBackground((Color){ 16, 15, 24, 255 });
    int w = GetScreenWidth(), h = GetScreenHeight();
    static int sel = 0;
    const int rows = 5;

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        sfx_play(SFX_BACK, 0.8f);
        config_save(&app->config);
        app->screen = SCR_BROWSER;
        return;
    }

    int prev_sel = sel;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) sel = (sel + rows - 1) % rows;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) sel = (sel + 1) % rows;
    if (sel != prev_sel) sfx_play(SFX_CLICK, 0.6f);

    int left = IsKeyPressed(KEY_LEFT) ? -1 : IsKeyPressed(KEY_RIGHT) ? 1 : 0;

    /* geometria compartida por el input de raton y el dibujo */
    const int y0 = 150, row_h = 78;
    Rectangle row_rect[5], btn_l[5], btn_r[5];
    for (int i = 0; i < rows; i++) {
        int y = y0 + i * row_h;
        row_rect[i] = (Rectangle){ (float)w / 2 - 310, (float)y - 10, 620, 50 };
        btn_l[i]    = (Rectangle){ (float)w / 2 + 216, (float)y - 6, 36, 38 };
        btn_r[i]    = (Rectangle){ (float)w / 2 + 296, (float)y - 6, 36, 38 };
    }

    Vector2 m = GetMousePosition();
    for (int i = 0; i < rows; i++) {
        if (CheckCollisionPointRec(m, row_rect[i]) && sel != i) {
            sel = i;
            sfx_play(SFX_CLICK, 0.4f);
        }
        if (CheckCollisionPointRec(m, btn_l[i]) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) left = -1;
        if (CheckCollisionPointRec(m, btn_r[i]) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) left = 1;
    }

    bool changed = false;
    if (left) {
        switch (sel) {
        case 0:
            app->config.offset_ms += left * (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? 5 : 1);
            changed = true;
            break;
        case 1: {
            int ns = app->config.scroll_speed + left;
            if (ns < 1) ns = 1;
            if (ns > 10) ns = 10;
            if (ns != app->config.scroll_speed) { app->config.scroll_speed = ns; changed = true; }
            break;
        }
        case 2: {
            float nv = app->config.volume + left * 0.05f;
            if (nv < 0) nv = 0;
            if (nv > 1) nv = 1;
            if (nv != app->config.volume) { app->config.volume = nv; changed = true; }
            break;
        }
        case 3:
            app->config.difficulty = (app->config.difficulty + left + DIFF_COUNT) % DIFF_COUNT;
            changed = true;
            break;
        case 4:
            app->config.key_mode = (app->config.key_mode + left + 3) % 3;
            changed = true;
            break;
        }
    }
    if (changed) sfx_play(SFX_CLICK, 0.8f);

    center_text("Opciones", 60, 34, TEXT_MAIN);

    const char *names[5] = { "Offset de audio", "Velocidad", "Volumen", "Dificultad", "Modo de teclas" };
    char vals[5][96];
    snprintf(vals[0], sizeof(vals[0]), "%+d ms", app->config.offset_ms);
    snprintf(vals[1], sizeof(vals[1]), "%d", app->config.scroll_speed);
    snprintf(vals[2], sizeof(vals[2]), "%d%%", (int)(app->config.volume * 100));
    snprintf(vals[3], sizeof(vals[3]), "%s", difficulty_name(app->config.difficulty));
    snprintf(vals[4], sizeof(vals[4]), "%s", key_mode_name(app->config.key_mode));

    const char *help[5] = {
        "mas alto = notas tarde (si te suena adelantado, subelo)",
        "rapidez de caida de las notas",
        "volumen de la musica",
        "densidad del chart generado",
        "3K: D F J  -  4K: D F J K  -  5K: D F ESPACIO J K"
    };

    for (int i = 0; i < rows; i++) {
        int y = y0 + i * row_h;
        Color c = i == sel ? TEXT_MAIN : TEXT_SUB;
        text_draw(names[i], w / 2 - 260, y, 24, c);
        int vw = text_measure(vals[i], 24);
        text_draw(vals[i], w / 2 + 200 - vw, y, 24, i == sel ? ACCENT : TEXT_SUB);
        text_draw(help[i], w / 2 - 260, y + 30, 15, TEXT_SUB);
        if (i == sel) {
            Color ha = CheckCollisionPointRec(m, btn_l[i]) ? ACCENT : ACCENT_DIM;
            Color hb = CheckCollisionPointRec(m, btn_r[i]) ? ACCENT : ACCENT_DIM;
            text_draw("<", (int)btn_l[i].x + 10, y, 24, ha);
            text_draw(">", (int)btn_r[i].x + 10, y, 24, hb);
        }
        if (i == 2) {
            DrawRectangle(w / 2 - 260, y + 52, 460, 6, (Color){ 255, 255, 255, 25 });
            DrawRectangle(w / 2 - 260, y + 52, (int)(460 * app->config.volume), 6, ACCENT);
        }
    }

    const char *back = "[ENTER/ESC] volver   -   raton: click en < y >";
    center_text(back, h - 60, 18, TEXT_SUB);
}

/* ------------------------------ analyze ------------------------------ */

static void analyze_do(App *app)
{
    if (app->game) { game_free(app->game); app->game = NULL; }
    if (app->chart) { chart_free(app->chart); app->chart = NULL; }
    if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }

    int lanes = key_mode_lanes(app->config.key_mode);
    char *cache = chart_cache_path(app->current_song, app->config.difficulty, lanes);
    if (cache && FileExists(cache)) {
        app->chart = chart_load(cache);
        diag_step("chart desde cache: %d notas, bpm %.0f",
                  app->chart ? app->chart->count : -1,
                  app->chart ? app->chart->bpm : 0.0f);
    }
    if (!app->chart) {
        app->song_data = audio_decode(app->current_song, app->analyze_err, sizeof(app->analyze_err));
        if (!app->song_data) { free(cache); app->screen = SCR_ERROR; return; }
        float *mono = song_data_mono_float(app->song_data);
        app->chart = mono ? analysis_generate(mono, app->song_data->sample_rate,
                                              app->song_data->frame_count,
                                              app->config.difficulty, lanes)
                          : NULL;
        free(mono);
        if (app->chart)
            diag_step("analisis: %d notas, bpm %.0f, duracion %.1fs",
                      app->chart->count, app->chart->bpm, app->chart->duration);
        if (!app->chart) {
            diag_step("analisis: 0 notas");
            snprintf(app->analyze_err, sizeof(app->analyze_err),
                     "No se detectaron notas en esta cancion");
            free(cache);
            app->screen = SCR_ERROR;
            return;
        }
        if (cache) chart_save(app->chart, cache);
    } else {
        app->song_data = audio_decode(app->current_song, app->analyze_err, sizeof(app->analyze_err));
        if (!app->song_data) { free(cache); app->screen = SCR_ERROR; return; }
    }
    free(cache);
    app->game = game_create(app->chart, app->song_data, &app->config);
    app->screen = SCR_GAME;
}

static void draw_analyze(App *app)
{
    ClearBackground((Color){ 16, 15, 24, 255 });
    int h = GetScreenHeight();
    const char *msg = "Analizando y generando el chart...";
    center_text(msg, h / 2 - 30, 26, TEXT_MAIN);
    center_text(GetFileName(app->current_song), h / 2 + 10, 18, TEXT_SUB);
    static float t = 0;
    t += GetFrameTime();
    int dots = (int)(t * 3.0f) % 4;
    char d[8] = { 0 };
    for (int i = 0; i < dots; i++) d[i] = '.';
    center_text(d, h / 2 + 40, 26, ACCENT);

    if (!app->analyze_started) {
        app->analyze_started = true;
        return;
    }
    analyze_do(app);
}

/* ------------------------------ results ------------------------------ */

static void enter_results(App *app)
{
    app->result = game_result(app->game);
    int rank = game_rank(&app->result);
    const BestScore *prev = scores_find(app->current_song, app->config.difficulty,
                                        key_mode_lanes(app->config.key_mode));
    app->prev_best = prev ? prev->score : 0;
    app->new_best = app->result.score > app->prev_best;
    scores_record(app->current_song, app->config.difficulty,
                  key_mode_lanes(app->config.key_mode), app->result.score,
                  app->result.accuracy, app->result.max_combo, rank);
    app->config.offset_ms = app->game ? game_settings(app->game)->offset_ms : app->config.offset_ms;
    app->config.scroll_speed = app->game ? game_settings(app->game)->scroll_speed : app->config.scroll_speed;
    app->screen = SCR_RESULTS;
}

static void draw_results(App *app)
{
    ClearBackground((Color){ 16, 15, 24, 255 });
    int w = GetScreenWidth(), h = GetScreenHeight();
    int rank = game_rank(&app->result);

    char title[512];
    snprintf(title, sizeof(title), "%s", GetFileName(app->current_song));
    center_text(title, 60, 26, TEXT_SUB);
    char difline[96];
    snprintf(difline, sizeof(difline), "%s  -  %s", difficulty_name(app->config.difficulty),
             key_mode_name(app->config.key_mode));
    center_text(difline, 92, 20, ACCENT);

    /* rank */
    int fs = 150;
    int rw = text_measure(RANK_NAME[rank], fs);
    text_draw(RANK_NAME[rank], w / 2 - rw / 2, 140, fs, RANK_COLOR[rank]);

    char buf[128];
    snprintf(buf, sizeof(buf), "%d", app->result.score);
    center_text(buf, 320, 54, TEXT_MAIN);
    if (app->new_best) center_text("!NUEVO RECORD!", 384, 22, (Color){ 255, 215, 100, 255 });
    else {
        snprintf(buf, sizeof(buf), "record: %d", app->prev_best);
        center_text(buf, 384, 18, TEXT_SUB);
    }

    snprintf(buf, sizeof(buf), "Precision %.2f%%        Combo max %dx",
             app->result.accuracy, app->result.max_combo);
    center_text(buf, 430, 24, TEXT_MAIN);

    const char *names[4] = { "PERFECT", "GREAT", "GOOD", "MISS" };
    Color cols[4] = {
        { 120, 255, 210, 255 }, { 110, 185, 255, 255 },
        { 255, 205, 110, 255 }, { 255, 95, 110, 255 }
    };
    int x = w / 2 - 240;
    for (int i = 0; i < 4; i++) {
        text_draw(names[i], x + (i % 2) * 240, 490 + (i / 2) * 34, 19, cols[i]);
        char nb[32];
        snprintf(nb, sizeof(nb), "x%d", app->result.counts[i]);
        text_draw(nb, x + (i % 2) * 240 + 110, 490 + (i / 2) * 34, 19, TEXT_MAIN);
    }

    center_text("[ENTER] otra vez      [ESC] menu", h - 70, 20, TEXT_SUB);

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        app->screen = SCR_ANALYZE;
        app->analyze_started = false;
        app->analyze_err[0] = 0;
        /* chart and song data are reused by analyze_do */
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (app->chart) { chart_free(app->chart); app->chart = NULL; }
        if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }
        load_music_dir(app);
        app->screen = SCR_BROWSER;
    }
}

/* ------------------------------ error ------------------------------ */

static void draw_error(App *app)
{
    ClearBackground((Color){ 24, 12, 16, 255 });
    int h = GetScreenHeight();
    center_text("Algo salio mal", h / 2 - 80, 30, (Color){ 255, 120, 130, 255 });
    center_text(GetFileName(app->current_song), h / 2 - 30, 20, TEXT_SUB);
    center_text(app->analyze_err, h / 2 + 6, 18, TEXT_MAIN);
    center_text("[ENTER/ESC] volver", h / 2 + 70, 18, TEXT_SUB);
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
        load_music_dir(app);
        app->screen = SCR_BROWSER;
    }
}

/* ------------------------------ main frame ------------------------------ */

void app_frame(App *app)
{
    static const char *names[] = {
        [SCR_TITLE] = "titulo",   [SCR_BROWSER] = "browser",
        [SCR_OPTIONS] = "opciones", [SCR_ANALYZE] = "analisis",
        [SCR_RESULTS] = "resultados", [SCR_ERROR] = "error",
        [SCR_GAME] = "juego",     [SCR_QUIT] = "salir",
    };
    static int last_screen = -1;
    if ((int)app->screen != last_screen) {
        last_screen = (int)app->screen;
        diag_step("pantalla=%s", names[last_screen] ? names[last_screen] : "?");
    }

    menu_music_update(app);

    switch (app->screen) {
    case SCR_TITLE:   draw_title(app); break;
    case SCR_BROWSER: draw_browser(app); break;
    case SCR_OPTIONS: draw_options(app); break;
    case SCR_ANALYZE: draw_analyze(app); break;
    case SCR_RESULTS: draw_results(app); break;
    case SCR_ERROR:   draw_error(app); break;
    case SCR_GAME: {
        if (!app->game) { app->screen = SCR_BROWSER; break; }
        GameStatus st = game_update(app->game);
        if (st == GR_FINISHED) { enter_results(app); }
        else if (st == GR_QUIT || st == GR_RESTART) {
            bool restart = st == GR_RESTART;
            app->config.offset_ms = app->game ? game_settings(app->game)->offset_ms : app->config.offset_ms;
            app->config.scroll_speed = app->game ? game_settings(app->game)->scroll_speed : app->config.scroll_speed;
            game_free(app->game);
            app->game = NULL;
            if (restart) {
                app->screen = SCR_ANALYZE;
                app->analyze_started = false;
            } else {
                if (app->chart) { chart_free(app->chart); app->chart = NULL; }
                if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }
                load_music_dir(app);
                app->screen = SCR_BROWSER;
            }
        }
        break;
    }
    default: break;
    }
    if (app->screen != SCR_GAME && app->game) {
        game_free(app->game);
        app->game = NULL;
    }
}
