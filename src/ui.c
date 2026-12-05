/* ui.c - screens and app flow */
#include "ui.h"
#include <raylib.h>
#include "compat.h"
#include "text.h"
#include "sfx.h"
#include "cover.h"
#include "diag.h"
#include "imgload.h"
#include "platform_input.h"

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------ design tokens ------------------------------ */
static const Color BG_COL       = { 15, 14, 23, 255 };
static const Color PANEL_COL    = { 26, 24, 40, 235 };
static const Color PANEL_HI     = { 255, 255, 255, 12 };
static const Color PANEL_BORDER = { 126, 116, 196, 70 };
static const Color ACCENT       = { 150, 110, 255, 255 };
static const Color ACCENT_SOFT  = { 150, 110, 255, 80 };
static const Color ACCENT2      = { 80, 200, 255, 255 };
static const Color TEXT_MAIN    = { 236, 234, 246, 255 };
static const Color TEXT_SUB     = { 160, 157, 182, 255 };
static const Color GOLD_COL         = { 255, 215, 100, 255 };

static const Color STRIPE[5] = {
    { 150, 110, 255, 255 }, { 80, 200, 255, 255 }, { 255, 220, 130, 255 },
    { 255, 110, 190, 255 }, { 130, 235, 160, 255 }
};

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

/* lienzo virtual (Android): toda la UI se disena para 720 px de ancho y se
 * escala a la pantalla completa del dispositivo, sea cual sea su aspecto;
 * el tamaño real del dispositivo se usa al completo (sin barras negras) y
 * se recalcula en vivo si cambia (teclado en pantalla, rotacion, etc.) */
static RenderTexture2D g_virt_rt;
static int g_vw = 0, g_vh = 0;
static bool g_kb_on = false;

#define VIRT_W 720

/* dimensiones del lienzo de la UI: reales en escritorio, virtuales dentro
 * del RenderTexture en Android */
int ui_w(void)
{
#if defined(PLATFORM_ANDROID)
    return g_vw > 0 ? g_vw : GetScreenWidth();
#else
    return GetScreenWidth();
#endif
}

int ui_h(void)
{
#if defined(PLATFORM_ANDROID)
    return g_vh > 0 ? g_vh : GetScreenHeight();
#else
    return GetScreenHeight();
#endif
}

static bool ui_virt_begin(void)
{
#if defined(PLATFORM_ANDROID)
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    if (sw < 1 || sh < 1) return false;
    int vh = (int)(VIRT_W * sh / sw + 0.5f);
    if (vh < 640) vh = 640;
    if (g_virt_rt.id == 0 || g_vw != VIRT_W || g_vh != vh) {
        if (g_virt_rt.id > 0) UnloadRenderTexture(g_virt_rt);
        g_virt_rt = LoadRenderTexture(VIRT_W, vh);
        g_vw = VIRT_W;
        g_vh = vh;
    }
    if (g_virt_rt.id == 0) return false;
    BeginTextureMode(g_virt_rt);
    return true;
#else
    (void)g_virt_rt;
    (void)g_vw;
    (void)g_vh;
    return false;
#endif
}

