/* analysis.c - spectral-flux onset detection, BPM estimation, lane assignment */
#include "analysis.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define FFT_SIZE 1024
#define HOP      256
#define BINS     (FFT_SIZE / 2)
#define MAX_LANES 5

/* difficulty tuning */
static const float DIFF_MIN_GAP[DIFF_COUNT]  = { 0.26f, 0.17f, 0.115f, 0.085f };
static const float DIFF_KEEP[DIFF_COUNT]     = { 0.35f, 0.62f, 0.82f, 1.00f };
/* hueco minimo ENTRE CARRILES (streams jugables: tope fisico ~13 notas/s en
 * EXPERT, cf. streams de StepMania/Beat Saber; antes se permitia 0.55*gap,
 * que generaba rajadas de 50 ms imposibles de un solo jugador) */
static const float DIFF_MIN_GAP_ALL[DIFF_COUNT] = { 0.20f, 0.15f, 0.11f, 0.078f };

/* ------------------------------ FFT (radix-2) ------------------------------ */

typedef struct {
    int    size;
    float *re, *im;   /* scratch */
    int   *rev;       /* bit-reversal table */
    float *cos, *sin; /* twiddle tables per stage size */
} Fft;

static void fft_free(Fft *f);

static Fft *fft_new(int size)
{
    Fft *f = calloc(1, sizeof(Fft));
    if (!f) return NULL;
    f->size = size;
    f->re = malloc(sizeof(float) * size);
    f->im = malloc(sizeof(float) * size);
    f->rev = malloc(sizeof(int) * size);
    f->cos = malloc(sizeof(float) * size / 2);
    f->sin = malloc(sizeof(float) * size / 2);
    if (!f->re || !f->im || !f->rev || !f->cos || !f->sin) { fft_free(f); return NULL; }
    int bits = 0;
    while ((1 << bits) < size) bits++;
    for (int i = 0; i < size; i++) {
        int r = 0;
        for (int b = 0; b < bits; b++) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        f->rev[i] = r;
    }
    for (int i = 0; i < size / 2; i++) {
        f->cos[i] = cosf(-2.0f * (float)M_PI * i / size);
        f->sin[i] = sinf(-2.0f * (float)M_PI * i / size);
    }
    return f;
}

static void fft_run(Fft *f, const float *in)
{
    int n = f->size;
    for (int i = 0; i < n; i++) { f->re[i] = in[f->rev[i]]; f->im[i] = 0.0f; }
    for (int len = 2; len <= n; len <<= 1) {
        int step = n / len;
        int half = len / 2;
        for (int i = 0; i < n; i += len) {
            for (int j = 0; j < half; j++) {
                int tw = j * step;
                float wr = f->cos[tw], wi = f->sin[tw];
                float ur = f->re[i + j],  ui = f->im[i + j];
                float vr = f->re[i + j + half] * wr - f->im[i + j + half] * wi;
                float vi = f->re[i + j + half] * wi + f->im[i + j + half] * wr;
                f->re[i + j] = ur + vr;
                f->im[i + j] = ui + vi;
                f->re[i + j + half] = ur - vr;
                f->im[i + j + half] = ui - vi;
            }
        }
    }
}

static void fft_free(Fft *f)
{
    if (!f) return;
    free(f->re); free(f->im); free(f->rev); free(f->cos); free(f->sin);
    free(f);
}

/* ------------------------------ helpers ------------------------------ */

static float *hann_window(int size)
{
    float *w = malloc(sizeof(float) * size);
    if (!w) return NULL;
    for (int i = 0; i < size; i++)
        w[i] = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * i / (size - 1)));
    return w;
}

