/* game.c - gameplay */
#include "game.h"
#include <raylib.h>
#include "compat.h"
#include "text.h"
#include "sfx.h"
#include "imgload.h"
#include "platform_input.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PERFECT_WIN 0.042f
#define GREAT_WIN   0.085f
#define GOOD_WIN    0.125f
#define MISS_AFTER  0.150f
#define LEAD_IN     2.0f

#define MAX_LANES     5
#define MAX_PARTICLES 512
#define MAX_RINGS     32

static const float JUDG_WEIGHT[4] = { 1.0f, 0.66f, 0.33f, 0.0f };
static const char *JUDG_NAME[4]   = { "PERFECT", "GREAT", "GOOD", "MISS" };
static const Color JUDG_COLOR[4]  = {
    { 120, 255, 210, 255 },
    { 110, 185, 255, 255 },
    { 255, 205, 110, 255 },
    { 255,  95, 110, 255 }
};
static const Color GOLD_FX = { 255, 215, 100, 255 };
static const Color LANE_COLOR[MAX_LANES] = {
    { 150, 110, 255, 255 },
    {  80, 200, 255, 255 },
    { 255, 220, 130, 255 },
    { 255, 110, 190, 255 },
    { 130, 235, 160, 255 }
};
/* mapas de teclas por modo (indice = cfg->key_mode): 3K, 4K, 5K */
static const int KEYMAP_PRIMARY[3][MAX_LANES] = {
    { KEY_D, KEY_F, KEY_J, -1, -1 },
    { KEY_D, KEY_F, KEY_J, KEY_K, -1 },
    { KEY_D, KEY_F, KEY_SPACE, KEY_J, KEY_K },
};
static const int KEYMAP_ALT[3][MAX_LANES] = {
    { KEY_LEFT, KEY_DOWN, KEY_RIGHT, -1, -1 },
    { KEY_LEFT, KEY_DOWN, KEY_UP, KEY_RIGHT, -1 },
    { KEY_LEFT, KEY_DOWN, -1, KEY_UP, KEY_RIGHT },
};

static const char *lane_key_label(int key)
{
    static char buf[2][8];
    static int  rot = 0;
    char *b = buf[rot++ % 2];
    if (key == KEY_SPACE) { snprintf(b, 8, "ESP"); return b; }
    if (key > 0 && key < 128) { b[0] = (char)key; b[1] = 0; return b; }
    return "?";
}

typedef struct {
    Vector2 pos, vel;
    float   life, max_life, size;
    Color   color;
} Particle;

typedef struct {
    float time;   /* remaining seconds */
    int   lane;
} Ring;

static void draw_game(GameState *g, float dt);
static void draw_pause_overlay(GameState *g);

struct GameState {
    Chart    *chart;
    SongData *song;
    Config    cfg;
    Player    player;

    Texture2D cover;      /* portada de la cancion como fondo (id 0 si no hay) */
    int8_t   *note_judged;
    int8_t   *hold_state;   /* 0 nada, 1 sosteniendo, 2 completada, 3 rota */
    int       next_note;

    double    start_wall;
    bool      audio_started;
    double    song_time;
    float     travel_time;

    int       score;
    double    acc_weight;
    int       judged;
    int       combo, max_combo;
    int       counts[4];

    int       lanes;

    float     lane_flash[MAX_LANES];
    float     key_hold[MAX_LANES];
    bool      touch_lane[MAX_LANES];  /* carriles tocados en el frame anterior */
    float     judge_timer;
    Judgment  last_judg;
    float     combo_pop;

    Particle  particles[MAX_PARTICLES];
    int       particle_count;
    Ring      rings[MAX_RINGS];
    int       ring_count;

    float     err_hist[24];     /* delta de golpe en s (+ = tarde) */
    int8_t    err_judg[24];
    int       err_head, err_count;

    bool      paused;
    int       pause_sel;
    int       pause_clicked;
    double    pause_wall;
    float     end_fade;
};

static float pulse_at(const GameState *g, double t)
{
    const Chart *c = g->chart;
    if (!c->pulse || c->pulse_count == 0 || c->pulse_rate <= 0) return 0.0f;
    int idx = (int)(t * c->pulse_rate);
    if (idx < 0) idx = 0;
    if (idx >= c->pulse_count) idx = c->pulse_count - 1;
    return c->pulse[idx];
}

/* ------------------------------ layout ------------------------------ */