static void ui_virt_end(bool blit)
{
#if defined(PLATFORM_ANDROID)
    if (!blit || g_virt_rt.id == 0) return;
    EndTextureMode();
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    ClearBackground(BLACK);
    DrawTexturePro(g_virt_rt.texture,
                   (Rectangle){ 0, 0, (float)g_vw, -(float)g_vh },
                   (Rectangle){ 0, 0, (float)sw, (float)sh },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
#else
    (void)blit;
#endif
}

Vector2 ui_mouse_virt(void)
{
    Vector2 m = GetMousePosition();
#if defined(PLATFORM_ANDROID)
    if (g_vw > 0) {
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        if (sw > 0 && sh > 0) {
            m.x = m.x * g_vw / (float)sw;
            m.y = m.y * g_vh / (float)sh;
        }
    }
#endif
    return m;
}

Vector2 ui_touch_virt(int index)
{
    Vector2 t = GetTouchPosition(index);
#if defined(PLATFORM_ANDROID)
    if (g_vw > 0) {
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        if (sw > 0 && sh > 0) {
            t.x = t.x * g_vw / (float)sw;
            t.y = t.y * g_vh / (float)sh;
        }
    }
#endif
    return t;
}

void ui_keyboard_set(bool on)
{
    if (on == g_kb_on) return;
    g_kb_on = on;
    if (on) platform_keyboard_show();
    else platform_keyboard_hide();
}

static void center_text(const char *s, int y, int size, Color c)
{
    text_draw(s, ui_w() / 2 - text_measure(s, size) / 2, y, size, c);
}

static float clamp01f(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

static float ease_out(float t)
{
    t = clamp01f(t);
    return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

static bool ci_contains(const char *hay, const char *needle)
{
    if (!needle[0]) return true;
    size_t nl = strlen(needle);
    for (; *hay; hay++)
        if (strncasecmp(hay, needle, nl) == 0) return true;
    return false;
}

static void browser_rebuild_view(App *app)
{
    if (app->fview_cap < app->song_count) {
        app->fview_cap = app->song_count + 32;
        app->fview = realloc(app->fview, sizeof(int) * (size_t)app->fview_cap);
    }
    int n = 0;
    for (int i = 0; i < app->song_count; i++) {
        if (app->filter[0] && !ci_contains(GetFileName(app->songs[i]), app->filter)) continue;
        if (app->filter_mode == 1 && scores_plays_total(app->songs[i]) == 0) continue;
        if (app->filter_mode == 2 && scores_plays_total(app->songs[i]) > 0) continue;
        app->fview[n++] = i;
    }
    app->fview_n = n;
    if (app->song_sel >= n) app->song_sel = n > 0 ? n - 1 : 0;
    if (app->song_sel < 0) app->song_sel = 0;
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
    browser_rebuild_view(app);
}

static void start_analysis(App *app)
{
    int idx = app->fview_n > 0 ? app->fview[app->song_sel] : 0;
    snprintf(app->current_song, sizeof(app->current_song), "%s", app->songs[idx]);
    app->analyze_started = false;
    app->analyze_err[0] = 0;
    app->screen = SCR_ANALYZE;
}

/* portada de la cancion indicada, NO bloqueante: si esta en el cache se
 * carga al momento; si no, un hilo de fondo la extrae (leer un M4A de 10 MB
 * aqui trabaria la lista en cada cambio de seleccion) y en los frames
 * siguientes aparece. */
static atomic_bool g_cover_busy = false;

/* resultado de la ultima extraccion terminada: evita reintentar por frame
 * canciones sin portada embebida o con portada ilegible */
static char g_cover_done[1024];          /* cancion de la ultima extraccion */
static atomic_bool g_cover_done_ok = false;

static void cover_done_set(const char *song, bool ok)
{
    snprintf(g_cover_done, sizeof(g_cover_done), "%s", song);
    atomic_store(&g_cover_done_ok, ok);
}

typedef struct { char path[1024]; } CoverJob;

/* firma JPEG/PNG en los primeros bytes; evita pasar basura a stb_image */
static bool image_file_valid(const char *path);

/* resultado decodificado del worker: el hilo principal solo sube la textura
 * (decodificar un JPEG 1280x720 en el hilo principal causa el trabon de
 * audio al cambiar de cancion en equipos modestos) */
static pthread_mutex_t g_dec_mtx = PTHREAD_MUTEX_INITIALIZER;
static char g_dec_path[1024];
static unsigned char *g_dec_data = NULL;
static int g_dec_w = 0, g_dec_h = 0;

static void cover_result_set(const char *path, unsigned char *data, int w, int h)
{
    pthread_mutex_lock(&g_dec_mtx);
    free(g_dec_data);
    g_dec_data = data;
    g_dec_w = w;
    g_dec_h = h;
    if (data) snprintf(g_dec_path, sizeof(g_dec_path), "%s", path);
    else g_dec_path[0] = 0;
    pthread_mutex_unlock(&g_dec_mtx);
}

static void *cover_worker(void *arg)
{
    CoverJob *job = arg;
    char out[700] = { 0 };
    bool ok = cover_extract_to_cache(job->path, out, sizeof(out));
    unsigned char *data = NULL;
    int w = 0, h = 0;
    if (ok && out[0] && image_file_valid(out))
        data = image_decode_file_rgba(out, &w, &h);
    cover_result_set(ok ? job->path : "", data, w, h);
    cover_done_set(job->path, ok && data != NULL);
    free(job);
    atomic_store(&g_cover_busy, false);
    return NULL;
}

/* firma JPEG/PNG en los primeros bytes; evita pasar basura a stb_image */
static bool image_file_valid(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char h[4] = { 0 };
    size_t n = fread(h, 1, 4, f);
    fclose(f);
    if (n < 4) return false;
    if (h[0] == 0xFF && h[1] == 0xD8 && h[2] == 0xFF) return true;
    if (h[0] == 0x89 && h[1] == 'P' && h[2] == 'N' && h[3] == 'G') return true;
    return false;
}

static Texture2D *cover_get(App *app, const char *song_path)
{
    if (!song_path || !song_path[0]) return NULL;
    if ((app->cover_tex || app->cover_failed) && strcmp(app->cover_song, song_path) == 0)
        return (Texture2D *)app->cover_tex;
    if (app->cover_tex) {
        UnloadTexture(*(Texture2D *)app->cover_tex);
        free(app->cover_tex);
        app->cover_tex = NULL;
    }
    app->cover_failed = false;
    app->cover_song[0] = 0;

    /* el worker ya decodifico la portada de esta cancion a RAM: subir la
     * textura aqui cuesta una fraccion del JPEG completo del hilo principal */
    unsigned char *dec = NULL;
    int dw = 0, dh = 0;
    pthread_mutex_lock(&g_dec_mtx);
    if (g_dec_data && strcmp(g_dec_path, song_path) == 0) {
        dec = g_dec_data;
        dw = g_dec_w;
        dh = g_dec_h;
        g_dec_data = NULL;
        g_dec_path[0] = 0;
    }
    pthread_mutex_unlock(&g_dec_mtx);
    if (dec) {
        Image img = { dec, dw, dh, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        Texture2D t = LoadTextureFromImage(img);
        free(dec);
        if (t.id > 0) {
            Texture2D *p = malloc(sizeof(Texture2D));
            *p = t;
            app->cover_tex = p;
            snprintf(app->cover_song, sizeof(app->cover_song), "%s", song_path);
            return (Texture2D *)app->cover_tex;
        }
        app->cover_failed = true;
        snprintf(app->cover_song, sizeof(app->cover_song), "%s", song_path);
        return NULL;
    }

    /* el hilo de fondo ya proceso esta cancion y no encontro portada */
    if (g_cover_done[0] && strcmp(g_cover_done, song_path) == 0 &&
        !atomic_load(&g_cover_done_ok)) {
        app->cover_failed = true;
        snprintf(app->cover_song, sizeof(app->cover_song), "%s", song_path);
        return NULL;
    }
    if (!atomic_load(&g_cover_busy)) {
        CoverJob *job = malloc(sizeof(CoverJob));
        if (job) {
            snprintf(job->path, sizeof(job->path), "%s", song_path);
            atomic_store(&g_cover_busy, true);
            pthread_t th;
            if (pthread_create(&th, NULL, cover_worker, job) == 0)
                pthread_detach(th);
            else {
                free(job);
                atomic_store(&g_cover_busy, false);
            }
        }
    }
    return NULL;
}

static void cover_unload(App *app)
{
    if (app->cover_tex) {
        UnloadTexture(*(Texture2D *)app->cover_tex);
        free(app->cover_tex);
        app->cover_tex = NULL;
    }
    app->cover_song[0] = 0;
    app->cover_failed = false;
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
 * Con biblioteca registrada elige una pista aleatoria (raylib no carga m4a,
 * asi que solo se consideran wav/mp3/ogg/flac); si no hay candidatas o la
 * biblioteca esta vacia, cae a la pista generica. */
static void menu_music_unload(App *app)
{
    if (app->menu_music) {
        Music *m = app->menu_music;
        StopMusicStream(*m);
        UnloadMusicStream(*m);
        free(m);
        app->menu_music = NULL;
    }
    app->menu_music_paused = false;
}

static void menu_music_load(App *app)
{
    menu_music_unload(app);

    /* candidatas en orden aleatorio: biblioteca (solo formatos de raylib) y
     * como ultima opcion la pista generica */
    const char *cands[520];
    int nc = 0;
    if (app->song_count > 0) {
        int start = rand() % app->song_count;
        for (int k = 0; k < app->song_count && nc < 512; k++) {
            const char *c = app->songs[(start + k) % app->song_count];
            if (IsFileExtension(GetFileName(c), ".wav;.mp3;.ogg;.flac"))
                cands[nc++] = c;
        }
        if (nc == 0)
            diag_step("menu-music: la biblioteca no tiene pistas wav/mp3/ogg/flac, "
                      "pruebo con la generica");
    }
    cands[nc++] = "music/demo.wav";

    Music *m = NULL;
    const char *path = NULL;
    for (int i = 0; i < nc; i++) {
        if (!FileExists(cands[i])) continue;
        m = malloc(sizeof(Music));
        *m = LoadMusicStream(cands[i]);
        if (IsMusicValid(*m)) {
            path = cands[i];
            break;
        }
        diag_step("menu-music: no se pudo cargar %s, pruebo la siguiente",
                  GetFileName(cands[i]));
        free(m);
        m = NULL;
    }
    if (!m) {
        diag_step("menu-music: sin musica de fondo disponible");
        return;
    }
    m->looping = true;
    SetMusicVolume(*m, app->config.volume);
    PlayMusicStream(*m);
    app->menu_music = m;
    app->menu_music_paused = false;
    if (app->config.volume <= 0.001f)
        diag_step("menu-music: AVISO volumen 0 en config, no se oira (subelo en opciones [O])");
    diag_step("menu-music: %s sonando, %.0fs, volumen=%.2f",
              GetFileName(path), (double)m->frameCount / m->stream.sampleRate,
              app->config.volume);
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
    srand((unsigned)time(NULL));
    diag_step("app_init: config_load");
    config_load(&app->config);
    sfx_set_master(app->config.sfx_volume);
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
    menu_music_load(app);   /* nueva biblioteca: pista de menu aleatoria nueva */
}

void app_shutdown(App *app)
{
    if (app->analyze_job) {
        pthread_join(app->analyze_thread, NULL);
        free(app->analyze_job);
        app->analyze_job = NULL;
        app->analyze_running = false;
    }
    cover_unload(app);
    if (app->game) { game_free(app->game); app->game = NULL; }
    if (app->chart) { chart_free(app->chart); app->chart = NULL; }
    if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }
    menu_music_unload(app);
    free_songs(app);
    scores_shutdown();
    config_save(&app->config);
}

/* ------------------------------ ui kit ------------------------------ */

static void draw_menu_bg(float time)
{
    int w = ui_w(), h = ui_h();
    ClearBackground(BG_COL);

    /* resplandor superior */
    Color glow = ACCENT;
    glow.a = 30;
    DRAW_CIRCLE_GRADIENT(w / 2, -80, 520.0f, glow, ((Color){ 15, 14, 23, 0 }));

    /* notas flotantes de fondo */
    for (int i = 0; i < 10; i++) {
        float speed = 24.0f + (float)(i % 4) * 9.0f;
        float x = fmodf(time * speed + (float)(i * 197), (float)(w + 160)) - 80.0f;
        float y = (float)(i * 89 % h) + sinf(time * 0.7f + i) * 26.0f;
        Color c = STRIPE[i % 5];
        c.a = 14;
        Vector2 p1 = { x, y }, p2 = { x + 10, y + 34 };
        if (i % 2) { p2 = (Vector2){ x + 34, y + 10 }; }
        DrawRectanglePro((Rectangle){ p1.x, p1.y, fabsf(p2.x - p1.x) + 12,
                                      fabsf(p2.y - p1.y) + 12 },
                         (Vector2){ 0, 0 }, 0.0f, c);
    }

    /* rejilla tenue inferior */
    for (int gx = 0; gx < w; gx += 64) {
        Color gc = ACCENT;
        gc.a = 8;
        DrawLine(gx, h / 2, gx, h, gc);
    }
    for (int gy = h / 2; gy < h; gy += 64) {
        Color gc = ACCENT;
        gc.a = 8;
        DrawLine(0, gy, w, gy, gc);
    }
}

static void quad_corners(Rectangle r, float deg, Vector2 out[4])
{
    Vector2 c = { r.x + r.width / 2, r.y + r.height / 2 };
    float s = sinf(deg * DEG2RAD), co = cosf(deg * DEG2RAD);
    Vector2 pts[4] = {
        { r.x, r.y }, { r.x + r.width, r.y },
        { r.x + r.width, r.y + r.height }, { r.x, r.y + r.height }
    };
    for (int i = 0; i < 4; i++) {
        float dx = pts[i].x - c.x, dy = pts[i].y - c.y;
        out[i].x = c.x + dx * co - dy * s;
        out[i].y = c.y + dx * s + dy * co;
    }
}

static void fill_quad(const Vector2 *c, Color col)
{
    DrawTriangle(c[0], c[1], c[2], col);
    DrawTriangle(c[0], c[2], c[1], col);
    DrawTriangle(c[0], c[2], c[3], col);
    DrawTriangle(c[0], c[3], c[2], col);
}

static void stroke_quad(const Vector2 *c, float th, Color col)
{
    for (int i = 0; i < 4; i++) DrawLineEx(c[i], c[(i + 1) % 4], th, col);
}

static float ease_toward(float cur, float target, float dt, float speed)
{
    return cur + (target - cur) * (1.0f - expf(-speed * dt));
}

/* texto con desplazamiento automatico (marquesina) si excede max_w:
 * pausa al inicio, va y vuelve; si cabe, se dibuja normal */
static void text_marquee(const char *s, int x, int y, int fs, Color c, float max_w)
{
    float tw = text_measure(s, fs);
    if (max_w <= 0) return;
    if (tw <= max_w) { text_draw(s, x, y, fs, c); return; }
    double t = fmod(GetTime(), 7.0);
    float range = tw - max_w + 36.0f;
    float off = 0.0f;
    if (t > 2.2) {
        float u = (float)((t - 2.2) / 4.8);
        float p = u < 0.5f ? u * 2.0f : 2.0f - u * 2.0f;
        off = range * p;
    }
    BeginScissorMode(x, y - 2, (int)max_w, fs + 8);
    text_draw(s, x - (int)off, y, fs, c);
    EndScissorMode();
}

static void panel(Rectangle r, unsigned char alpha)
{
    const float tilt = 1.3f;   /* perspectiva sutil, todos los paneles igual */
    Vector2 c[4];
    quad_corners(r, tilt, c);
    Vector2 sh[4];
    for (int i = 0; i < 4; i++) { sh[i].x = c[i].x + 12; sh[i].y = c[i].y + 18; }
    Color scol = { 0, 0, 0, (unsigned char)(alpha / 2) };
    fill_quad(sh, scol);
    Color fc = PANEL_COL;
    fc.a = alpha;
    fill_quad(c, fc);
    stroke_quad(c, 1.4f, PANEL_BORDER);
    Color hi = { 255, 255, 255, 24 };
    DrawLineEx(c[0], c[1], 2.0f, hi);
    Color edge = ACCENT_SOFT;
    edge.a = 60;
    DrawLineEx(c[3], c[0], 2.0f, edge);
}

static bool ui_button(Rectangle r, const char *label, int fs, bool selected)
{
    Vector2 m = ui_mouse_virt();
    bool h = CheckCollisionPointRec(m, r);
    bool act = selected || h;
    Color fill = act ? (Color){ 150, 110, 255, 64 } : PANEL_HI;
    DrawRectangleRounded(r, 0.35f, 10, fill);
    DrawRectangleRoundedLinesEx(r, 0.35f, 10, act ? 2.0f : 1.4f,
                                act ? ACCENT : (Color){ 150, 110, 255, 70 });
    int tw = text_measure(label, fs);
    text_draw(label, (int)(r.x + r.width / 2) - tw / 2,
              (int)(r.y + r.height / 2) - fs / 2, fs, act ? TEXT_MAIN : TEXT_SUB);
    return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool ui_chip(Rectangle r, const char *label, bool active, int fs)
{
    Vector2 m = ui_mouse_virt();
    bool h = CheckCollisionPointRec(m, r);
    Color fill = active ? ACCENT_SOFT : PANEL_HI;
    if (h) fill = (Color){ 150, 110, 255, 110 };
    DrawRectangleRounded(r, 0.5f, 8, fill);
    DrawRectangleRoundedLinesEx(r, 0.5f, 8, 1.4f,
                                active ? ACCENT : (Color){ 150, 110, 255, 60 });
    int tw = text_measure(label, fs);
    text_draw(label, (int)(r.x + r.width / 2) - tw / 2,
              (int)(r.y + r.height / 2) - fs / 2, fs,
              active ? TEXT_MAIN : TEXT_SUB);
    return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

/* estadisticas del chart cacheado (cabecera del archivo .chart) */
static bool chart_stats(const char *song, Difficulty d, int lanes,
                        bool doubles, bool holds,
                        int *notes, float *bpm, float *duration)
{
    char *cache = chart_cache_path(song, d, lanes, doubles, holds);
    if (!cache) return false;
    FILE *f = fopen(cache, "r");
    free(cache);
    if (!f) return false;
    char tag[32];
    bool ok = false;
    while (fscanf(f, "%31s", tag) == 1) {
        if (!strcmp(tag, "bpm") && fscanf(f, "%f", bpm) == 1) ok = true;
        else if (!strcmp(tag, "duration") && fscanf(f, "%f", duration) != 1) { }
        else if (!strcmp(tag, "notes") && fscanf(f, "%d", notes) == 1) { }
    }
    fclose(f);
    return ok;
}

/* ------------------------------ title ------------------------------ */

static void draw_title(App *app)
{
    app->title_time += GetFrameTime();
    int w = ui_w(), h = ui_h();
    bool portrait = h > w;
    draw_menu_bg(app->title_time);

    /* ---- columna izquierda: logo + menu acoplado a la izquierda ---- */
    const int mx = portrait ? 32 : 72;   /* margen izquierdo del menu */
    const int mw = portrait ? w - 64 : 360; /* ancho de los botones */

    float pulse = 0.5f + 0.5f * sinf(app->title_time * 2.0f);
    Color glow = ACCENT;
    glow.a = (unsigned char)(26 + 26 * pulse);
    DRAW_CIRCLE_GRADIENT(mx + 120, 120, portrait ? 260.0f : 300.0f, glow, ((Color){ 15, 14, 23, 0 }));

    int fs = 96;
    const char *name = "MUSI";
    text_draw(name, mx + 5, 78, fs, (Color){ 0, 0, 0, 140 });
    text_draw(name, mx, 74, fs, TEXT_MAIN);
    float bar_w = 110.0f + 50.0f * pulse;
    DrawRectangle(mx, 182, (int)bar_w, 5, ACCENT);
    text_draw("TU MUSICA, TU RITMO", mx, 202, 20, ACCENT2);

    /* botones */
    const char *items[3] = { "JUGAR", "OPCIONES", "SALIR" };
    Rectangle btns[3];
    for (int i = 0; i < 3; i++)
        btns[i] = (Rectangle){ (float)mx, 300 + i * 76, (float)mw, 58 };

    /* ---- panel de mejores puntajes: a la derecha en horizontal, debajo en
     * vertical ---- */
    Rectangle rp = portrait
        ? (Rectangle){ 32, 300 + 3 * 76 + 24, (float)w - 64, (float)h - (300 + 3 * 76 + 24) - 32 }
        : (Rectangle){ mx + mw + 70, 74, (float)w - (mx + mw + 70) - 64, (float)h - 148 };
    panel(rp, 205);
    {
        int rx = (int)rp.x + 26;
        text_draw("MEJORES PUNTAJES", rx, (int)rp.y + 20, 16, ACCENT2);
        /* stats y top cacheados: recalcularlos por frame (O(canciones x records)
         * de strncmp) daba trabones de audio en menus en equipos modestos */
        static long c_total_plays = 0;
        static BestScore c_top[9];
        static int c_ntop = -1, c_songs = -1, c_scores = -1;
        int sver = scores_version();
        if (c_songs != app->song_count || c_scores != sver) {
            c_songs = app->song_count;
            c_scores = sver;
            c_total_plays = 0;
            for (int i = 0; i < app->song_count; i++)
                c_total_plays += scores_plays_total(app->songs[i]);
            c_ntop = scores_top(c_top, 9);
        }
        char stats[160];
        snprintf(stats, sizeof(stats), "%d canciones  -  %ld jugadas",
                 app->song_count, c_total_plays);
        text_draw(stats, rx, (int)rp.y + 46, 14, TEXT_SUB);
        DrawLine(rx, (int)(rp.y + 74), (int)(rp.x + rp.width - 26), (int)(rp.y + 74),
                 PANEL_BORDER);

        BestScore *top = c_top;
        int ntop = c_ntop;
        if (ntop == 0) {
            text_draw("Aun no hay records.", rx, (int)rp.y + 100, 17, TEXT_SUB);
            text_draw("Juega una cancion para empezar", rx, (int)rp.y + 126, 14, TEXT_SUB);
        }
        for (int i = 0; i < ntop; i++) {
            int ry = (int)rp.y + 88 + i * 44;
            Color rc = RANK_COLOR[top[i].rank];
            Rectangle rchip = { rx, ry, 44, 28 };
            DrawRectangleRounded(rchip, 0.35f, 6, (Color){ 255, 255, 255, 14 });
            int rw2 = text_measure(RANK_NAME[top[i].rank], 16);
            text_draw(RANK_NAME[top[i].rank], (int)(rchip.x + 22) - rw2 / 2,
                      (int)rchip.y + 6, 16, rc);

            char nm[256];
            snprintf(nm, sizeof(nm), "%.180s", top[i].key);
            char *bar = strchr(nm, '|');
            if (bar) *bar = 0;
            char *base = strrchr(nm, '/');
            base = base ? base + 1 : nm;
            float avail = rp.width - 26 * 2 - 44 - 150;
            text_marquee(base, rx + 56, ry + 6, 16, TEXT_MAIN, avail);

            char sb[48];
            snprintf(sb, sizeof(sb), "%d", top[i].score);
            int sw2 = text_measure(sb, 18);
            text_draw(sb, (int)(rp.x + rp.width - 26) - sw2, ry + 4, 18, GOLD_COL);
            char ab[48];
            snprintf(ab, sizeof(ab), "%.1f%%", top[i].accuracy);
            int aw = text_measure(ab, 13);
            text_draw(ab, (int)(rp.x + rp.width - 26) - aw, ry + 26, 13, TEXT_SUB);
        }
    }

    if (!app->quit_confirm) {
        /* caja deslizante de seleccion */
        static float ts_y = 0, ts_x = 0;
        static int ts_last = -1;
        float dt = GetFrameTime();
        Rectangle tb = btns[app->title_sel];
        if (ts_last < 0) { ts_y = tb.y; ts_x = tb.x - 14; ts_last = app->title_sel; }
        if (ts_last != app->title_sel) { ts_x = tb.x - 44; ts_last = app->title_sel; }
        ts_y = ease_toward(ts_y, tb.y, dt, 13);
        ts_x = ease_toward(ts_x, tb.x - 14, dt, 13);
        Rectangle frame = { ts_x, ts_y - 6, tb.width + 28, tb.height + 12 };
        DrawRectangleRounded(frame, 0.3f, 10, (Color){ 150, 110, 255, 22 });
        DrawRectangleRoundedLinesEx(frame, 0.3f, 10, 1.6f, ACCENT_SOFT);

        int prev = app->title_sel;
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) app->title_sel = (app->title_sel + 2) % 3;
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) app->title_sel = (app->title_sel + 1) % 3;
        if (app->title_sel != prev) sfx_play(SFX_CLICK, 0.6f);

        bool clicked = false;
        for (int i = 0; i < 3; i++) {
            if (ui_button(btns[i], items[i], 26, i == app->title_sel)) {
                app->title_sel = i;
                clicked = true;
            }
        }
        bool activate = clicked || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
        if (activate) {
            sfx_play(SFX_CONFIRM, 0.9f);
            if (app->title_sel == 0) app->screen = SCR_BROWSER;
            else if (app->title_sel == 1) app->screen = SCR_OPTIONS;
            else app->quit_confirm = true;
        }
        if (ui_back_pressed()) {
            sfx_play(SFX_BACK, 0.8f);
            app->quit_confirm = true;
        }
        if (IsFileDropped()) handle_dropped(app);

        text_draw("Arrastra una cancion (M4A, MP3, FLAC, OGG, WAV)", mx, h - 96, 15, TEXT_SUB);
        text_draw("o configura tu directorio en Opciones.", mx, h - 74, 15, TEXT_SUB);
        text_draw("3/4/5 teclas  -  4 dificultades  -  records locales", mx, h - 46, 13, TEXT_SUB);
    } else {
        /* dialogo de salida */
        DrawRectangle(0, 0, w, h, (Color){ 8, 7, 13, 170 });
        Rectangle d = { (float)w / 2 - 230, (float)h / 2 - 110, 460, 200 };
        panel(d, 250);
        center_text("Salir de Musi?", (int)d.y + 34, 26, TEXT_MAIN);
        Rectangle yes = { d.x + 40, d.y + 108, 180, 52 };
        Rectangle no  = { d.x + 240, d.y + 108, 180, 52 };
        if (ui_button(yes, "Si, salir", 22, false) || IsKeyPressed(KEY_ESCAPE)) {
            if (IsKeyPressed(KEY_ESCAPE)) sfx_play(SFX_BACK, 0.8f);
            app->screen = SCR_QUIT;
            app->quit_confirm = false;
        }
        if (ui_button(no, "Seguir aqui", 22, false) ||
            IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
            sfx_play(SFX_BACK, 0.6f);
            app->quit_confirm = false;
        }
    }

    text_draw("v1.2", mx, h - 22, 12, (Color){ 120, 118, 140, 160 });
}

/* ------------------------------ browser ------------------------------ */

static void draw_browser(App *app)
{
    int w = ui_w(), h = ui_h();
    draw_menu_bg((float)GetTime() * 0.4f);
    browser_rebuild_view(app);
    int n = app->fview_n;
    int lanes = key_mode_lanes(app->config.key_mode);

    int prev_sel = app->song_sel;
    int prev_diff = (int)app->config.difficulty;

    bool filter_active = app->filter[0] != 0;
    bool was_editing = filter_active;   /* backspace borra; solo navega atras si no hay texto */
    if (ui_back_pressed()) {
        sfx_play(SFX_BACK, 0.8f);
        ui_keyboard_set(false);
        if (filter_active || app->filter_mode != 0) {
            app->filter[0] = 0;
            app->filter_mode = 0;
            browser_rebuild_view(app);
        } else app->screen = SCR_TITLE;
    }
    if (!filter_active && IsKeyPressed(KEY_O)) { sfx_play(SFX_CONFIRM, 0.7f); app->screen = SCR_OPTIONS; }
    if (!filter_active && IsKeyPressed(KEY_R)) { sfx_play(SFX_CLICK, 0.7f); load_music_dir(app); }

    /* busqueda por texto (filtra la lista) */
    int ch;
    while ((ch = platform_next_char()) > 0) {
        if (ch >= 32 && ch < 127 && strlen(app->filter) < sizeof(app->filter) - 1) {
            size_t len = strlen(app->filter);
            app->filter[len] = (char)ch;
            app->filter[len + 1] = 0;
            browser_rebuild_view(app);
        }
    }
    /* backspace: borra (con auto-repeticion) y NUNCA navega atras durante la
     * misma pulsacion, aunque el texto llegue a vaciarse a mitad de repeticion */
    static bool bs_guard = false;   /* hay texto borrado en esta pulsacion */
    static float bs_held = 0.0f;    /* segundos manteniendo la tecla */
    if (IsKeyPressed(KEY_BACKSPACE)) {
        bs_held = 0.0f;
        size_t len = strlen(app->filter);
        if (len > 0) {
            app->filter[len - 1] = 0;
            bs_guard = true;
            browser_rebuild_view(app);
        }
    } else if (IsKeyDown(KEY_BACKSPACE)) {
        bs_held += GetFrameTime();
        if (bs_held > 0.35f && strlen(app->filter) > 0) {
            static float bs_rep = 0.0f;
            bs_rep += GetFrameTime();
            if (bs_rep >= 0.05f) {
                bs_rep = 0.0f;
                size_t len = strlen(app->filter);
                app->filter[len - 1] = 0;
                bs_guard = true;
                browser_rebuild_view(app);
            }
        }
    }
    if (IsKeyReleased(KEY_BACKSPACE)) bs_guard = false;

    /* layout: fila 2 = buscador + filtros + dificultad; paneles debajo */
    bool portrait = h > w;
    Rectangle list = portrait
        ? (Rectangle){ 40, 132, (float)w - 80, (float)h * 0.42f }
        : (Rectangle){ 40, 132, w * 0.58f, (float)h - 132 - 58 };
    Rectangle info = portrait
        ? (Rectangle){ 40, list.y + list.height + 16, (float)w - 80, (float)h - list.y - list.height - 74 }
        : (Rectangle){ list.x + list.width + 20, 132, (float)w - list.x - list.width - 60,
                       (float)h - 132 - 58 };
    float row_h = 52;
    int visible = (int)((list.height - 16) / row_h);
    if (visible < 1) visible = 1;

    /* teclado */
    if (n > 0) {
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) app->song_sel++;
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) app->song_sel--;
        if (IsKeyPressed(KEY_PAGE_DOWN)) app->song_sel += visible;
        if (IsKeyPressed(KEY_PAGE_UP)) app->song_sel -= visible;
        if (app->song_sel < 0) app->song_sel = 0;
        if (app->song_sel >= n) app->song_sel = n - 1;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
            sfx_play(SFX_CONFIRM, 0.9f);
            app->screen = SCR_SONGINFO;
        }
        float wheel = GetMouseWheelMove();
        app->song_sel -= (int)wheel;
        if (app->song_sel < 0) app->song_sel = 0;
        if (app->song_sel >= n) app->song_sel = n - 1;
    }
    if (IsFileDropped()) handle_dropped(app);

    /* header: volver / titulo / modo de teclas */
    Rectangle back_btn = { 24, 24, 110, 38 };
    if (ui_button(back_btn, "< Menu", 18, false) ||
        (IsKeyPressed(KEY_BACKSPACE) && !was_editing && !bs_guard)) {
        sfx_play(SFX_BACK, 0.8f);
        ui_keyboard_set(false);
        app->screen = SCR_TITLE;
    }
    center_text("ELIGE UNA CANCION", 30, 28, TEXT_MAIN);

    Rectangle km = { (float)w - 154, 24, 130, 38 };
    if (ui_chip(km, key_mode_name(app->config.key_mode), true, 17)) {
        app->config.key_mode = (app->config.key_mode + 1) % 3;
        sfx_play(SFX_CLICK, 0.8f);
    }

    /* fila 2: buscador (caja propia, bien visible) + filtros + dificultad */
    Rectangle search = { 40, 76, 300, 38 };
    /* teclado en pantalla: se abre al tocar el buscador y se cierra al tocar
     * cualquier otra parte (en escritorio, ui_keyboard_set es no-op) */
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        ui_keyboard_set(CheckCollisionPointRec(ui_mouse_virt(), search));
    DrawRectangleRounded(search, 0.4f, 8,
                         filter_active ? (Color){ 150, 110, 255, 55 }
                                       : (Color){ 255, 255, 255, 22 });
    DrawRectangleRoundedLinesEx(search, 0.4f, 8, filter_active ? 1.8f : 1.4f,
                                filter_active ? ACCENT : (Color){ 150, 110, 255, 130 });
    {
        char sb[96];
        snprintf(sb, sizeof(sb), "Buscar: %s_", app->filter);
        text_draw(sb, (int)search.x + 14, (int)search.y + 10, 16,
                  filter_active ? ACCENT2 : TEXT_SUB);
    }

    static const char *mode_names[3] = { "TODAS", "JUGADAS", "NUEVAS" };
    for (int i = 0; i < 3; i++) {
        Rectangle mr = { 356 + i * 104, 78, 96, 34 };
        if (ui_chip(mr, mode_names[i], app->filter_mode == i, 14)) {
            app->filter_mode = i;
            browser_rebuild_view(app);
            sfx_play(SFX_CLICK, 0.7f);
        }
    }

    /* la dificultad se elige en el panel de la cancion (ENTER), no aqui */

    /* lista de canciones */
    panel(list, 200);
    {
        char cnt[64];
        snprintf(cnt, sizeof(cnt), "%d de %d", n, app->song_count);
        int cw = text_measure(cnt, 15);
        text_draw(cnt, (int)(list.x + list.width) - cw - 14, (int)list.y + 11, 15, TEXT_SUB);
    }
    int first = 0;
    if (n > visible) {
        first = app->song_sel - visible / 2;
        if (first > n - visible) first = n - visible;
        if (first < 0) first = 0;
    }
    if (n == 0) {
        if (app->song_count == 0) {
            center_text("No hay canciones aqui.", (int)list.y + (int)list.height / 2 - 70, 22, TEXT_SUB);
#if defined(PLATFORM_ANDROID)
            center_text("Concede el permiso de audio y reinicia, o prueba otra carpeta en Opciones.",
                        (int)list.y + (int)list.height / 2 - 38, 15, TEXT_SUB);
#else
            char hint[600];
            snprintf(hint, sizeof(hint),
                     "Configura tu directorio en Opciones (tecla O) o arrastra archivos a la ventana.");
            center_text(hint, (int)list.y + (int)list.height / 2 - 38, 16, TEXT_SUB);
#endif
            Rectangle rb = { list.x + list.width / 2 - 110, (float)list.y + list.height / 2 + 4, 220, 44 };
            if (ui_button(rb, "Reintentar", 18, false)) {
                sfx_play(SFX_CLICK, 0.7f);
                load_music_dir(app);
            }
        } else {
            center_text("Sin coincidencias.", (int)list.y + (int)list.height / 2 - 20, 20, TEXT_SUB);
            center_text("Escribe para buscar; BACKSPACE borra; ESC limpia el filtro.",
                        (int)list.y + (int)list.height / 2 + 10, 15, TEXT_SUB);
        }
    } else {
        Vector2 m = ui_mouse_virt();

        /* caja deslizante de seleccion */
        static float bs_y = 0, bs_x = 0;
        static int bs_last = -1;
        float bdt = GetFrameTime();
        int syy = (int)list.y + 10 + (app->song_sel - first) * (int)row_h;
        Rectangle brow = { list.x + 10, (float)syy, list.width - 20, row_h - 8 };
        if (bs_last < 0) { bs_y = brow.y; bs_x = brow.x; bs_last = app->song_sel; }
        if (bs_last != app->song_sel) { bs_x = brow.x - 24; bs_last = app->song_sel; }
        if (app->song_sel >= first && app->song_sel < first + visible) {
            bs_y = ease_toward(bs_y, brow.y, bdt, 14);
            bs_x = ease_toward(bs_x, brow.x, bdt, 14);
            DrawRectangleRounded((Rectangle){ bs_x, bs_y, brow.width, brow.height }, 0.25f, 8,
                                 (Color){ 150, 110, 255, 44 });
            DrawRectangleRoundedLinesEx((Rectangle){ bs_x, bs_y, brow.width, brow.height }, 0.25f, 8,
                                        1.5f, ACCENT_SOFT);
        }

        int yy = (int)list.y + 10;
        for (int i = first; i < n && i < first + visible; i++, yy += (int)row_h) {
            int si = app->fview[i];
            Rectangle row = { list.x + 10, (float)yy, list.width - 20, row_h - 8 };
            bool sel = i == app->song_sel;
            bool hov = CheckCollisionPointRec(m, row);
            if (!sel && hov) DrawRectangleRounded(row, 0.25f, 8, (Color){ 255, 255, 255, 10 });
            /* franja de color */
            Rectangle stripe = { row.x + 6, row.y + 8, 5, row.height - 16 };
            Color sc = STRIPE[si % 5];
            sc.a = sel ? 255 : 120;
            DrawRectangleRec(stripe, sc);
            /* record */
            const BestScore *best = scores_find(app->songs[si], app->config.difficulty, lanes);
            /* nombre (marquesina si es largo; deja sitio al record a la derecha) */
            char shortname[448];
            snprintf(shortname, sizeof(shortname), "%s", GetFileName(app->songs[si]));
            float name_w = row.width - 24.0f - (best ? 150.0f : 12.0f);
            text_marquee(shortname, (int)row.x + 24, (int)row.y + 6, 19,
                         sel || hov ? TEXT_MAIN : TEXT_SUB, name_w);
            if (best) {
                char sb[64];
                snprintf(sb, sizeof(sb), "%d", best->score);
                int sw = text_measure(sb, 16);
                text_draw(sb, (int)(row.x + row.width - 76) - sw, (int)row.y + 8, 16, TEXT_SUB);
                Color rc = RANK_COLOR[best->rank];
                Rectangle rchip = { row.x + row.width - 62, row.y + 5, 48, 24 };
                DrawRectangleRounded(rchip, 0.5f, 6, (Color){ 255, 255, 255, 14 });
                int rw = text_measure(RANK_NAME[best->rank], 15);
                text_draw(RANK_NAME[best->rank], (int)(rchip.x + rchip.width / 2) - rw / 2,
                          (int)rchip.y + 5, 15, rc);
            }
            if (CheckCollisionPointRec(m, row) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (i == app->song_sel) { sfx_play(SFX_CONFIRM, 0.9f); app->screen = SCR_SONGINFO; }
                else app->song_sel = i;
            }
        }
        if (first > 0) center_text("^", (int)list.y + 4, 14, TEXT_SUB);
        if (first + visible < n) center_text("v", (int)(list.y + list.height - 20), 14, TEXT_SUB);
    }

    /* panel de informacion: portada a la izquierda, datos a su derecha,
     * mejor marca debajo con barra de nivel */
    panel(info, 200);
    if (n > 0) {
        int csi = app->fview[app->song_sel];
        const int pad = 22;
        int ix = (int)info.x + pad;

        /* portada (izquierda, con margen para las esquinas del panel) */
        Texture2D *cov = cover_get(app, app->songs[csi]);
        Rectangle cov_box = { info.x + pad, info.y + 22, 118, 118 };
        DrawRectangleRounded(cov_box, 0.08f, 6, (Color){ 0, 0, 0, 90 });
        if (cov) {
            float tw = (float)cov->width, th = (float)cov->height;
            float sc = tw > 0 && th > 0 ? fminf(cov_box.width / tw, cov_box.height / th) : 1.0f;
            float dw = tw * sc, dh = th * sc;
            Rectangle src = { 0, 0, tw, th };
            Rectangle dst = { cov_box.x + (cov_box.width - dw) / 2,
                              cov_box.y + (cov_box.height - dh) / 2, dw, dh };
            BeginScissorMode((int)cov_box.x, (int)cov_box.y,
                             (int)cov_box.width, (int)cov_box.height);
            DrawTexturePro(*cov, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
            EndScissorMode();
            DrawRectangleRoundedLinesEx(cov_box, 0.08f, 6, 1.4f, PANEL_BORDER);
        } else {
            const char *ph = "♪";
            int pw = text_measure(ph, 40);
            text_draw(ph, (int)(cov_box.x + cov_box.width / 2) - pw / 2,
                      (int)(cov_box.y + cov_box.height / 2) - 20, 40, PANEL_BORDER);
        }

        /* columna de datos a la derecha de la portada */
        int tx = (int)cov_box.x + (int)cov_box.width + 16;
        float name_max = (float)(info.x + info.width - pad) - (float)tx;
        char nm[448];
        snprintf(nm, sizeof(nm), "%s", GetFileName(app->songs[csi]));
        text_marquee(nm, tx, (int)info.y + 24, 17, TEXT_MAIN, name_max);

        int notes = 0; float bpm = 0, dur = 0;
        bool has = chart_stats(app->songs[csi], app->config.difficulty, lanes,
                               app->config.doubles, app->config.holds,
                               &notes, &bpm, &dur);
        char line[256];
        int ly = (int)info.y + 56;
        float level = 0.0f;
        if (has) {
            int mm = (int)dur / 60, ss = (int)dur % 60;
            float nps = dur > 0 ? (float)notes / dur : 0.0f;
            level = clamp01f(nps / 6.0f) * 9.0f + 1.0f;
            snprintf(line, sizeof(line), "BPM %.0f   -   %d:%02d", bpm, mm, ss);
            text_draw(line, tx, ly, 15, TEXT_SUB);
            ly += 24;
            snprintf(line, sizeof(line), "%d notas", notes);
            text_draw(line, tx, ly, 15, TEXT_SUB);
            ly += 24;
            snprintf(line, sizeof(line), "dificultad %s", difficulty_name(app->config.difficulty));
            text_draw(line, tx, ly, 15, TEXT_SUB);
        } else {
            text_draw("Sin analisis previo.", tx, ly, 15, TEXT_SUB);
            ly += 24;
            text_draw("Se analizara al jugar.", tx, ly, 15, TEXT_SUB);
        }

        /* barra de nivel bajo la portada */
        float bar_y = cov_box.y + cov_box.height + 18;
        float bar_w = info.width - pad * 2;
        text_draw("NIVEL", ix, (int)bar_y - 16, 12, ACCENT2);
        Rectangle track = { ix, bar_y, bar_w, 10 };
        DrawRectangleRounded(track, 0.5f, 4, (Color){ 255, 255, 255, 16 });
        if (level > 0) {
            float frac = clamp01f(level / 10.0f);
            Rectangle fillr = { ix, bar_y, bar_w * frac, 10 };
            Color lc = level > 6.5f ? (Color){ 255, 110, 130, 255 }
                     : level > 3.5f ? (Color){ 255, 205, 110, 255 }
                                    : (Color){ 130, 235, 160, 255 };
            DrawRectangleRounded(fillr, 0.5f, 4, lc);
        }
        if (level > 0) {
            snprintf(line, sizeof(line), "%.1f / 10", level);
            text_draw(line, ix, (int)bar_y + 16, 14, TEXT_SUB);
        }

        /* mejor marca */
        const BestScore *best = scores_find(app->songs[csi], app->config.difficulty, lanes);
        int plays = scores_plays_total(app->songs[csi]);
        int by = (int)bar_y + 44;
        DrawLine(ix, by, (int)(info.x + info.width - pad), by, PANEL_BORDER);
        text_draw("MEJOR MARCA", ix, by + 12, 14, ACCENT2);
        if (best) {
            snprintf(line, sizeof(line), "%d", best->score);
            text_draw(line, ix, by + 34, 28, GOLD_COL);
            Color rc = RANK_COLOR[best->rank];
            Rectangle rchip = { (int)(info.x + info.width - pad) - 52, by + 32, 52, 30 };
            DrawRectangleRounded(rchip, 0.35f, 6, (Color){ 255, 255, 255, 14 });
            int rw = text_measure(RANK_NAME[best->rank], 17);
            text_draw(RANK_NAME[best->rank], (int)(rchip.x + 26) - rw / 2,
                      (int)rchip.y + 6, 17, rc);
            snprintf(line, sizeof(line), "%.1f%%   -   combo %dx   -   jugadas %d",
                     best->accuracy, best->max_combo, plays);
            text_draw(line, ix, by + 72, 14, TEXT_SUB);
        } else {
            text_draw(plays > 0 ? "Sin record en esta dificultad" : "Aun sin jugar",
                      ix, by + 38, 15, TEXT_SUB);
        }
    } else {
        text_draw("Selecciona una cancion", (int)info.x + 22, (int)info.y + 60, 16, TEXT_SUB);
    }

    if (app->song_sel != prev_sel || (int)app->config.difficulty != prev_diff)
        sfx_play(SFX_CLICK, 0.5f);

    char hint[256];
    snprintf(hint, sizeof(hint),
             "Escribe para buscar  -  UP/DOWN elegir  -  ENTER preparar partida  -  LEFT/RIGHT dificultad  -  [O]pciones  -  [R] refrescar  -  ESC atras");
    center_text(hint, h - 42, 14, TEXT_SUB);
}

/* ------------------------------ song info / preparar partida ------------ */

static void draw_songinfo(App *app)
{
    int w = ui_w(), h = ui_h();
    draw_menu_bg((float)GetTime() * 0.4f);

    if (app->fview_n <= 0) { app->screen = SCR_BROWSER; return; }
    int csi = app->fview[app->song_sel];
    const char *song = app->songs[csi];
    int lanes = key_mode_lanes(app->config.key_mode);

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
        sfx_play(SFX_BACK, 0.8f);
        app->screen = SCR_BROWSER;
        return;
    }
    if (ui_button((Rectangle){ 24, 12, 110, 38 }, "< Atras", 18, false)) {
        sfx_play(SFX_BACK, 0.8f);
        app->screen = SCR_BROWSER;
        return;
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT))
        app->config.difficulty = (app->config.difficulty +
                                 (IsKeyPressed(KEY_RIGHT) ? 1 : DIFF_COUNT - 1)) % DIFF_COUNT;
    if (IsKeyPressed(KEY_D)) {
        app->config.doubles = !app->config.doubles;
        sfx_play(SFX_CLICK, 0.7f);
    }
    if (IsKeyPressed(KEY_H)) {
        app->config.holds = !app->config.holds;
        sfx_play(SFX_CLICK, 0.7f);
    }
    bool play = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);

    /* panel izquierdo: portada grande + nombre (apilado en vertical) */
    bool portrait = h > w;
    Rectangle lp = portrait
        ? (Rectangle){ 40, 60, (float)w - 80, 260 }
        : (Rectangle){ 40, 96, 380, (float)h - 96 - 60 };
    panel(lp, 215);
    {
        Texture2D *cov = cover_get(app, song);
        float cov_side = portrait ? lp.height - 56 : lp.width - 80;
        Rectangle cov_box = { lp.x + 40, lp.y + 28, cov_side, cov_side };
        DrawRectangleRounded(cov_box, 0.06f, 8, (Color){ 0, 0, 0, 90 });
        if (cov) {
            float tw = (float)cov->width, th = (float)cov->height;
            float sc = tw > 0 && th > 0 ? fminf(cov_box.width / tw, cov_box.height / th) : 1.0f;
            float dw = tw * sc, dh = th * sc;
            BeginScissorMode((int)cov_box.x, (int)cov_box.y,
                             (int)cov_box.width, (int)cov_box.height);
            DrawTexturePro(*cov, (Rectangle){ 0, 0, tw, th },
                           (Rectangle){ cov_box.x + (cov_box.width - dw) / 2,
                                        cov_box.y + (cov_box.height - dh) / 2, dw, dh },
                           (Vector2){ 0, 0 }, 0.0f, WHITE);
            EndScissorMode();
        } else {
            const char *ph = "MUSICA";
            int pw = text_measure(ph, 34);
            text_draw(ph, (int)(cov_box.x + cov_box.width / 2) - pw / 2,
                      (int)(cov_box.y + cov_box.height / 2) - 17, 34, PANEL_BORDER);
        }
        DrawRectangleRoundedLinesEx(cov_box, 0.06f, 8, 1.4f, PANEL_BORDER);

        char nm[400];
        snprintf(nm, sizeof(nm), "%s", GetFileName(song));
        text_marquee(nm, (int)lp.x + 28, (int)(cov_box.y + cov_box.height + 16), 20,
                     TEXT_MAIN, lp.width - 56);
    }

    /* panel derecho: datos + opciones de la partida (debajo en vertical) */
    Rectangle rp = portrait
        ? (Rectangle){ 40, lp.y + lp.height + 16, (float)w - 80,
                       (float)h - lp.y - lp.height - 76 }
        : (Rectangle){ lp.x + lp.width + 20, lp.y, (float)w - lp.x - lp.width - 100, lp.height };
    panel(rp, 215);
    {
        int rx = (int)rp.x + 28;
        int ry = (int)rp.y + 22;

        int notes = 0; float bpm = 0, dur = 0;
        bool has = chart_stats(song, app->config.difficulty, lanes,
                               app->config.doubles, app->config.holds,
                               &notes, &bpm, &dur);
        char line[256];
        if (has) {
            int mm = (int)dur / 60, ss = (int)dur % 60;
            snprintf(line, sizeof(line), "BPM %.0f   -   %d:%02d", bpm, mm, ss);
            text_draw(line, rx, ry, 19, ACCENT2);
            ry += 34;
            snprintf(line, sizeof(line), "%d notas (estimadas)", notes);
            text_draw(line, rx, ry, 16, TEXT_SUB);
            ry += 28;
        } else {
            text_draw("Sin analisis previo: se analizara al jugar (una vez).", rx, ry, 16,
                      TEXT_SUB);
            ry += 34;
        }

        const BestScore *best = scores_find(song, app->config.difficulty, lanes);
        int plays = scores_plays_total(song);
        DrawLine(rx, ry + 6, (int)(rp.x + rp.width - 28), ry + 6, PANEL_BORDER);
        ry += 22;
        text_draw("MEJOR MARCA (dificultad seleccionada)", rx, ry, 14, ACCENT2);
        ry += 28;
        if (best) {
            snprintf(line, sizeof(line), "%d", best->score);
            text_draw(line, rx, ry, 28, GOLD_COL);
            snprintf(line, sizeof(line), "%.1f%%   -   combo %dx   -   rango %s   -   jugadas %d",
                     best->accuracy, best->max_combo, RANK_NAME[best->rank], plays);
            text_draw(line, rx, ry + 36, 14, TEXT_SUB);
            ry += 72;
        } else {
            text_draw(plays > 0 ? "Sin record en esta dificultad" : "Aun sin jugar",
                      rx, ry + 4, 16, TEXT_SUB);
            ry += 44;
        }

        DrawLine(rx, ry + 4, (int)(rp.x + rp.width - 28), ry + 4, PANEL_BORDER);
        ry += 20;

        /* dificultad */
        text_draw("DIFICULTAD  (LEFT/RIGHT)", rx, ry, 13, ACCENT2);
        ry += 26;
        float pill_w = 110, gap = 8;
        for (int i = 0; i < DIFF_COUNT; i++) {
            Rectangle pr = { (float)rx + i * (pill_w + gap), ry - 2, pill_w, 32 };
            if (ui_chip(pr, difficulty_name((Difficulty)i),
                        i == (int)app->config.difficulty, 14))
                app->config.difficulty = (Difficulty)i;
        }
        ry += 52;

        /* estilo del chart */
        text_draw("ESTILO DEL CHART", rx, ry, 13, ACCENT2);
        ry += 26;
        Rectangle bd = { (float)rx, ry - 2, 210, 34 };
        if (ui_chip(bd, app->config.doubles ? "Tabs dobles: SI" : "Tabs dobles: NO",
                    app->config.doubles, 14) ) {
            app->config.doubles = !app->config.doubles;
            sfx_play(SFX_CLICK, 0.7f);
        }
        text_draw("[D]", (int)bd.x + bd.width + 10, (int)bd.y + 8, 13, TEXT_SUB);
        Rectangle bh = { (float)rx + 240, ry - 2, 220, 34 };
        if (ui_chip(bh, app->config.holds ? "Sostenidas: SI" : "Sostenidas: NO",
                    app->config.holds, 14)) {
            app->config.holds = !app->config.holds;
            sfx_play(SFX_CLICK, 0.7f);
        }
        text_draw("[H]", (int)bh.x + bh.width + 10, (int)bh.y + 8, 13, TEXT_SUB);
        ry += 52;

        /* boton jugar */
        Rectangle play_btn = { (float)rx, ry, 200, 52 };
        if (ui_button(play_btn, "JUGAR", 22, true)) play = true;
        text_draw("[ENTER] empezar  -  ESC volver", (int)play_btn.x + play_btn.width + 16,
                  (int)play_btn.y + 18, 14, TEXT_SUB);
    }

    if (play) {
        sfx_play(SFX_CONFIRM, 0.9f);
        start_analysis(app);
    }
}

