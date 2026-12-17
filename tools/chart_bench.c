/* chart_bench.c - benchmark del generador de charts sobre un set fijo
 *
 * Set: 4 pistas sinteticas con onsets de ground truth conocidos (click 120,
 * 16ths a 90 BPM, bateria 128 BPM, melodia en tresillos) + music/demo.wav
 * real. Metricas por dificultad: F1 contra ground truth (ventana 50 ms),
 * densidad notas/s, intervalo minimo, simultaneas y % en rejilla.
 *
 * Uso:  ./build/chart_bench [ruta_demo]   (make bench)
 */
#include "../src/analysis.h"
#include "../src/audio.h"
#include "../src/util.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 44100

/* --------------------------- generacion de audio --------------------------- */

static unsigned rng_state = 12345;
static float frand(void)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return ((rng_state >> 8) & 0xFFFFFF) / 8388608.0f - 1.0f;
}

/* golpe percusivo: click + ruido con decaimiento exponencial */
static void add_hit(float *buf, long n, double t, float amp, double decay,
                    bool low)
{
    long i0 = (long)(t * SR);
    if (i0 >= n) return;
    for (int k = 0; k < (int)(SR * 0.08) && i0 + k < n; k++) {
        double dt = (double)k / SR;
        float env = amp * (float)exp(-dt / decay);
        float v = low
                ? (float)sin(2.0 * M_PI * (55.0 + 40.0 * exp(-dt * 30.0)) * dt)
                : frand() * 0.8f + 0.2f * (float)sin(2.0 * M_PI * 800.0 * dt);
        buf[i0 + k] += env * v;
    }
}

typedef struct {
    float    *mono;
    long      frames;
    double   *truth;      /* onsets de ground truth */
    int       truth_n;
    float     bpm_true;
} Track;

static void track_new(Track *tr, double seconds)
{
    tr->frames = (long)(seconds * SR);
    tr->mono = calloc((size_t)tr->frames, sizeof(float));
    tr->truth = malloc(sizeof(double) * (size_t)(seconds * 40 + 64));
    tr->truth_n = 0;
}

static void push_truth(Track *tr, double t) { tr->truth[tr->truth_n++] = t; }

/* T1: click 120 BPM, golpes alternando grave/agudo */
static void track_click120(Track *tr)
{
    track_new(tr, 30.0);
    tr->bpm_true = 120.0f;
    double beat = 0.5;
    for (double t = 0.25; t < 29.0; t += beat)
        push_truth(tr, t);
    for (int i = 0; i < tr->truth_n; i++)
        add_hit(tr->mono, tr->frames, tr->truth[i], 0.9f, 0.012, i % 2 == 0);
}

/* T2: click 90 BPM + hi-hats en todas las semicorcheas */
static void track_sixteenths(Track *tr)
{
    track_new(tr, 30.0);
    tr->bpm_true = 90.0f;
    double beat = 60.0 / 90.0;
    double s16 = beat / 4.0;
    for (double t = 0.5; t < 29.0; t += s16) {
        bool main = fmod((t - 0.5) / beat, 1.0) < 1e-6;
        push_truth(tr, t);
        add_hit(tr->mono, tr->frames, t, main ? 0.9f : 0.45f, main ? 0.012 : 0.008, false);
    }
}

/* T3: bateria 128 BPM: bombo 1y3, caja 2y4, hats en corcheas */
static void track_drums128(Track *tr)
{
    track_new(tr, 30.0);
    tr->bpm_true = 128.0f;
    double beat = 60.0 / 128.0;
    double t0 = 0.4;
    for (int b = 0; b < 60; b++) {
        double t = t0 + b * beat;
        double ph = fmod((double)b, 4.0);
        if (ph == 0 || ph == 2) { push_truth(tr, t); add_hit(tr->mono, tr->frames, t, 0.95f, 0.015, true); }
        if (ph == 1 || ph == 3) { push_truth(tr, t); add_hit(tr->mono, tr->frames, t, 0.85f, 0.010, false); }
        push_truth(tr, t + beat / 2.0);
        add_hit(tr->mono, tr->frames, t + beat / 2.0, 0.4f, 0.006, false);
    }
}