static Rectangle highway_rect(void)
{
    float w = (float)ui_w();
    float h = (float)ui_h();
    /* pantalla vertical (Android): carretera centrada al estilo osu!mania
     * movil; el HUD pasa al borde superior */
    if (h > w) {
        float road_w = w * 0.86f;
        return (Rectangle){ (w - road_w) / 2.0f, 0.0f, road_w, h };
    }
    /* estilo osu!mania: carretera estrecha acoplada a la izquierda; la derecha
     * queda para el panel de efectos */
    float road_w = w < 700.0f ? w * 0.92f : 400.0f;
    if (w >= 700.0f && road_w > w * 0.42f) road_w = w * 0.42f;
    return (Rectangle){ 28.0f, 0.0f, road_w, h };
}

static Rectangle side_rect(void)
{
    Rectangle hw = highway_rect();
    float w = (float)ui_w();
    float h = (float)ui_h();
    return (Rectangle){ hw.x + hw.width + 26.0f, 40.0f, w - hw.x - hw.width - 54.0f,
                        h - 80.0f };
}

static float lane_width(int lanes) { return highway_rect().width / (float)lanes; }

static float receptor_y(void)
{
    /* pantalla vertical (Android): receptores al 78% de la altura; el hueco
     * inferior queda para los pulgares, que antes tapaban la linea de acierto
     * pegada al borde */
    if ((float)ui_h() > (float)ui_w()) return (float)ui_h() * 0.78f;
    return (float)ui_h() - 96.0f;
}

static float lane_center_x(int lane, int lanes)
{
    Rectangle r = highway_rect();
    return r.x + lane_width(lanes) * (lane + 0.5f);
}

static float note_y_for_time(const GameState *g, double note_time)
{
    Rectangle r = highway_rect();
    double dt = note_time - g->song_time;
    return receptor_y() - (float)(dt / g->travel_time) * (receptor_y() - r.y);
}

/* ------------------------------ fx ------------------------------ */

static void spawn_hit_fx(GameState *g, int lane, Color color)
{
    float x = lane_center_x(lane, g->lanes), y = receptor_y();
    for (int i = 0; i < 14 && g->particle_count < MAX_PARTICLES; i++) {
        Particle *p = &g->particles[g->particle_count++];
        float ang = ((float)(rand() % 360)) * DEG2RAD;
        float spd = 130.0f + (float)(rand() % 260);
        p->pos = (Vector2){ x, y };
        p->vel = (Vector2){ cosf(ang) * spd, sinf(ang) * spd - 150.0f };
        p->max_life = p->life = 0.4f + (float)(rand() % 30) / 100.0f;
        p->size = 3.0f + (float)(rand() % 4);
        p->color = color;
    }
    if (g->ring_count < MAX_RINGS)
        g->rings[g->ring_count++] = (Ring){ 0.35f, lane };
}

static void update_fx(GameState *g, float dt)
{
    for (int i = g->particle_count - 1; i >= 0; i--) {
        Particle *p = &g->particles[i];
        p->life -= dt;
        if (p->life <= 0) {
            g->particles[i] = g->particles[--g->particle_count];
            continue;
        }
        p->pos.x += p->vel.x * dt;
        p->pos.y += p->vel.y * dt;
        p->vel.y += 500.0f * dt;
        p->vel.x *= (1.0f - 1.5f * dt);
    }
    for (int i = g->ring_count - 1; i >= 0; i--) {
        g->rings[i].time -= dt;
        if (g->rings[i].time <= 0)
            g->rings[i] = g->rings[--g->ring_count];
    }
    for (int l = 0; l < g->lanes; l++)
        if (g->lane_flash[l] > 0) g->lane_flash[l] -= dt * 3.0f;
    if (g->judge_timer > 0) g->judge_timer -= dt;
    if (g->combo_pop > 0) g->combo_pop -= dt * 3.0f;
}

/* ------------------------------ judging ------------------------------ */

static void apply_judgment_d(GameState *g, int note_idx, Judgment j, float delta)
{
    g->note_judged[note_idx] = (int8_t)(j + 1);
    if (j != JUDG_MISS) {
        g->err_hist[g->err_head] = delta;
        g->err_judg[g->err_head] = (int8_t)j;
        g->err_head = (g->err_head + 1) % 24;
        if (g->err_count < 24) g->err_count++;
    }
    g->counts[j]++;
    g->judged++;
    g->acc_weight += JUDG_WEIGHT[j];
    g->score += (int)(1000000.0 * JUDG_WEIGHT[j] / (double)g->chart->count);
    if (j == JUDG_MISS) {
        g->combo = 0;
    } else {
        g->combo++;
        if (g->combo > g->max_combo) g->max_combo = g->combo;
        g->combo_pop = 1.0f;
        spawn_hit_fx(g, g->chart->notes[note_idx].lane, JUDG_COLOR[j]);
        if (g->combo % 50 == 0) {
            g->combo_pop = 1.8f;
            for (int k = 0; k < 3; k++)
                spawn_hit_fx(g, g->chart->notes[note_idx].lane, GOLD_FX);
        }
    }
    g->last_judg = j;
    g->judge_timer = 0.8f;
    /* sin sonido al pulsar: el feedback es visual (flash, particulas, juicio) */
    if (j != JUDG_MISS)
        g->lane_flash[g->chart->notes[note_idx].lane] = 1.0f;
}