/* ------------------------------ options ------------------------------ */

static void draw_options(App *app)
{
    int w = ui_w(), h = ui_h();
    draw_menu_bg((float)GetTime() * 0.4f);

    /* modal de directorio de musica */
    static bool dir_modal = false;
    static char dir_buf[512];
    static bool dir_invalid = false;
    if (dir_modal) {
        ui_keyboard_set(true);
        int c;
        while ((c = platform_next_char()) > 0) {
            if (c >= 32 && c < 127 && strlen(dir_buf) < sizeof(dir_buf) - 1) {
                size_t len = strlen(dir_buf);
                dir_buf[len] = (char)c;
                dir_buf[len + 1] = 0;
                dir_invalid = false;
            }
        }
        if (IsKeyPressed(KEY_BACKSPACE)) {
            size_t len = strlen(dir_buf);
            if (len > 0) dir_buf[len - 1] = 0;
            dir_invalid = false;
        }
        if (ui_back_pressed()) { dir_modal = false; ui_keyboard_set(false); }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
            if (dir_buf[0] && DirectoryExists(dir_buf)) {
                app_set_music_dir(app, dir_buf);
                config_save(&app->config);
                dir_modal = false;
                sfx_play(SFX_CONFIRM, 0.9f);
            } else {
                dir_invalid = true;
                sfx_play(SFX_BACK, 0.7f);
            }
        }
        DrawRectangle(0, 0, w, h, (Color){ 8, 7, 13, 180 });
        Rectangle d = { (float)w / 2 - 330, (float)h / 2 - 110, 660, 220 };
        panel(d, 250);
        center_text("DIRECTORIO DE MUSICA", (int)d.y + 26, 22, TEXT_MAIN);
        center_text("Se escanea la carpeta y sus subcarpetas.", (int)d.y + 58, 15, TEXT_SUB);
        Rectangle box = { d.x + 30, d.y + 86, d.width - 60, 46 };
        DrawRectangleRounded(box, 0.3f, 8, (Color){ 255, 255, 255, 14 });
        DrawRectangleRoundedLinesEx(box, 0.3f, 8, 1.6f, ACCENT_SOFT);
        char shown[514];
        snprintf(shown, sizeof(shown), "%s_", dir_buf);
        text_draw(shown, (int)box.x + 14, (int)box.y + 12, 19, TEXT_MAIN);
        if (dir_invalid)
            center_text("La ruta no existe o no es un directorio", (int)d.y + 150, 15,
                        (Color){ 255, 120, 130, 255 });
        center_text("[ENTER] aplicar   -   [ESC] cancelar", (int)d.y + 182, 15, TEXT_SUB);
        return;
    }

    /* filas: JUEGO (0-3) AUDIO (4-6) VISUAL (7) */
    enum { R_SPEED, R_DIFF, R_KEYS, R_DIR, R_MUSIC, R_SFX, R_OFFSET, R_DIM, R_COUNT };
    const int rows = R_COUNT;
    static int sel = 0;
    if (sel >= rows) sel = 0;

    if (ui_back_pressed() ||
        ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && sel != R_DIR)) {
        sfx_play(SFX_BACK, 0.8f);
        config_save(&app->config);
        app->screen = SCR_BROWSER;
        return;
    }

    int prev_sel = sel;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) sel = (sel + rows - 1) % rows;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) sel = (sel + 1) % rows;
    if (sel != prev_sel) sfx_play(SFX_CLICK, 0.6f);

    /* geometria: encabezados de seccion + filas */
    const int y0 = 118;
    const int row_h = 52, hdr_h = 34;
    Rectangle row_rect[R_COUNT], btn_l[R_COUNT], btn_r[R_COUNT];
    int ys[R_COUNT];
    {
        int y = y0;
        const char *sections[3] = { "JUEGO", "AUDIO", "VISUAL" };
        int sec_rows[3] = { 4, 3, 1 };
        int idx = 0;
        for (int s = 0; s < 3; s++) {
            y += hdr_h - 22; /* espacio + titulo compacto */
            for (int k = 0; k < sec_rows[s]; k++) {
                ys[idx] = y;
                row_rect[idx] = (Rectangle){ (float)w / 2 - 330, (float)y - 6, 660, 46 };
                btn_l[idx]    = (Rectangle){ (float)w / 2 + 232, (float)y - 2, 34, 38 };
                btn_r[idx]    = (Rectangle){ (float)w / 2 + 300, (float)y - 2, 34, 38 };
                y += row_h;
                idx++;
            }
            (void)sections;
        }
    }

    int left = IsKeyPressed(KEY_LEFT) ? -1 : IsKeyPressed(KEY_RIGHT) ? 1 : 0;

    Vector2 m = ui_mouse_virt();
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
        case R_SPEED: {
            int ns = app->config.scroll_speed + left;
            if (ns < 1) ns = 1;
            if (ns > 10) ns = 10;
            if (ns != app->config.scroll_speed) { app->config.scroll_speed = ns; changed = true; }
            break;
        }
        case R_DIFF:
            app->config.difficulty = (Difficulty)((app->config.difficulty + left + DIFF_COUNT) % DIFF_COUNT);
            changed = true;
            break;
        case R_KEYS:
            app->config.key_mode = (app->config.key_mode + left + 3) % 3;
            changed = true;
            break;
        case R_DIR:
            break; /* se aplica con ENTER (modal) */
        case R_MUSIC: {
            float nv = app->config.volume + left * 0.05f;
            if (nv < 0) nv = 0;
            if (nv > 1) nv = 1;
            if (nv != app->config.volume) { app->config.volume = nv; changed = true; }
            break;
        }
        case R_SFX: {
            float nv = app->config.sfx_volume + left * 0.05f;
            if (nv < 0) nv = 0;
            if (nv > 1) nv = 1;
            if (nv != app->config.sfx_volume) {
                app->config.sfx_volume = nv;
                sfx_set_master(nv);
                changed = true;
            }
            break;
        }
        case R_OFFSET:
            app->config.offset_ms += left * (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? 5 : 1);
            changed = true;
            break;
        case R_DIM: {
            float nv = app->config.dim + left * 0.05f;
            if (nv < 0) nv = 0;
            if (nv > 1) nv = 1;
            if (nv != app->config.dim) { app->config.dim = nv; changed = true; }
            break;
        }
        }
    }
    if (changed) sfx_play(SFX_CLICK, 0.8f);

    center_text("OPCIONES", 44, 30, TEXT_MAIN);

    const char *names[R_COUNT] = {
        "Velocidad", "Dificultad", "Modo de teclas", "Directorio",
        "Musica", "Efectos", "Offset de audio", "Oscurecer fondo"
    };
    char vals[R_COUNT][96];
    snprintf(vals[R_SPEED], 96, "%d", app->config.scroll_speed);
    snprintf(vals[R_DIFF], 96, "%s", difficulty_name(app->config.difficulty));
    snprintf(vals[R_KEYS], 96, "%s", key_mode_name(app->config.key_mode));
    {
        const char *md = app->config.music_dir;
        size_t ml = strlen(md);
        if (ml > 92) snprintf(vals[R_DIR], 96, "...%.92s", md + ml - 92);
        else snprintf(vals[R_DIR], 96, "%s", md);
    }
    snprintf(vals[R_MUSIC], 96, "%d%%", (int)(app->config.volume * 100));
    snprintf(vals[R_SFX], 96, "%d%%", (int)(app->config.sfx_volume * 100));
    snprintf(vals[R_OFFSET], 96, "%+d ms", app->config.offset_ms);
    snprintf(vals[R_DIM], 96, "%d%%", (int)(app->config.dim * 100));

    const char *help[R_COUNT] = {
        "rapidez de caida de las notas",
        "densidad del chart generado",
        "3K: D F J  -  4K: D F J K  -  5K: D F ESPACIO J K",
        "[ENTER] escribir ruta de tu biblioteca (con subcarpetas)",
        "volumen de la musica",
        "volumen de clicks y juicios",
        "mas alto = notas tarde (si te suena adelantado, subelo)",
        " atenua el fondo durante la partida"
    };

    /* caja deslizante de seleccion */
    {
        static float os_y = 0, os_x = 0;
        static int os_last = -1;
        float odt = GetFrameTime();
        Rectangle tr = row_rect[sel];
        if (os_last < 0) { os_y = tr.y; os_x = tr.x - 10; os_last = sel; }
        if (os_last != sel) { os_x = tr.x - 40; os_last = sel; }
        os_y = ease_toward(os_y, tr.y, odt, 13);
        os_x = ease_toward(os_x, tr.x - 10, odt, 13);
        Rectangle of_ = { os_x, os_y - 4, tr.width + 20, tr.height + 8 };
        DrawRectangleRounded(of_, 0.22f, 10, (Color){ 150, 110, 255, 18 });
        DrawRectangleRoundedLinesEx(of_, 0.22f, 10, 1.6f, ACCENT_SOFT);
    }

    for (int i = 0; i < rows; i++) {
        int y = ys[i];
        bool act = i == sel;
        Color c = act ? TEXT_MAIN : TEXT_SUB;
        text_draw(names[i], w / 2 - 290, y, 21, c);
        int vw = text_measure(vals[i], 21);
        text_draw(vals[i], w / 2 + 216 - vw, y, 21, act ? ACCENT : TEXT_SUB);
        text_draw(help[i], w / 2 - 290, y + 24, 13, TEXT_SUB);
        if (act && i != R_DIR) {
            Color ha = CheckCollisionPointRec(m, btn_l[i]) ? ACCENT : ACCENT_SOFT;
            Color hb = CheckCollisionPointRec(m, btn_r[i]) ? ACCENT : ACCENT_SOFT;
            text_draw("<", (int)btn_l[i].x + 10, y, 22, ha);
            text_draw(">", (int)btn_r[i].x + 10, y, 22, hb);
        }
        if (act && i == R_DIR &&
            (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
            snprintf(dir_buf, sizeof(dir_buf), "%s", app->config.music_dir);
            dir_invalid = false;
            dir_modal = true;
            sfx_play(SFX_CONFIRM, 0.8f);
        }
        if (i == R_MUSIC || i == R_SFX || i == R_DIM) {
            float v = i == R_MUSIC ? app->config.volume
                    : i == R_SFX   ? app->config.sfx_volume
                                   : app->config.dim;
            DrawRectangle(w / 2 - 290, y + 44, 460, 5, (Color){ 255, 255, 255, 22 });
            DrawRectangle(w / 2 - 290, y + 44, (int)(460 * v), 5, i == R_DIM ? ACCENT2 : ACCENT);
        }
    }

    center_text("[ENTER/ESC] volver y guardar   -   raton: click en < y >", h - 44, 15, TEXT_SUB);
}