static int cmp_float(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static float median_of(const float *v, int lo, int hi, float *scratch)
{
    int n = hi - lo;
    if (n <= 0) return 0.0f;
    memcpy(scratch, v + lo, sizeof(float) * n);
    qsort(scratch, n, sizeof(float), cmp_float);
    return scratch[n / 2];
}

/* ------------------------------ analysis ------------------------------ */

typedef struct {
    int    count;
    int   *frame;      /* onset frame index */
    float *time;
    float *strength;
    float *bass, *mid, *high; /* band energy at onset */
    int   *lane;
} Onsets;

static void onsets_free(Onsets *o)
{
    if (!o) return;
    free(o->frame); free(o->time); free(o->strength);
    free(o->bass); free(o->mid); free(o->high); free(o->lane);
    free(o);
}

/* One pass over the signal: spectral flux + band energies. */
static Onsets *detect_onsets(const float *mono, int sample_rate, long frame_count,
                             float **out_pulse, int *out_pulse_count)
{
    Fft *fft = fft_new(FFT_SIZE);
    float *win = hann_window(FFT_SIZE);
    long nframes = frame_count > FFT_SIZE ? (frame_count - FFT_SIZE) / HOP : 0;
    if (nframes < 8 || !fft || !win) { fft_free(fft); free(win); return NULL; }

    float *frame = malloc(sizeof(float) * FFT_SIZE);
    float *prev  = calloc(BINS, sizeof(float));
    float *flux  = calloc(nframes, sizeof(float));
    float *bass  = calloc(nframes, sizeof(float));
    float *mid   = calloc(nframes, sizeof(float));
    float *high  = calloc(nframes, sizeof(float));
    if (!frame || !prev || !flux || !bass || !mid || !high) {
        free(frame); free(prev); free(flux); free(bass); free(mid); free(high);
        fft_free(fft); free(win);
        return NULL;
    }

    /* band bin edges for a 44100 Hz signal */
    int bin_bass_end = (int)(180.0f  * FFT_SIZE / sample_rate);
    int bin_mid_end  = (int)(2000.0f * FFT_SIZE / sample_rate);
    if (bin_bass_end < 2) bin_bass_end = 2;
    if (bin_mid_end <= bin_bass_end + 2) bin_mid_end = bin_bass_end + 2;
    if (bin_mid_end >= BINS) bin_mid_end = BINS - 1;

    for (long n = 0; n < nframes; n++) {
        const float *src = mono + n * HOP;
        for (int i = 0; i < FFT_SIZE; i++) frame[i] = src[i] * win[i];
        fft_run(fft, frame);

        float fl = 0.0f, eb = 0.0f, em = 0.0f, eh = 0.0f;
        for (int k = 1; k < BINS; k++) {
            float re = fft->re[k], im = fft->im[k];
            float mag = sqrtf(re * re + im * im);
            float lm = logf(1.0f + 100.0f * mag);
            float d = lm - prev[k];
            if (d > 0.0f) fl += d;
            prev[k] = lm;
            if (k < bin_bass_end)      eb += mag;
            else if (k < bin_mid_end)  em += mag;
            else                       eh += mag;
        }
        flux[n] = fl;
        bass[n] = eb; mid[n] = em; high[n] = eh;
    }
    fft_free(fft); free(win); free(frame); free(prev);

    /* normalize flux to 0..1 */
    float fmax = 0.0f;
    for (long n = 0; n < nframes; n++) if (flux[n] > fmax) fmax = flux[n];
    if (fmax > 1e-9f) {
        float inv = 1.0f / fmax;
        for (long n = 0; n < nframes; n++) flux[n] *= inv;
    }

    /* q95 global: acota el umbral cuando la distribucion del flujo esta
     * comprimida (cambios espectrales sostenidos), donde mediana*1.6+0.035
     * supera casi todos los picos y deja un chart casi vacio */
    float q95 = 1.0f;
    float *sorted = malloc(sizeof(float) * nframes);
    if (sorted) {
        memcpy(sorted, flux, sizeof(float) * nframes);
        qsort(sorted, nframes, sizeof(float), cmp_float);
        q95 = sorted[(long)(nframes * 0.95f)];
        free(sorted);
    }

    /* normalize band energies (per-track scale) */
    float bmax = 1e-9f, mmax = 1e-9f, hmax = 1e-9f;
    for (long n = 0; n < nframes; n++) {
        if (bass[n] > bmax) bmax = bass[n];
        if (mid[n]  > mmax) mmax = mid[n];
        if (high[n] > hmax) hmax = high[n];
    }
    for (long n = 0; n < nframes; n++) {
        bass[n] /= bmax; mid[n] /= mmax; high[n] /= hmax;
    }

    /* bass-energy pulse envelope, decimated to ~21.5 Hz, smoothed */
    int dec = 8;
    int pc = (int)(nframes / dec);
    float *pulse = malloc(sizeof(float) * (pc > 0 ? pc : 1));
    float sm = 0.0f;
    for (int i = 0; i < pc; i++) {
        float acc = 0.0f;
        for (int j = 0; j < dec; j++) acc += bass[i * dec + j];
        float v = acc / dec;
        sm += (v - sm) * 0.5f;
        pulse[i] = sm;
    }

    /* adaptive threshold + peak picking */
    int win_rad = 16;                       /* ~0.19 s of context */
    float *scratch = malloc(sizeof(float) * (2 * win_rad + 1));
    int cap = 4096;
    Onsets *o = calloc(1, sizeof(Onsets));
    o->frame    = malloc(sizeof(int) * cap);
    o->time     = malloc(sizeof(float) * cap);
    o->strength = malloc(sizeof(float) * cap);
    o->bass     = malloc(sizeof(float) * cap);
    o->mid      = malloc(sizeof(float) * cap);
    o->high     = malloc(sizeof(float) * cap);
    o->lane     = malloc(sizeof(int) * cap);

    int min_gap_frames = (int)(0.045f * sample_rate / HOP);
    long last = -1000000;
    for (long n = 2; n < nframes - 2; n++) {
        if (flux[n] < flux[n - 1] || flux[n] < flux[n + 1]) continue;
        if (n - last < min_gap_frames) continue;
        long lo = n - win_rad; if (lo < 0) lo = 0;
        long hi = n + win_rad; if (hi > nframes) hi = nframes;
        float thr = median_of(flux, lo, hi, scratch) * 1.6f + 0.035f;
        float thr_cap = q95 * 0.85f + 0.02f;
        if (thr_cap < thr) thr = thr_cap;
        if (flux[n] <= thr) continue;
        if (o->count == cap) {
            cap *= 2;
            o->frame    = realloc(o->frame,    sizeof(int) * cap);
            o->time     = realloc(o->time,     sizeof(float) * cap);
            o->strength = realloc(o->strength, sizeof(float) * cap);
            o->bass     = realloc(o->bass,     sizeof(float) * cap);
            o->mid      = realloc(o->mid,      sizeof(float) * cap);
            o->high     = realloc(o->high,     sizeof(float) * cap);
            o->lane     = realloc(o->lane,     sizeof(int) * cap);
        }
        int idx = o->count++;
        o->frame[idx]    = (int)n;
        o->time[idx]     = (float)(n * HOP) / sample_rate + 0.006f;
        o->strength[idx] = flux[n] - thr;
        o->bass[idx]     = bass[n];
        o->mid[idx]      = mid[n];
        o->high[idx]     = high[n];
        last = n;
    }
    free(scratch); free(flux); free(bass); free(mid); free(high);

    *out_pulse = pulse; *out_pulse_count = pc;
    return o;
}

/* Estimate BPM by autocorrelation of the onset-strength signal, folded to [85,170). */
static float estimate_bpm(const float *mono, int sample_rate, long frame_count)
{
    long nframes = frame_count > FFT_SIZE ? (frame_count - FFT_SIZE) / HOP : 0;
    if (nframes < 64) return 120.0f;

    /* cheap energy envelope at HOP resolution */
    float *env = calloc(nframes, sizeof(float));
    if (!env) return 120.0f;
    for (long n = 0; n < nframes; n++) {
        float acc = 0.0f;
        for (int j = 0; j < HOP; j++) acc += mono[n * HOP + j] * mono[n * HOP + j];
        env[n] = sqrtf(acc / HOP);
    }
    float mean = 0.0f;
    for (long n = 0; n < nframes; n++) mean += env[n];
    mean /= nframes;
    for (long n = 0; n < nframes; n++) env[n] -= mean;

    float best_bpm = 120.0f, best_score = -1e30f;
    for (float bpm = 60.0f; bpm <= 200.0f; bpm += 0.25f) {
        long lag = (long)(60.0f * sample_rate / (bpm * HOP));
        if (lag < 8 || lag >= nframes / 2) continue;
        float ac = 0.0f;
        long lim = nframes - lag;
        for (long n = 0; n < lim; n += 2) ac += env[n] * env[n + lag];
        float score = ac / lim;
        /* harmonic support: half and double tempo */
        long lag2 = lag * 2, lagh = lag / 2;
        if (lag2 < nframes / 2) {
            float ac2 = 0.0f;
            long lim2 = nframes - lag2;
            for (long n = 0; n < lim2; n += 4) ac2 += env[n] * env[n + lag2];
            score += 0.5f * ac2 / lim2;
        }
        if (lagh >= 8) {
            float ach = 0.0f;
            long limh = nframes - lagh;
            for (long n = 0; n < limh; n += 4) ach += env[n] * env[n + lagh];
            score += 0.25f * ach / limh;
        }
        /* prefer the 85-170 range */
        float b = bpm;
        while (b < 85.0f)  b *= 2.0f;
        while (b >= 170.0f) b /= 2.0f;
        if (b < 85.0f || b >= 170.0f) score *= 0.9f;
        if (score > best_score) { best_score = score; best_bpm = b; }
    }
    free(env);
    return best_bpm;
}

/* Refinado fino de tempo y rejilla alrededor del BPM de la autocorrelacion:
 * barrido local de BPM (+-2.5, paso 0.05) x division {4, 3, 6} x fase. */
static void refine_grid(const Onsets *o, float *bpm, int *div, float *phase)
{
    int best_div = 4;
    float best_bpm = *bpm, best_phase = 0.0f, best_score = -1e30f;
    static const int DIVS[3] = { 4, 3, 6 };
    for (int di = 0; di < 3; di++) {
        float d0 = (float)DIVS[di];
        for (float b = *bpm - 2.5f; b <= *bpm + 2.5f; b += 0.05f) {
            if (b < 60.0f || b > 200.0f) continue;
            float beat_len = 60.0f / b;
            float grid = beat_len / d0;
            if (grid < 0.045f) continue;
            for (int s = 0; s < 48; s++) {
                float ph = grid * s / 48.0f;
                float score = 0.0f;
                for (int i = 0; i < o->count; i++) {
                    float d = fmodf(o->time[i] - ph, grid);
                    if (d < 0) d += grid;
                    if (d > grid / 2) d -= grid;
                    float ad = fabsf(d);
                    if (ad < 0.045f) score += o->strength[i] * (1.0f - ad / 0.045f);
                }
                if (score > best_score) {
                    best_score = score;
                    best_bpm = b;
                    best_div = DIVS[di];
                    best_phase = ph;
                }
            }
        }
    }
    *bpm = best_bpm;
    *div = best_div;
    *phase = best_phase;
}

/* carriles: contenido espectral -> carril base; en streams (hueco < 0.22 s)
 * el carril se mueve SUAVE (max. 1 por golpe, alternando manos cuando hay
 * 2+ carriles, cf. streams de StepMania/Beat Saber y alternancia de osu!)
 * en vez de saltar binariamente entre extremos (sentido de "aleatorio"). */
static void assign_lanes(Onsets *o, int lanes)
{
    if (lanes < 1) lanes = 1;
    if (lanes > MAX_LANES) lanes = MAX_LANES;
    int prev_lane = -1;
    float prev_time = -10.0f;
    int run = 1;                /* repeticiones consecutivas en el mismo carril */
    for (int i = 0; i < o->count; i++) {
        float b = o->bass[i], m = o->mid[i], h = o->high[i];
        float p;
        if (b >= m && b >= h)      p = 0.12f;
        else if (m >= b && m >= h) p = 0.50f;
        else                       p = 0.88f;
        int lb = (int)(p * (lanes - 1) + 0.5f);
        if (lb < 0) lb = 0;
        if (lb > lanes - 1) lb = lanes - 1;

        int lane;
        bool stream = prev_lane >= 0 && (o->time[i] - prev_time) < 0.22f;
        if (stream) {
            /* avanzar hacia el carril base como maximo 1 paso */
            if (lb > prev_lane) lane = prev_lane + 1;
            else if (lb < prev_lane) lane = prev_lane - 1;
            else lane = prev_lane;
            /* repetir carril en stream (jack) solo si es el base y no hay
             * alternativa inmediata; si no, desviar al vecino libre */
            if (lane == prev_lane && lanes > 1) {
                int dir = (prev_lane == 0) ? 1 : (prev_lane == lanes - 1)
                        ? -1 : ((i & 1) ? 1 : -1);
                lane = prev_lane + dir;
            }
            /* alternancia de manos en 2+ carriles: si el movimiento cae en la
             * misma mano que el anterior con hueco muy corto, cruzar */
            int half = (lanes + 1) / 2;
            if (lanes >= 3 && (o->time[i] - prev_time) < 0.13f &&
                (lane / half) == (prev_lane / half)) {
                int mirror = lanes - 1 - lane;
                if (mirror != prev_lane) lane = mirror;
            }
        } else {
            lane = lb;
            /* tope de jack tambien fuera de streams (cita osu!: 3 repeticiones
             * maximo en el mismo carril antes de mover; evita patron monotono
             * cuando la banda dominante no cambia) */
            if (lane == prev_lane && lanes > 1 && run >= 3) {
                int dir = (prev_lane == 0) ? 1 : (prev_lane == lanes - 1)
                        ? -1 : ((run & 1) ? 1 : -1);
                lane = prev_lane + dir;
            }
        }
        if (lane < 0) lane = 0;
        if (lane > lanes - 1) lane = lanes - 1;
        o->lane[i] = lane;
        if (lane == prev_lane) run++;
        else run = 1;
        prev_lane = lane;
        prev_time = o->time[i];
    }
}

/* notas dobles: un segundo onset simultaneo en un carril vecino para los
 * golpes fuertes; sostenidas: notas con hueco amplio delante se alargan */
static int cmp_note_time(const void *a, const void *b)
{
    const ChartNote *x = a, *y = b;
    if (x->time < y->time) return -1;
    if (x->time > y->time) return 1;
    return x->lane - y->lane;
}

static void add_doubles(Chart *c, int lanes)
{
    if (c->count < 8) return;
    float thr = 0.0f;
    {
        float *s = malloc(sizeof(float) * (size_t)c->count);
        if (!s) return;
        for (int i = 0; i < c->count; i++) s[i] = c->notes[i].strength;
        qsort(s, (size_t)c->count, sizeof(float), cmp_float);
        thr = s[(int)(c->count * 0.70f)];
        free(s);
    }
    /* base congelada: c->count crece al anadir y usarlo como limite del bucle
     * hacia escribir mas alla de cap (heap corruption en modo dobles) */
    int base = c->count;
    int added = 0;
    int cap = base + base / 4 + 8;
    ChartNote *nn = realloc(c->notes, sizeof(ChartNote) * (size_t)cap);
    if (!nn) return;
    c->notes = nn;
    for (int i = 0; i < base && added < base / 4; i++) {
        ChartNote *n = &c->notes[i];
        if (n->strength < thr) continue;
        int dir = (i % 2) ? 1 : -1;
        int lane2 = n->lane + dir;
        if (lane2 < 0 || lane2 >= lanes) lane2 = n->lane - dir;
        if (lane2 < 0 || lane2 >= lanes || lane2 == n->lane) continue;
        bool busy = false;
        for (int k = 0; k < c->count; k++) {
            if (k != i && c->notes[k].lane == lane2 &&
                fabsf(c->notes[k].time - n->time) < 0.10f) { busy = true; break; }
        }
        if (busy) continue;
        ChartNote d = { n->time + 0.001f, lane2, n->strength * 0.9f, 0.0f };
        c->notes[c->count++] = d;
        added++;
    }
    qsort(c->notes, (size_t)c->count, sizeof(ChartNote), cmp_note_time);
}

/* aire libre en el carril de la nota idx hasta su proxima nota del mismo carril */
static float lane_air(const Chart *c, int idx, float beat_len)
{
    const ChartNote *n = &c->notes[idx];
    float next = c->duration + beat_len * 4.0f;
    for (int k = idx + 1; k < c->count; k++) {
        if (c->notes[k].lane == n->lane) {
            next = c->notes[k].time - n->time;
            break;
        }
    }
    return next;
}

/* sostenidas siguiendo el ritmo: duracion cuantizada a 1 o 2 beats segun la
 * fuerza del onset (con algo de variedad en las debiles). Un doble con nota
 * extendida se extiende ENTERO: toda la nota simultanea comparte la MISMA
 * duracion, acotada al aire libre del carril mas congestionado del acorde. */
static void add_holds(Chart *c, float beat_len)
{
    for (int i = 0; i < c->count; i++) {
        ChartNote *n = &c->notes[i];
        if (n->duration > 0.0f) continue;   /* ya sincronizada como doble */
        int beats;
        if (n->strength > 0.80f)      beats = 2;
        else if (n->strength > 0.55f) beats = 1;
        else if ((i % 4) == 0)        beats = 1;
        else                          continue;
        float dur = beat_len * (float)beats;
        /* acorde = componente conexa por tiempo (gap < 0.05 entre vecinos);
         * cubre cadenas donde el companero queda a > 0.05 del primario */
        int lo = i, hi = i;
        bool grew = true;
        while (grew) {
            grew = false;
            while (lo > 0 && c->notes[lo].time - c->notes[lo - 1].time < 0.05f) { lo--; grew = true; }
            while (hi < c->count - 1 && c->notes[hi + 1].time - c->notes[hi].time < 0.05f) { hi++; grew = true; }
        }
        float cap = lane_air(c, i, beat_len) - 0.12f;
        for (int m = lo; m <= hi; m++) {
            if (m == i) continue;
            float air_m = c->notes[m].duration > 0.0f
                        ? c->notes[m].duration
                        : lane_air(c, m, beat_len) - 0.12f;
            if (air_m < cap) cap = air_m;
        }
        if (cap < dur) dur = cap;
        if (dur < beat_len * 0.45f) continue;   /* no cabe: quedan como tabs */
        n->duration = dur;
        for (int m = lo; m <= hi; m++) {
            if (m == i || c->notes[m].duration > 0.0f) continue;
            c->notes[m].duration = dur;
        }
    }
}

Chart *analysis_generate(const float *mono, int sample_rate, long frame_count,
                         Difficulty diff, int lanes, bool doubles, bool holds)
{
    if (!mono || frame_count < sample_rate / 2) return NULL;
    if (lanes < 1) lanes = 1;
    if (lanes > MAX_LANES) lanes = MAX_LANES;

    float *pulse = NULL; int pulse_count = 0;
    Onsets *o = detect_onsets(mono, sample_rate, frame_count, &pulse, &pulse_count);
    if (!o) { free(pulse); return NULL; }

    float bpm = estimate_bpm(mono, sample_rate, frame_count);
    int grid_div = 4;
    float phase = 0.0f;
    refine_grid(o, &bpm, &grid_div, &phase);
    float beat_len = 60.0f / bpm;
    float grid = beat_len / (float)grid_div;

    /* snap onsets to the chosen grid (16ths / 8th triplets / 16th triplets) */
    for (int i = 0; i < o->count; i++) {
        float k = floorf((o->time[i] - phase) / grid + 0.5f);
        float snapped = phase + k * grid;
        if (snapped > 0 && fabsf(snapped - o->time[i]) < 0.045f) o->time[i] = snapped;
    }

    /* difficulty filter: strength percentile + min gap */
    float *sorted = malloc(sizeof(float) * (o->count > 0 ? o->count : 1));
    for (int i = 0; i < o->count; i++) sorted[i] = o->strength[i];
    qsort(sorted, o->count, sizeof(float), cmp_float);
    float keep_thr = sorted[(int)(o->count * (1.0f - DIFF_KEEP[diff]))];
    free(sorted);

    float min_gap = DIFF_MIN_GAP[diff];
    float min_gap_all = DIFF_MIN_GAP_ALL[diff];
    assign_lanes(o, lanes);

    Chart *c = calloc(1, sizeof(Chart));
    if (!c) { onsets_free(o); free(pulse); return NULL; }
    c->notes = malloc(sizeof(ChartNote) * (o->count > 0 ? o->count : 1));
    if (!c->notes) { free(c); onsets_free(o); free(pulse); return NULL; }
    float last_time = -10.0f;
    int last_lane = -1;
    for (int i = 0; i < o->count; i++) {
        if (o->strength[i] < keep_thr) continue;
        if (o->time[i] - last_time < min_gap && o->lane[i] == last_lane) continue;
        if (o->time[i] - last_time < min_gap_all) continue;
        c->notes[c->count].time = o->time[i];
        c->notes[c->count].lane = o->lane[i];
        c->notes[c->count].strength = o->strength[i];
        c->notes[c->count].duration = 0.0f;
        last_time = o->time[i];
        last_lane = o->lane[i];
        c->count++;
    }
    c->bpm = bpm;
    c->duration = (float)frame_count / sample_rate;
    c->sample_rate = sample_rate;
    if (doubles) add_doubles(c, lanes);
    if (holds) add_holds(c, beat_len);
    c->pulse = pulse;
    c->pulse_count = pulse_count;
    c->pulse_rate = (float)sample_rate / (HOP * 8);

    onsets_free(o);
    return c;
}

void chart_free(Chart *c)
{
    if (!c) return;
    free(c->notes); free(c->pulse); free(c);
}

const char *difficulty_name(Difficulty d)
{
    switch (d) {
    case DIFF_EASY:   return "EASY";
    case DIFF_NORMAL: return "NORMAL";
    case DIFF_HARD:   return "HARD";
    case DIFF_EXPERT: return "EXPERT";
    default:          return "?";
    }
}

/* ------------------------------ cache ------------------------------ */

bool chart_save(const Chart *c, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "musichart 2\nbpm %g\nduration %g\nsamplerate %d\n",
            c->bpm, c->duration, c->sample_rate);
    fprintf(f, "pulserate %g\npulse %d\n", c->pulse_rate, c->pulse_count);
    for (int i = 0; i < c->pulse_count; i++) fprintf(f, "%g ", c->pulse[i]);
    fprintf(f, "\nnotes %d\n", c->count);
    for (int i = 0; i < c->count; i++)
        fprintf(f, "%g %d %g %g\n", c->notes[i].time, c->notes[i].lane,
                c->notes[i].strength, c->notes[i].duration);
    fclose(f);
    return true;
}