static void apply_judgment(GameState *g, int note_idx, Judgment j)
{
    apply_judgment_d(g, note_idx, j, 0.0f);
}

static bool try_hit(GameState *g, int lane)
{
    double t = g->song_time;
    int best = -1;
    double best_abs = 1e9;
    for (int i = g->next_note; i < g->chart->count; i++) {
        const ChartNote *n = &g->chart->notes[i];
        if (n->time - t > GOOD_WIN) break;
        if (g->note_judged[i] || n->lane != lane) continue;
        double d = fabs(n->time - t);
        if (d < best_abs) { best_abs = d; best = i; }
    }
    if (best < 0) return false;
    Judgment j = best_abs <= PERFECT_WIN ? JUDG_PERFECT
               : best_abs <= GREAT_WIN   ? JUDG_GREAT
               :                           JUDG_GOOD;
    apply_judgment_d(g, best, j, (float)(t - g->chart->notes[best].time));
    if (g->chart->notes[best].duration > 0.0f)
        g->hold_state[best] = 1;   /* cabeza golpeada: empieza la sostenida */
    return true;
}

/* sostenidas: goteo de puntos mientras se mantiene, bonus al completar la
 * cola y rotura (sin penalizacion extra) si se suelta antes de tiempo */
static void update_holds(GameState *g, float dt)
{
    double t = g->song_time;
    for (int i = 0; i < g->chart->count; i++) {
        const ChartNote *n = &g->chart->notes[i];
        if (n->duration <= 0.0f || g->hold_state[i] != 1) continue;
        double tail = n->time + n->duration;
        bool key_down = g->key_hold[n->lane % g->lanes] > 0.0f;
        if (t >= tail - 0.05) {
            if (key_down) {
                g->hold_state[i] = 2;
                g->score += (int)(1000000.0 * 0.25 / (double)g->chart->count);
                spawn_hit_fx(g, n->lane % g->lanes, GOLD_FX);
                g->lane_flash[n->lane % g->lanes] = 1.0f;
            } else if (t > tail + 0.10) {
                g->hold_state[i] = 3;
            }
        } else if (!key_down && t > n->time + 0.12) {
            g->hold_state[i] = 3;
        } else if (key_down) {
            g->score += (int)(1000000.0 * 0.20 * dt / (double)g->chart->count);
        }
    }
}

static void check_misses(GameState *g)
{
    double t = g->song_time;
    while (g->next_note < g->chart->count) {
        int i = g->next_note;
        const ChartNote *n = &g->chart->notes[i];
        if (n->time > t - MISS_AFTER) break;
        if (!g->note_judged[i])
            apply_judgment(g, i, JUDG_MISS);
        g->next_note++;
    }
}

/* ------------------------------ lifecycle ------------------------------ */

GameState *game_create(Chart *chart, SongData *song, const Config *cfg,
                       const char *cover_path)
{
    GameState *g = calloc(1, sizeof(GameState));
    g->chart = chart;
    g->song = song;
    g->cfg = *cfg;
    g->lanes = key_mode_lanes(cfg->key_mode);
    g->note_judged = calloc((size_t)(chart->count > 0 ? chart->count : 1), 1);
    g->hold_state = calloc((size_t)(chart->count > 0 ? chart->count : 1), 1);
    g->next_note = 0;
    g->travel_time = 1.35f - 0.09f * cfg->scroll_speed;
    g->last_judg = JUDG_NONE;
    g->start_wall = GetTime();
    g->song_time = -LEAD_IN;
    if (cover_path && cover_path[0] && FileExists(cover_path))
        g->cover = texture_load_any(cover_path);
    audio_player_open(&g->player, song);
    audio_player_set_volume(&g->player, cfg->volume);
    return g;
}

void game_free(GameState *g)
{
    if (!g) return;
    audio_player_close(&g->player);
    if (g->cover.id > 0) UnloadTexture(g->cover);
    free(g->note_judged);
    free(g->hold_state);
    free(g);
}

GameResult game_result(const GameState *g)
{
    GameResult r;
    memset(&r, 0, sizeof(r));
    r.score = g->score;
    r.max_combo = g->max_combo;
    r.total_notes = g->chart->count;
    for (int i = 0; i < 4; i++) r.counts[i] = g->counts[i];
    r.accuracy = g->judged > 0 ? (float)(g->acc_weight / g->judged * 100.0) : 0.0f;
    return r;
}