/* ------------------------------ analyze ------------------------------ */

/* Decodificar + analizar puede tardar segundos: se hace en un hilo de fondo
 * para que el frame siga vivo (animacion, musica del menu) en vez de
 * congelar el juego un bloque entero. Solo se toca raylib desde el hilo
 * principal; el worker usa stdio/analysis puros. */
typedef struct {
    char      song[1024];
    int       difficulty, lanes;
    bool      doubles, holds;

    Chart    *chart;      /* resultado (cache o analisis) */
    SongData *song_data;  /* audio decodificado */
    char      err[512];
    atomic_bool done;
} AnalyzeJob;

static void *analyze_worker(void *arg)
{
    AnalyzeJob *j = arg;
    j->chart = NULL;
    j->song_data = NULL;
    j->err[0] = 0;

    char *cache = chart_cache_path(j->song, j->difficulty, j->lanes,
                                   j->doubles, j->holds);
    if (cache && access(cache, R_OK) == 0) {
        j->chart = chart_load(cache);
        diag_step("chart desde cache: %d notas, bpm %.0f",
                  j->chart ? j->chart->count : -1,
                  j->chart ? j->chart->bpm : 0.0f);
    }
    j->song_data = audio_decode(j->song, j->err, sizeof(j->err));
    if (!j->song_data) {
        if (j->chart) { chart_free(j->chart); j->chart = NULL; }
        free(cache);
        atomic_store(&j->done, true);
        return NULL;
    }
    if (!j->chart) {
        float *mono = song_data_mono_float(j->song_data);
        j->chart = mono ? analysis_generate(mono, j->song_data->sample_rate,
                                            j->song_data->frame_count,
                                            j->difficulty, j->lanes,
                                            j->doubles, j->holds)
                        : NULL;
        free(mono);
        if (!j->chart) {
            diag_step("analisis: 0 notas");
            snprintf(j->err, sizeof(j->err),
                     "No se detectaron notas en esta cancion");
            free(cache);
            atomic_store(&j->done, true);
            return NULL;
        }
        diag_step("analisis: %d notas, bpm %.0f, duracion %.1fs",
                  j->chart->count, j->chart->bpm, j->chart->duration);
        if (cache) chart_save(j->chart, cache);
    }
    free(cache);
    atomic_store(&j->done, true);
    return NULL;
}