Chart *chart_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    char magic[32] = { 0 };
    int ver = 0;
    if (fscanf(f, "%31s %d", magic, &ver) != 2 || strcmp(magic, "musichart") != 0 ||
        (ver != 1 && ver != 2)) {
        fclose(f); return NULL;
    }
    Chart *c = calloc(1, sizeof(Chart));
    if (!c) { fclose(f); return NULL; }
    char key[32];
    while (fscanf(f, "%31s", key) == 1) {
        if (!strcmp(key, "bpm")) fscanf(f, "%f", &c->bpm);
        else if (!strcmp(key, "duration")) fscanf(f, "%f", &c->duration);
        else if (!strcmp(key, "samplerate")) fscanf(f, "%d", &c->sample_rate);
        else if (!strcmp(key, "pulserate")) fscanf(f, "%f", &c->pulse_rate);
        else if (!strcmp(key, "pulse")) {
            fscanf(f, "%d", &c->pulse_count);
            c->pulse = malloc(sizeof(float) * (c->pulse_count > 0 ? c->pulse_count : 1));
            if (!c->pulse) { chart_free(c); fclose(f); return NULL; }
            for (int i = 0; i < c->pulse_count; i++) fscanf(f, "%f", &c->pulse[i]);
        }
        else if (!strcmp(key, "notes")) {
            int n = 0;
            if (fscanf(f, "%d", &n) != 1 || n <= 0 || n > 1000000) { chart_free(c); fclose(f); return NULL; }
            c->count = n;
            c->notes = malloc(sizeof(ChartNote) * (size_t)n);
            if (!c->notes) { chart_free(c); fclose(f); return NULL; }
            for (int i = 0; i < c->count; i++) {
                c->notes[i].duration = 0.0f;
                if (fscanf(f, "%f %d %f", &c->notes[i].time, &c->notes[i].lane,
                           &c->notes[i].strength) != 3) { c->count = i; break; }
                if (ver >= 2) fscanf(f, "%f", &c->notes[i].duration);
                if (c->notes[i].lane < 0 || c->notes[i].lane >= MAX_LANES)
                    c->notes[i].lane = 0;
                if (c->notes[i].duration < 0.0f) c->notes[i].duration = 0.0f;
            }
        }
    }
    fclose(f);
    if (c->count <= 0 || c->sample_rate <= 0) { chart_free(c); return NULL; }
    return c;
}