const Config *game_settings(const GameState *g)
{
    return &g->cfg;
}

int game_rank(const GameResult *r)
{
    if (r->total_notes == 0) return 5;
    float a = r->accuracy;
    if (a >= 99.0f) return 0;
    if (a >= 95.0f) return 1;
    if (a >= 90.0f) return 2;
    if (a >= 80.0f) return 3;
    if (a >= 70.0f) return 4;
    return 5;
}

/* ------------------------------ update ------------------------------ */

GameStatus game_update(GameState *g)
{
    float dt = GetFrameTime();

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
        if (g->paused) {
            g->paused = false;
            if (!g->audio_started)
                g->start_wall += GetTime() - g->pause_wall;
            audio_player_resume(&g->player);
        } else {
            g->paused = true;
            g->pause_sel = 0;
            g->pause_wall = GetTime();
            audio_player_pause(&g->player);
        }
    }

    if (g->paused) {
        int n = 3;
        int prev_sel = g->pause_sel;
        g->pause_clicked = 0;
        update_fx(g, dt);
        draw_game(g, dt);
        draw_pause_overlay(g);   /* registra el toque de ESTE frame */
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) g->pause_sel = (g->pause_sel + n - 1) % n;
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) g->pause_sel = (g->pause_sel + 1) % n;
        if (g->pause_sel != prev_sel) sfx_play(SFX_CLICK, 0.6f);
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || g->pause_clicked > 0) {
            int action = g->pause_clicked > 0 ? g->pause_clicked - 1 : g->pause_sel;
            sfx_play(SFX_CONFIRM, 0.8f);
            switch (action) {
            case 0:
                g->paused = false;
                if (!g->audio_started)
                    g->start_wall += GetTime() - g->pause_wall;
                audio_player_resume(&g->player);
                break;
            case 1: return GR_RESTART;
            case 2: return GR_QUIT;
            }
        }
        return GR_RUNNING;
    }

    /* clock */
    if (!g->audio_started) {
        g->song_time = -LEAD_IN + (GetTime() - g->start_wall);
        if (g->song_time >= 0.0) {
            audio_player_play(&g->player, 0.0);
            g->audio_started = true;
        }
    }
    if (g->audio_started) {
        audio_player_update(&g->player);
        double target = audio_player_time(&g->player) + g->cfg.offset_ms / 1000.0;
        /* reloj interpolado: avanza con el frame (acotado: un frame lento
         * de SO/disc no debe mover las notas) y corrige deriva suave hacia
         * la posicion de REPRODUCCION del dispositivo, que es continua */
        double step = dt > 0.05 ? 0.05 : dt;
        g->song_time += step;
        double diff = target - g->song_time;
        if (fabs(diff) > 0.75) g->song_time = target;
        else {
            double corr = diff * 0.10;
            if (corr > 0.02) corr = 0.02;
            if (corr < -0.02) corr = -0.02;
            g->song_time += corr;
        }
    }

    /* input: teclado + toque en pantalla (Android). Cada dedo sobre la
     * carretera activa su carril; entradas simultaneas = acordes */
    int mode = g->cfg.key_mode;
    if (mode < 0 || mode > 2) mode = 1;

    Rectangle hw = highway_rect();
    float lw = lane_width(g->lanes);
    bool lane_touched[MAX_LANES] = { false };
    int tc = GetTouchPointCount();
    for (int i = 0; i < tc && i < MAX_LANES * 2; i++) {
        Vector2 t = ui_touch_virt(i);
        float rel = (t.x - hw.x) / lw;
        if (rel < -0.5f || rel > (float)g->lanes + 0.5f) continue;
        int lane = (int)floorf(rel);
        if (lane < 0) lane = 0;
        if (lane >= g->lanes) lane = g->lanes - 1;
        lane_touched[lane] = true;
    }

    for (int l = 0; l < g->lanes; l++) {
        int k1 = KEYMAP_PRIMARY[mode][l];
        int k2 = KEYMAP_ALT[mode][l];
        bool press = (k1 > 0 && IsKeyPressed(k1)) || (k2 > 0 && IsKeyPressed(k2));
        bool touch_press = lane_touched[l] && !g->touch_lane[l];
        if (press || touch_press) {
            if (!try_hit(g, l)) {
                /* ghost tap: tecla/dedo sin tab cerca cuenta como miss (sin
                 * romper combo, sin score, sin efectos) */
                g->counts[3]++;
                g->last_judg = JUDG_MISS;
                g->judge_timer = 0.8f;
            }
        }
        g->key_hold[l] = ((k1 > 0 && IsKeyDown(k1)) || (k2 > 0 && IsKeyDown(k2)) ||
                          lane_touched[l]) ? 1.0f : 0.0f;
        g->touch_lane[l] = lane_touched[l];
    }
    check_misses(g);
    update_holds(g, dt);
    update_fx(g, dt);

    if (IsKeyPressed(KEY_ONE))   g->cfg.offset_ms -= 5;
    if (IsKeyPressed(KEY_TWO))   g->cfg.offset_ms += 5;
    if (IsKeyPressed(KEY_MINUS)) g->cfg.scroll_speed = g->cfg.scroll_speed > 1 ? g->cfg.scroll_speed - 1 : 1;
    if (IsKeyPressed(KEY_EQUAL)) g->cfg.scroll_speed = g->cfg.scroll_speed < 10 ? g->cfg.scroll_speed + 1 : 10;

    bool done = (g->audio_started && g->player.finished) ||
                (g->chart->count > 0 && g->song_time > g->chart->duration + 1.0);
    if (done) g->end_fade += dt;

    draw_game(g, dt);

    return done && g->end_fade > 1.2f ? GR_FINISHED : GR_RUNNING;
}