static void analyze_collect(App *app);

static void analyze_launch(App *app)
{
    if (app->game) { game_free(app->game); app->game = NULL; }
    if (app->chart) { chart_free(app->chart); app->chart = NULL; }
    if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }
    app->analyze_err[0] = 0;

    AnalyzeJob *j = calloc(1, sizeof(AnalyzeJob));
    if (!j) {
        snprintf(app->analyze_err, sizeof(app->analyze_err), "Sin memoria");
        app->screen = SCR_ERROR;
        return;
    }
    snprintf(j->song, sizeof(j->song), "%s", app->current_song);
    j->difficulty = app->config.difficulty;
    j->lanes = key_mode_lanes(app->config.key_mode);
    j->doubles = app->config.doubles;
    j->holds = app->config.holds;
    atomic_init(&j->done, false);
    app->analyze_job = j;
    app->analyze_running = true;
    if (pthread_create(&app->analyze_thread, NULL, analyze_worker, j) != 0) {
        app->analyze_running = false;
        app->analyze_thread = (pthread_t)0;
        analyze_worker(j);   /* sin hilos: bloquea, pero funciona */
        analyze_collect(app);
    }
}

static void analyze_collect(App *app)
{
    AnalyzeJob *j = app->analyze_job;
    app->analyze_job = NULL;
    app->analyze_running = false;
    app->analyze_thread = (pthread_t)0;

    app->chart = j->chart;
    app->song_data = j->song_data;
    snprintf(app->analyze_err, sizeof(app->analyze_err), "%s", j->err);
    free(j);
    if (!app->song_data || !app->chart) {
        app->screen = SCR_ERROR;
        return;
    }

    char cover_path[720];
    cover_path[0] = 0;
    {
        char base[700];
        if (cover_cache_base(app->current_song, base, sizeof(base))) {
            static const char *exts[2] = { ".jpg", ".png" };
            for (int e = 0; e < 2; e++) {
                snprintf(cover_path, sizeof(cover_path), "%s%s", base, exts[e]);
                if (FileExists(cover_path)) break;
                cover_path[0] = 0;
            }
        }
    }
    app->game = game_create(app->chart, app->song_data, &app->config,
                            cover_path[0] ? cover_path : NULL);
    app->screen = SCR_GAME;
}