/* T4: melodia en corcheas con tresillos cada 2 compases (rejilla 1/8+3let) */
static void track_triplets(Track *tr)
{
    track_new(tr, 24.0);
    tr->bpm_true = 100.0f;
    double beat = 60.0 / 100.0;
    double t = 0.5;
    for (int g = 0; g < 28; g++) {
        if (g % 4 == 3) {          /* compas de tresillos: 6 golpes */
            for (int k = 0; k < 6; k++) {
                push_truth(tr, t);
                add_hit(tr->mono, tr->frames, t, 0.8f, 0.010, k % 2);
                t += beat / 3.0;
            }
        } else {                   /* corcheas: 4 golpes */
            for (int k = 0; k < 4; k++) {
                push_truth(tr, t);
                add_hit(tr->mono, tr->frames, t, 0.8f, 0.010, k % 2);
                t += beat / 2.0;
            }
        }
    }
}

/* ------------------------------ metricas ------------------------------ */

typedef struct {
    double precision, recall, f1;
    double densidad;      /* notas/s */
    double gap_min_ms;    /* intervalo minimo entre golpes */
    int    simultaneas;   /* pares a < 30 ms */
    double en_rejilla;    /* % de notas a < 25 ms de un multiplo del beat/4 */
    int    notas;
    double cambia_carril; /* % de pasos consecutivos que cambian de carril */
    int    max_jack;      /* repeticiones consecutivas en el mismo carril */
    int    stream_max;    /* racha mas larga con hueco < 150 ms */
} Metricas;

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void medir_carriles(const Chart *c, Metricas *m);

static void medir(const Track *tr, const Chart *c, Metricas *m)
{
    memset(m, 0, sizeof(*m));
    m->notas = c->count;
    if (c->count == 0 || tr->truth_n == 0) return;

    int aciertos = 0;
    char *used = calloc((size_t)tr->truth_n, 1);
    for (int i = 0; i < c->count; i++) {
        int best = -1;
        double bd = 0.05;
        for (int j = 0; j < tr->truth_n; j++) {
            if (used[j]) continue;
            double d = fabs(c->notes[i].time - tr->truth[j]);
            if (d < bd) { bd = d; best = j; }
        }
        if (best >= 0) { used[best] = 1; aciertos++; }
    }
    free(used);
    m->precision = (double)aciertos / c->count;
    m->recall    = (double)aciertos / tr->truth_n;
    m->f1 = m->precision + m->recall > 0
          ? 2.0 * m->precision * m->recall / (m->precision + m->recall) : 0.0;

    double dur = c->duration > 0 ? c->duration : (double)tr->frames / SR;
    m->densidad = c->count / dur;

    double *dt = malloc(sizeof(double) * (size_t)(c->count > 1 ? c->count - 1 : 1));
    int ndt = 0;
    double beat = 60.0 / (c->bpm > 20 ? c->bpm : tr->bpm_true);
    double phase0 = c->notes[0].time;      /* referencia de fase del propio chart */
    /* % en rejilla: mejor divisor musical {1/4, 1/8, tresillo 1/8, tresillo 1/16} */
    int mejor = 0;
    static const int DIVS[4] = { 4, 8, 3, 6 };
    for (int di = 0; di < 4; di++) {
        double g = beat / DIVS[di];
        if (g < 0.09) continue;
        int en = 0;
        for (int i = 1; i < c->count; i++) {
            double r = fmod(c->notes[i].time - phase0, g);
            if (r < 0) r += g;
            if (r > g / 2) r = g - r;
            if (r < 0.025) en++;
        }
        if (en > mejor) mejor = en;
    }
    int rejilla = mejor;
    for (int i = 1; i < c->count; i++) {
        double d = c->notes[i].time - c->notes[i - 1].time;
        if (d < 0.03) m->simultaneas++;
        else dt[ndt++] = d;
    }
    qsort(dt, (size_t)ndt, sizeof(double), cmp_double);
    m->gap_min_ms = ndt > 0 ? dt[0] * 1000.0 : 0.0;
    free(dt);
    m->en_rejilla = c->count > 1 ? (double)rejilla / (c->count - 1) : 0.0;
    medir_carriles(c, m);
}