/* ------------------------------ rendering ------------------------------ */

static void draw_cover_bg(const GameState *g, float pulse)
{
    if (g->cover.id <= 0) return;
    int w = ui_w(), h = ui_h();
    float tw = (float)g->cover.width, th = (float)g->cover.height;
    if (tw < 1 || th < 1) return;
    float scale = fmaxf(w / tw, h / th) * (1.0f + pulse * 0.035f);
    float dw = tw * scale, dh = th * scale;
    Rectangle src = { 0, 0, tw, th };
    Rectangle dst = { (w - dw) / 2.0f, (h - dh) / 2.0f, dw, dh };
    /* la textura llega ya atenuada por tinte; el overlay solo afina segun
     * el dim del usuario (antes lo dejaba invisible: alpha ~203 por defecto) */
    Color tint = { 160, 160, 185, 255 };
    DrawTexturePro(g->cover, src, dst, (Vector2){ 0, 0 }, 0.0f, tint);
    unsigned char dim = (unsigned char)(g->cfg.dim * 0.5f * 255.0f);
    DrawRectangle(0, 0, w, h, (Color){ 14, 13, 22, dim });
}

static void draw_background(const GameState *g)
{
    ClearBackground((Color){ 16, 15, 24, 255 });
    float pulse = pulse_at(g, g->song_time);
    draw_cover_bg(g, pulse);
    float w = (float)ui_w(), h = (float)ui_h();
    float rad = 240.0f + pulse * 180.0f;
    Color glow = { 90, 60, 160, (unsigned char)(36 + pulse * 50) };
    DRAW_CIRCLE_GRADIENT(w / 2, h / 2, rad, glow, ((Color){ 16, 15, 24, 0 }));

    for (int l = 0; l < g->lanes; l++) {
        Rectangle r = highway_rect();
        float x = lane_center_x(l, g->lanes);
        Color c = LANE_COLOR[l];
        c.a = 8;
        DrawRectangle(x - lane_width(g->lanes) / 2, r.y, lane_width(g->lanes), r.height, c);
    }
}

static void draw_highway(int lanes)
{
    Rectangle r = highway_rect();
    float ry = receptor_y();
    DrawRectangleRec(r, (Color){ 10, 9, 16, 150 });
    for (int l = 1; l < lanes; l++)
        DrawLineEx((Vector2){ r.x + lane_width(lanes) * l, r.y },
                   (Vector2){ r.x + lane_width(lanes) * l, r.y + r.height }, 1.0f,
                   (Color){ 130, 120, 200, 35 });
    DrawLineEx((Vector2){ r.x, ry }, (Vector2){ r.x + r.width, ry }, 2.0f,
               (Color){ 150, 110, 255, 90 });
}

static void draw_receptors(const GameState *g)
{
    int mode = g->cfg.key_mode;
    if (mode < 0 || mode > 2) mode = 1;
    float lw = lane_width(g->lanes);
    float beat = pulse_at(g, g->song_time);
    for (int l = 0; l < g->lanes; l++) {
        float x = lane_center_x(l, g->lanes), y = receptor_y();
        float half = lw / 2.0f - 7.0f;
        Rectangle rec = { x - half, y - 21 - beat * 2.0f, half * 2, 42 + beat * 4.0f };
        bool held = g->key_hold[l] > 0.0f;
        bool flash = g->lane_flash[l] > 0.0f;
        Color base = LANE_COLOR[l];
        Color fill = base;
        fill.a = held || flash ? 150 : 38;
        DrawRectangleRounded(rec, 0.6f, 8, fill);
        if (held || flash)
            DrawRectangleRoundedLinesEx(rec, 0.6f, 8, 2.5f, base);
        const char *label = lane_key_label(KEYMAP_PRIMARY[mode][l]);
        int fs = 18;
        int tw = text_measure(label, fs);
        Color tc = base;
        tc.a = held || flash ? 230 : 120;
        text_draw(label, (int)(x - tw / 2), (int)(y - fs / 2), fs, tc);

        for (int i = 0; i < g->ring_count; i++) {
            if (g->rings[i].lane != l) continue;
            float t = 1.0f - g->rings[i].time / 0.35f;
            float rad = 24.0f + t * 46.0f;
            Color c = JUDG_COLOR[0];
            c.a = (unsigned char)(160 * (1.0f - t));
            DrawCircleLines((int)x, (int)y, rad, c);
        }
    }
}