static void draw_analyze(App *app)
{
    int h = ui_h();
    draw_menu_bg((float)GetTime() * 0.4f);
    center_text("Analizando y generando el chart...", h / 2 - 40, 24, TEXT_MAIN);
    center_text(GetFileName(app->current_song), h / 2, 17, TEXT_SUB);
    static float t = 0;
    t += GetFrameTime();
    int dots = (int)(t * 3.0f) % 4;
    char d[8] = { 0 };
    for (int i = 0; i < dots; i++) d[i] = '.';
    center_text(d, h / 2 + 34, 24, ACCENT);

    if (!app->analyze_started) {
        app->analyze_started = true;
        analyze_launch(app);
        return;
    }
    if (!app->analyze_running) return;
    AnalyzeJob *j = app->analyze_job;
    if (!j || !atomic_load(&j->done)) return;
    pthread_join(app->analyze_thread, NULL);
    analyze_collect(app);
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
    app->result_time = 0.0f;
    app->screen = SCR_RESULTS;
}

static void draw_results(App *app)
{
    int w = ui_w(), h = ui_h();
    draw_menu_bg((float)GetTime() * 0.4f);
    app->result_time += GetFrameTime();
    float t = app->result_time;
    int rank = game_rank(&app->result);

    Rectangle card = { (float)w / 2 - 330, 40, 660, (float)h - 130 };
    panel(card, 235);

    char title[512];
    snprintf(title, sizeof(title), "%s", GetFileName(app->current_song));
    center_text(title, 58, 22, TEXT_SUB);
    char difline[96];
    snprintf(difline, sizeof(difline), "%s  -  %s", difficulty_name(app->config.difficulty),
             key_mode_name(app->config.key_mode));
    center_text(difline, 86, 17, ACCENT);

    /* rank con aparicion animada */
    float ap = ease_out(t / 0.5f);
    int fs = (int)(44 + 106 * ap);
    if (fs < 10) fs = 10;
    Color rc = RANK_COLOR[rank];
    rc.a = (unsigned char)(255 * clamp01f(t / 0.25f));
    int rw = text_measure(RANK_NAME[rank], fs);
    text_draw(RANK_NAME[rank], w / 2 - rw / 2, 288 - fs / 2, fs, rc);

    /* score con count-up */
    float sp = ease_out(t / 1.1f);
    char buf[128];
    snprintf(buf, sizeof(buf), "%d", (int)(app->result.score * sp));
    center_text(buf, 316, 46, TEXT_MAIN);
    if (app->new_best && t > 0.6f) {
        float blink = 0.6f + 0.4f * sinf(t * 6.0f);
        Color nb = GOLD_COL;
        nb.a = (unsigned char)(255 * blink);
        center_text("!NUEVO RECORD!", 372, 20, nb);
    } else if (t > 0.6f) {
        snprintf(buf, sizeof(buf), "record: %d", app->prev_best);
        center_text(buf, 372, 16, TEXT_SUB);
    }

    snprintf(buf, sizeof(buf), "Precision %.2f%%        Combo max %dx",
             app->result.accuracy, app->result.max_combo);
    center_text(buf, 404, 20, TEXT_MAIN);

    /* insignia Full Combo / All Perfect */
    if (app->chart && app->chart->count > 0) {
        int miss = app->result.counts[3];
        int good = app->result.counts[2];
        int hit = 0;
        for (int i = 0; i < 4; i++) hit += app->result.counts[i];
        bool fc = miss == 0 && hit >= app->chart->count;
        bool ap = fc && good == 0;
        if (fc && t > 0.8f) {
            float pop = 1.0f + 0.18f * ease_out((t - 0.8f) / 0.25f);
            Color bc = ap ? (Color){ 120, 255, 210, 255 } : GOLD_COL;
            bc.a = (unsigned char)(255 * clamp01f((t - 0.8f) / 0.2f));
            const char *label = ap ? "ALL PERFECT" : "FULL COMBO";
            int bfs = (int)(22 * pop);
            int bw2 = text_measure(label, bfs);
            Rectangle badge = { (float)w / 2 - bw2 / 2 - 18, 430 - bfs / 2 - 4,
                                (float)bw2 + 36, (float)bfs + 10 };
            Color bg = bc;
            bg.a = (unsigned char)(40 * bc.a / 255);
            DrawRectangleRounded(badge, 0.5f, 8, bg);
            DrawRectangleRoundedLinesEx(badge, 0.5f, 8, 2.0f, bc);
            text_draw(label, w / 2 - bw2 / 2, 430 - bfs / 2, bfs, bc);
        }
    }

    /* barras de juicio */
    const char *names[4] = { "PERFECT", "GREAT", "GOOD", "MISS" };
    Color cols[4] = {
        { 120, 255, 210, 255 }, { 110, 185, 255, 255 },
        { 255, 205, 110, 255 }, { 255, 95, 110, 255 }
    };
    int total = 0;
    for (int i = 0; i < 4; i++) total += app->result.counts[i];
    float bp = ease_out((t - 0.25f) / 0.7f);
    int bx = (int)card.x + 120;
    int bw = (int)card.width - 240;
    for (int i = 0; i < 4; i++) {
        int y = 448 + i * 34;
        text_draw(names[i], bx, y, 15, cols[i]);
        float frac = total > 0 ? (float)app->result.counts[i] / (float)total : 0.0f;
        DrawRectangle(bx, y + 22, bw, 6, (Color){ 255, 255, 255, 18 });
        if (bp > 0)
            DrawRectangle(bx, y + 22, (int)(bw * frac * bp), 6, cols[i]);
        snprintf(buf, sizeof(buf), "x%d", app->result.counts[i]);
        text_draw(buf, bx + bw + 14, y, 15, TEXT_MAIN);
    }

    /* botones */
    Rectangle retry = { (float)w / 2 - 240, (float)h - 118, 220, 52 };
    Rectangle menu  = { (float)w / 2 + 20,  (float)h - 118, 220, 52 };
    bool b1 = ui_button(retry, "OTRA VEZ", 20, false);
    bool b2 = ui_button(menu, "AL MENU", 20, false);
    center_text("[ENTER] otra vez      [ESC] menu", h - 48, 14, TEXT_SUB);

    if (b1 || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        sfx_play(SFX_CONFIRM, 0.9f);
        app->screen = SCR_ANALYZE;
        app->analyze_started = false;
        app->analyze_err[0] = 0;
    }
    if (b2 || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
        sfx_play(SFX_BACK, 0.8f);
        if (app->chart) { chart_free(app->chart); app->chart = NULL; }
        if (app->song_data) { song_data_free(app->song_data); app->song_data = NULL; }
        load_music_dir(app);
        app->screen = SCR_BROWSER;
    }
}