/* jugabilidad de carriles (cita osu!/StepMania: alternancia en streams,
 * jacks puntuales, streams con descansos) */
static void medir_carriles(const Chart *c, Metricas *m)
{
    int pasos = 0, cambios = 0, jack = 1, max_jack = 1, stream = 0, stream_max = 0;
    for (int i = 1; i < c->count; i++) {
        double d = c->notes[i].time - c->notes[i - 1].time;
        if (d < 0.03) continue;                     /* simultanea, no es paso */
        pasos++;
        if (c->notes[i].lane != c->notes[i - 1].lane) {
            cambios++;
            jack = 1;
        } else {
            jack++;
            if (jack > max_jack) max_jack = jack;
        }
        if (d < 0.15) {
            stream++;
            if (stream > stream_max) stream_max = stream;
        } else {
            stream = 0;
        }
    }
    m->cambia_carril = pasos > 0 ? (double)cambios / pasos : 0.0;
    m->max_jack = max_jack;
    m->stream_max = stream_max;
}

static void cabecera(void)
{
    printf("%-28s %-7s %6s %6s %6s %8s %8s %5s %6s %7s\n",
           "pista", "dif", "F1", "prec", "rec", "notas/s", "gap_min", "simul", "%rej", "bpm_est");
}

static void fila(const char *nombre, const char *dif, const Metricas *m, float bpm_est)
{
    printf("%-28s %-7s %6.2f %6.2f %6.2f %8.2f %8.1f %5d %6.0f %7.1f\n",
           nombre, dif, m->f1, m->precision, m->recall, m->densidad,
           m->gap_min_ms, m->simultaneas, m->en_rejilla * 100.0, (double)bpm_est);
}