/* cuerpo de la sostenida activa: de la cola (arriba) hasta la cabeza o el
 * receptor si se esta sosteniendo; visible aunque next_note ya la paso */
static void draw_hold_body(const GameState *g, const ChartNote *n)
{
    int lane = n->lane % g->lanes;
    float lw = lane_width(g->lanes);
    float half = lw / 2.0f - 9.0f;
    float x = lane_center_x(lane, g->lanes);
    Color c = LANE_COLOR[lane];
    float ytail = note_y_for_time(g, n->time + n->duration);
    float ybot = receptor_y();
    if (ytail < ybot - 4.0f) {
        Color body = c;
        body.a = 200;
        Rectangle body_r = { x - half + 7, ytail, (half - 7) * 2, ybot - ytail };
        DrawRectangleRec(body_r, body);
        Color edge = c;
        edge.a = 255;
        DrawRectangleRec((Rectangle){ body_r.x - 2, ytail, body_r.width + 4, 6 },
                         edge);
    }
}

/* cabeza de sostenida en curso: fija en el receptor y aclarada hacia blanco
 * (mas brillante, sin parpadeo) mientras se mantiene la tecla */
static void draw_hold_head_bright(const GameState *g, int lane)
{
    float lw = lane_width(g->lanes);
    float half = lw / 2.0f - 9.0f;
    float x = lane_center_x(lane % g->lanes, g->lanes);
    float y = receptor_y();
    Color c = LANE_COLOR[lane % g->lanes];
    Rectangle rec = { x - half, y - 12, half * 2, 24 };
    DrawRectangleRounded(rec, 0.75f, 8, c);
    Color top = c;
    top.r = (unsigned char)(255 - (255 - top.r) * 0.25f);
    top.g = (unsigned char)(255 - (255 - top.g) * 0.25f);
    top.b = (unsigned char)(255 - (255 - top.b) * 0.25f);
    top.a = 255;
    Rectangle hi = { rec.x + 4, rec.y + 3, rec.width - 8, 6 };
    DrawRectangleRounded(hi, 0.9f, 4, top);
}

static void draw_notes(const GameState *g)
{
    Rectangle r = highway_rect();
    float lw = lane_width(g->lanes);
    /* sostenidas en curso antes de next_note: el cuerpo sigue visible */
    for (int i = 0; i < g->next_note; i++) {
        if (g->hold_state[i] == 1 && g->chart->notes[i].duration > 0.0f) {
            draw_hold_body(g, &g->chart->notes[i]);
            draw_hold_head_bright(g, g->chart->notes[i].lane);
        }
    }
    for (int i = g->next_note; i < g->chart->count; i++) {
        const ChartNote *n = &g->chart->notes[i];
        if (n->time - g->song_time > g->travel_time + 0.2) break;
        int st = n->duration > 0.0f ? g->hold_state[i] : 0;
        if (g->note_judged[i] && st != 1) continue;
        float y = note_y_for_time(g, n->time);
        if (y < r.y - 30 && st != 1) continue;
        int lane = n->lane % g->lanes;
        float x = lane_center_x(lane, g->lanes);
        float half = lw / 2.0f - 9.0f;
        Color c = LANE_COLOR[lane];

        /* cuerpo de la sostenida pendiente, por encima de la cabeza */
        if (n->duration > 0.0f && st == 0) {
            float ytail = note_y_for_time(g, n->time + n->duration);
            float ybot = y - 12.0f;
            if (ytail < ybot - 4.0f) {
                Color body = c;
                body.a = 95;
                Rectangle body_r = { x - half + 7, ytail, (half - 7) * 2, ybot - ytail };
                DrawRectangleRec(body_r, body);
                Color edge = c;
                edge.a = 130;
                DrawRectangleRec((Rectangle){ body_r.x - 2, ytail, body_r.width + 4, 6 },
                                 edge);
            }
        }

        /* sostenida en curso: cuerpo brillante + cabeza anclada al receptor */
        if (st == 1) {
            draw_hold_body(g, n);
            draw_hold_head_bright(g, lane);
            continue;
        }

        if (g->note_judged[i]) continue;
        Rectangle rec = { x - half, y - 12, half * 2, 24 };
        DrawRectangleRounded(rec, 0.75f, 8, c);
        Rectangle hi = { rec.x + 4, rec.y + 3, rec.width - 8, 6 };
        Color top = c;
        top.r = (unsigned char)(255 - (255 - top.r) * 0.4f);
        top.g = (unsigned char)(255 - (255 - top.g) * 0.4f);
        top.b = (unsigned char)(255 - (255 - top.b) * 0.4f);
        top.a = 190;
        DrawRectangleRounded(hi, 0.9f, 4, top);
    }
}