/* ------------------------------ error ------------------------------ */

static void draw_error(App *app)
{
    int w = ui_w(), h = ui_h();
    ClearBackground((Color){ 26, 14, 19, 255 });
    float cw = w < 640 ? (float)w - 32 : 600;
    Rectangle card = { ((float)w - cw) / 2, (float)h / 2 - 130, cw, 260 };
    panel(card, 250);
    center_text("Algo salio mal", h / 2 - 92, 26, (Color){ 255, 120, 130, 255 });
    {
        char nm[448];
        snprintf(nm, sizeof(nm), "%s", GetFileName(app->current_song));
        text_marquee(nm, (int)(card.x + 24), h / 2 - 50, 17, TEXT_SUB, cw - 48);
    }
    {
        /* mensaje con ajuste de linea simple por palabras (2 lineas max) */
        char msg[512];
        snprintf(msg, sizeof(msg), "%s", app->analyze_err);
        int fs = 16;
        int maxw = (int)cw - 48;
        char line1[512] = { 0 }, line2[512] = { 0 };
        char *p = msg, *cut = NULL;
        while (*p) {
            char keep = *p;
            *p = 0;
            bool fits = text_measure(msg, fs) <= maxw;
            *p = keep;
            if (!fits) { cut = p; break; }
            p++;
        }
        if (cut) {
            /* retroceder al ultimo espacio antes del corte */
            char *sp = cut;
            while (sp > msg && *sp != ' ') sp--;
            if (sp > msg) {
                snprintf(line1, sizeof(line1), "%.*s", (int)(sp - msg), msg);
                snprintf(line2, sizeof(line2), "%.*s", (int)sizeof(line2) - 1, sp + 1);
            } else {
                snprintf(line1, sizeof(line1), "%.*s...", (int)(cut - msg), msg);
            }
        } else {
            snprintf(line1, sizeof(line1), "%s", msg);
        }
        int tw = text_measure(line1, fs);
        text_draw(line1, w / 2 - tw / 2, h / 2 - 16, fs, TEXT_MAIN);
        if (line2[0]) {
            tw = text_measure(line2, fs);
            text_draw(line2, w / 2 - tw / 2, h / 2 + 10, fs, TEXT_MAIN);
        }
    }
    center_text("Toca para volver", h / 2 + 60, 16, TEXT_SUB);
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || ui_back_pressed() ||
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        sfx_play(SFX_BACK, 0.8f);
        load_music_dir(app);
        app->screen = SCR_BROWSER;
    }
}