int main(int argc, char **argv)
{
    static const char *DIFS[DIFF_COUNT] = { "EASY", "NORM", "HARD", "EXPT" };
    int fallos = 0;
    Metricas expt_m[6];                 /* jugabilidad EXPT: 4 sinteticas + real */
    const char *expt_nom[6];
    int expt_n = 0;

    Track tracks[4];
    track_click120(&tracks[0]);
    track_sixteenths(&tracks[1]);
    track_drums128(&tracks[2]);
    track_triplets(&tracks[3]);
    static const char *NOMBRES[4] = {
        "click120", "semicorcheas90", "bateria128", "tresillos100"
    };

    cabecera();
    for (int ti = 0; ti < 4; ti++) {
        Track *tr = &tracks[ti];
        for (int d = 0; d < DIFF_COUNT; d++) {
            Chart *c = analysis_generate(tr->mono, SR, tr->frames, d, 4, false, false);
            if (!c) { printf("%-28s %-7s SIN CHART\n", NOMBRES[ti], DIFS[d]); fallos++; continue; }
            Metricas m;
            medir(tr, c, &m);
            fila(NOMBRES[ti], DIFS[d], &m, c->bpm);
            if (d == DIFF_EXPERT && expt_n < 6) { expt_m[expt_n] = m; expt_nom[expt_n] = NOMBRES[ti]; expt_n++; }
            chart_free(c);
        }
    }

    /* pista real: music/demo.wav (o ruta pasada como argv[1], vale M4A) */
    const char *demo = argc > 1 ? argv[1] : "music/demo.wav";
    char err[256] = { 0 };
    SongData *s = audio_decode(demo, err, sizeof(err));
    if (s) {
        const char *slash = strrchr(demo, '/');
        const char *nom_real = slash ? slash + 1 : demo;
        char nom[32];
        snprintf(nom, sizeof(nom), "%.20s (real)", nom_real);
        float *mono = song_data_mono_float(s);
        /* ground truth aproximada: picos del propio flujo espectral NO valen
         * como verdad; para la pista real se reportan solo metricas de forma
         * (densidad/gap/simultaneas), no F1 */
        cabecera();
        for (int d = 0; d < DIFF_COUNT; d++) {
            Chart *c = analysis_generate(mono, s->sample_rate, s->frame_count, d, 4, false, false);
            if (!c) { printf("%-28s %-7s SIN CHART\n", nom, DIFS[d]); fallos++; continue; }
            Metricas m;
            memset(&m, 0, sizeof(m));
            m.notas = c->count;
            m.densidad = c->count / (c->duration > 0 ? c->duration : 1);
            double gmin = 1e9;
            int sim = 0;
            for (int i = 1; i < c->count; i++) {
                double dt2 = c->notes[i].time - c->notes[i - 1].time;
                if (dt2 < 0.03) sim++;
                else if (dt2 < gmin) gmin = dt2;
            }
            m.gap_min_ms = gmin < 1e8 ? gmin * 1000.0 : 0;
            m.simultaneas = sim;
            m.notas = c->count;
            medir_carriles(c, &m);
            fila(nom, DIFS[d], &m, c->bpm);
            if (d == DIFF_EXPERT && expt_n < 6) {
                expt_m[expt_n] = m;
                expt_nom[expt_n] = nom;
                expt_n++;
            }
            chart_free(c);
        }

        /* variantes sin cubrir: 5 carriles, dobles y sostenidas (EXPT) */
        printf("\nvariantes EXPT (pista real %s):\n", nom);
        struct { const char *nom; int lanes; bool doubles; bool holds; } VAR[] = {
            { "5 carriles",        5, false, false },
            { "4 carriles+dobles", 4, true,  false },
            { "4 carriles+holds",  4, false, true  },
        };
        for (size_t v = 0; v < sizeof(VAR) / sizeof(VAR[0]); v++) {
            Chart *c = analysis_generate(mono, s->sample_rate, s->frame_count,
                                         DIFF_EXPERT, VAR[v].lanes,
                                         VAR[v].doubles, VAR[v].holds);
            if (!c) { printf("%-28s %-7s SIN CHART\n", VAR[v].nom, "EXPT"); fallos++; continue; }
            int lanes_ok = 1;
            double gmin = 1e9;
            for (int i = 0; i < c->count; i++) {
                if (c->notes[i].lane < 0 || c->notes[i].lane >= VAR[v].lanes) lanes_ok = 0;
                if (i > 0) {
                    double dt2 = c->notes[i].time - c->notes[i - 1].time;
                    if (dt2 > 1e-4 && dt2 < gmin) gmin = dt2;
                }
            }
            char label[96];
            snprintf(label, sizeof(label), "%s: carriles validos (lanes=%d%s%s)",
                     VAR[v].nom, VAR[v].lanes, VAR[v].doubles ? ", dobles" : "",
                     VAR[v].holds ? ", holds" : "");
            if (!lanes_ok) { printf("  FAIL: %s\n", label); fallos++; }
            else printf("  ok:   %s (notas %d, gap_min %.1f ms)\n",
                        label, c->count, gmin < 1e8 ? gmin * 1000.0 : 0.0);
            chart_free(c);
        }

        free(mono);
        song_data_free(s);
    } else {
        printf("%s no disponible (%s): omitida\n", demo, err);
    }

    /* jugabilidad de carriles en EXPERT */
    printf("\njugabilidad EXPT (carriles): %6s %9s %8s\n", "%cambio", "max_jack", "stream_max");
    for (int i = 0; i < expt_n; i++)
        printf("%-28s %11.0f %9d %8d\n", expt_nom[i],
               expt_m[i].cambia_carril * 100.0, expt_m[i].max_jack, expt_m[i].stream_max);

    printf(fallos ? "\nBENCH: %d fallos\n" : "\nBENCH: OK\n", fallos);
    return fallos ? 1 : 0;
}