static void draw_fx(const GameState *g)
{
    for (int i = 0; i < g->particle_count; i++) {
        const Particle *p = &g->particles[i];
        float a = p->life / p->max_life;
        Color c = p->color;
        c.a = (unsigned char)(220 * a);
        DrawCircleV(p->pos, p->size * a + 1.0f, c);
    }
}

static void draw_hud(const GameState *g)
{
    int w = ui_w(), h = ui_h();

    /* progress bar */
    float prog = 0.0f;
    if (g->chart->duration > 0)
        prog = (float)(g->song_time / g->chart->duration);
    if (prog < 0) prog = 0;
    if (prog > 1) prog = 1;
    DrawRectangle(0, 0, w, 6, (Color){ 255, 255, 255, 18 });
    DrawRectangle(0, 0, (int)(w * prog), 6, (Color){ 150, 110, 255, 220 });

    char buf[64];

    /* info de partida: sobre el inicio de la carretera */
    Rectangle hw = highway_rect();
    snprintf(buf, sizeof(buf), "%s  -  %s  -  vel %d  -  offset %+d ms",
             difficulty_name(g->cfg.difficulty), key_mode_keys(g->cfg.key_mode),
             g->cfg.scroll_speed, g->cfg.offset_ms);
    text_draw(buf, (int)hw.x, 18, 15, (Color){ 190, 185, 215, 150 });

    Rectangle side = side_rect();
    bool panel_ok = side.width >= 190.0f;
    float cx = panel_ok ? side.x + side.width / 2.0f : (float)w / 2.0f;

    /* panel de efectos a la derecha (estilo osu!mania) */
    if (panel_ok) {
        DrawRectangleRec(side, (Color){ 12, 11, 20, 120 });
        DrawLineEx((Vector2){ side.x, side.y },
                   (Vector2){ side.x, side.y + side.height }, 2.0f,
                   (Color){ 150, 110, 255, 60 });

        /* puntuacion + precision */
        snprintf(buf, sizeof(buf), "%07d", g->score);
        text_draw(buf, (int)(cx - text_measure(buf, 36) / 2), (int)side.y + 16, 36, RAYWHITE);
        float acc = g->judged > 0 ? (float)(g->acc_weight / g->judged * 100.0) : 100.0f;
        snprintf(buf, sizeof(buf), "%.2f%%", acc);
        text_draw(buf, (int)(cx - text_measure(buf, 20) / 2), (int)side.y + 62, 20,
                  (Color){ 200, 200, 220, 210 });

        /* combo: centro del panel, con pop */
        if (g->combo > 2) {
            float pop = 1.0f + 0.25f * g->combo_pop;
            snprintf(buf, sizeof(buf), "%d", g->combo);
            int fs = (int)(52 * pop);
            text_draw(buf, (int)(cx - text_measure(buf, fs) / 2),
                      (int)side.y + (int)side.height / 2 - fs, fs,
                      (Color){ 255, 255, 255, 215 });
            const char *cl = "COMBO";
            text_draw(cl, (int)(cx - text_measure(cl, 16) / 2),
                      (int)side.y + (int)side.height / 2 + 8, 16,
                      (Color){ 200, 200, 230, 150 });
        }
    } else {
        /* pantalla estrecha: puntuacion arriba a la derecha como antes */
        snprintf(buf, sizeof(buf), "%07d", g->score);
        text_draw(buf, w - 20 - text_measure(buf, 30), 22, 30, RAYWHITE);
    }

    /* juicio: cerca de los receptores, centrado en la carretera */
    if (g->judge_timer > 0 && g->last_judg != JUDG_NONE) {
        float a = g->judge_timer / 0.8f;
        Color c = JUDG_COLOR[g->last_judg];
        c.a = (unsigned char)(255 * a);
        int fs = 30;
        int tw = text_measure(JUDG_NAME[g->last_judg], fs);
        text_draw(JUDG_NAME[g->last_judg], (int)(hw.x + hw.width / 2) - tw / 2,
                  (int)receptor_y() - 150, fs, c);
    }

    /* countdown centrado en la carretera */
    if (!g->audio_started) {
        double rem = LEAD_IN + g->song_time;
        int n = (int)rem + 1;
        if (n > 0 && n <= 3) {
            char nb[8];
            snprintf(nb, sizeof(nb), "%d", n);
            int fs = 80;
            int tw = text_measure(nb, fs);
            text_draw(nb, (int)(hw.x + hw.width / 2) - tw / 2, h / 2 - 60, fs, RAYWHITE);
        }
    }
}