/* ------------------------------ main frame ------------------------------ */

void app_frame(App *app)
{
    bool blit = ui_virt_begin();

    static const char *names[] = {
        [SCR_TITLE] = "titulo",   [SCR_BROWSER] = "browser",
        [SCR_SONGINFO] = "cancion", [SCR_OPTIONS] = "opciones",
        [SCR_ANALYZE] = "analisis",
        [SCR_RESULTS] = "resultados", [SCR_ERROR] = "error",
        [SCR_GAME] = "juego",     [SCR_QUIT] = "salir",
    };
    static int last_screen = -1;
    static float fade = 1.0f;
    if ((int)app->screen != last_screen) {
        last_screen = (int)app->screen;
        fade = 1.0f;
        ui_keyboard_set(false);
        diag_step("pantalla=%s", names[last_screen] ? names[last_screen] : "?");
    }
    fade -= GetFrameTime() * 3.2f;
    if (fade < 0) fade = 0;

    menu_music_update(app);

    switch (app->screen) {
    case SCR_TITLE:    draw_title(app); break;
    case SCR_BROWSER:  draw_browser(app); break;
    case SCR_SONGINFO: draw_songinfo(app); break;
    case SCR_OPTIONS:  draw_options(app); break;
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

    /* transicion: fundido de entrada en cada pantalla */
    if (fade > 0 && app->screen != SCR_GAME) {
        Color c = { 8, 7, 13, (unsigned char)(255 * ease_out(fade)) };
        DrawRectangle(0, 0, ui_w(), ui_h(), c);
    }

    ui_virt_end(blit);
}