static void draw_error_bar(const GameState *g)
{
    if (g->err_count == 0) return;
    Rectangle side = side_rect();
    float cy, cx, half;
    if (side.width >= 190.0f) {
        cx = side.x + side.width / 2.0f;
        cy = side.y + side.height - 26.0f;
        half = side.width / 2.0f - 30.0f;
    } else {
        cx = (float)ui_w() / 2.0f;
        cy = (float)ui_h() - 16.0f;
        half = 160.0f;
    }
    Color line = { 255, 255, 255, 40 };
    DrawLineEx((Vector2){ cx - half, cy }, (Vector2){ cx + half, cy }, 2.0f, line);
    DrawLineEx((Vector2){ cx, cy - 7 }, (Vector2){ cx, cy + 7 }, 2.0f,
               (Color){ 150, 110, 255, 130 });
    for (int i = 0; i < g->err_count; i++) {
        int idx = (g->err_head - 1 - i + 24 * 2) % 24;
        float d = g->err_hist[idx];
        if (d > GOOD_WIN) d = GOOD_WIN;
        if (d < -GOOD_WIN) d = -GOOD_WIN;
        Color c = JUDG_COLOR[g->err_judg[idx]];
        c.a = (unsigned char)(220 * (1.0f - (float)i / 24.0f));
        float x = cx + (d / GOOD_WIN) * half;
        DrawRectangle((int)x - 1, (int)cy - 6, 3, 12, c);
    }
}

static void draw_game(GameState *g, float dt)
{
    (void)dt;
    draw_background(g);
    if (g->cfg.dim > 0.0f) {
        Color d = { 5, 4, 10, (unsigned char)(200.0f * g->cfg.dim) };
        DrawRectangle(0, 0, ui_w(), ui_h(), d);
    }
    draw_highway(g->lanes);
    draw_notes(g);
    draw_receptors(g);
    draw_fx(g);
    draw_hud(g);
    draw_error_bar(g);
}

static void draw_pause_overlay(GameState *g)
{
    int w = ui_w(), h = ui_h();
    DrawRectangle(0, 0, w, h, (Color){ 8, 8, 14, 190 });
    const char *title = "PAUSA";
    int fs = 42;
    text_draw(title, w / 2 - text_measure(title, fs) / 2, h / 2 - 140, fs, RAYWHITE);

    const char *items[3] = { "Continuar", "Reiniciar", "Salir al menu" };
    int prev_sel = g->pause_sel;
    for (int i = 0; i < 3; i++) {
        Rectangle br = { (float)w / 2 - 170, (float)h / 2 - 66 + i * 64, 340, 50 };
        Vector2 m = ui_mouse_virt();
        bool hov = CheckCollisionPointRec(m, br);
        if (hov && i != g->pause_sel) g->pause_sel = i;
        if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            g->pause_clicked = i + 1;
        }
        Color fill = i == g->pause_sel ? (Color){ 150, 110, 255, 70 } : (Color){ 255, 255, 255, 12 };
        DrawRectangleRounded(br, 0.35f, 10, fill);
        DrawRectangleRoundedLinesEx(br, 0.35f, 10, i == g->pause_sel ? 2.0f : 1.2f,
                                    i == g->pause_sel ? (Color){ 150, 110, 255, 255 }
                                                      : (Color){ 150, 110, 255, 70 });
        int ifs = 24;
        int tw = text_measure(items[i], ifs);
        text_draw(items[i], w / 2 - tw / 2, (int)(br.y + br.height / 2) - ifs / 2, ifs,
                  i == g->pause_sel ? RAYWHITE : (Color){ 190, 190, 210, 160 });
    }
    if (g->pause_sel != prev_sel) sfx_play(SFX_CLICK, 0.5f);
    const char *hint = "ESC continuar  |  +/- velocidad  |  1/2 offset  |  click o ENTER";
    int hw = text_measure(hint, 15);
    text_draw(hint, w / 2 - hw / 2, h - 60, 15, (Color){ 170, 170, 200, 140 });
}
