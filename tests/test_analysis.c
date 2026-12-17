/* test_analysis.c - validates chart generation against a synthetic click track */
#include "../src/analysis.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SR 44100
#define SECONDS 30

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  FAIL: %s\n", msg); failures++; } \
    else printf("  ok:   %s\n", msg); \
} while (0)

static float *make_click_track(int *out_frames)
{
    int frames = SR * SECONDS;
    float *buf = calloc((size_t)frames, sizeof(float));
    double bpm = 120.0;
    double beat = 60.0 / bpm;
    /* kick on every beat, hat on offbeats (16th grid alignment) */
    for (double t = 0.2; t < SECONDS - 0.5; t += beat / 2.0) {
        int is_kick = fmod(round(t / (beat / 2.0)), 2.0) == 0.0;
        int start = (int)(t * SR);
        int len = is_kick ? (int)(0.18 * SR) : (int)(0.05 * SR);
        for (int i = 0; i < len && start + i < frames; i++) {
            double tt = (double)i / SR;
            double tail = 1.0 - 0.5 * (1.0 - cos(M_PI * i / len)); /* smooth decay, no cutoff click */
            if (is_kick) {
                double env = exp(-tt * 22.0) * tail;
                double f = 55.0 + 60.0 * exp(-tt * 30.0);
                buf[start + i] += (float)(0.9 * env * sin(2.0 * M_PI * f * tt));
            } else {
                double env = exp(-tt * 60.0) * tail;
                buf[start + i] += (float)(0.35 * env * ((rand() % 2000 - 1000) / 1000.0));
            }
        }
    }
    *out_frames = frames;
    return buf;
}

static int nearest_expected_error(const Chart *c, double *max_err, double *mean_err)
{
    *max_err = 0; *mean_err = 0;
    for (int i = 0; i < c->count; i++) {
        double t = c->notes[i].time;
        double k = round((t - 0.2) / 0.25);
        double err = fabs(t - (0.2 + k * 0.25));
        *mean_err += err;
        if (err > *max_err) *max_err = err;
        if (c->notes[i].lane < 0 || c->notes[i].lane > 4) return 0;
    }
    if (c->count) *mean_err /= c->count;
    return 1;
}

static float *make_triplet_track(int *out_frames)
{
    int frames = SR * SECONDS;
    float *buf = calloc((size_t)frames, sizeof(float));
    double bpm = 100.0;
    double step = 60.0 / bpm / 3.0;    /* eighth-note triplets: 3 per beat */
    for (double t = 0.2; t < SECONDS - 0.5; t += step) {
        int start = (int)(t * SR);
        int len = (int)(0.06 * SR);
        for (int i = 0; i < len && start + i < frames; i++) {
            double tt = (double)i / SR;
            double env = exp(-tt * 70.0) * (1.0 - 0.5 * (1.0 - cos(M_PI * i / len)));
            buf[start + i] += (float)(0.6 * env * sin(2.0 * M_PI * 800.0 * tt));
        }
    }
    *out_frames = frames;
    return buf;
}

static double chart_min_gap(const Chart *c)
{
    double min_gap = 1e9;
    for (int i = 1; i < c->count; i++) {
        double d = c->notes[i].time - c->notes[i - 1].time;
        if (d > 1e-4 && d < min_gap) min_gap = d;
    }
    return min_gap;
}

int main(void)
{
    srand(42);
    printf("[test] synthetic 120 BPM click track (30 s, 44100 Hz)\n");

    int frames = 0;
    float *mono = make_click_track(&frames);
    CHECK(mono != NULL, "signal generated");

    for (int d = DIFF_EASY; d < DIFF_COUNT; d++) {
        char label[64];
        snprintf(label, sizeof(label), "%s: chart generated", difficulty_name((Difficulty)d));
        Chart *c = analysis_generate(mono, SR, frames, (Difficulty)d, 4, false, false);
        CHECK(c != NULL, label);
        if (!c) continue;

        snprintf(label, sizeof(label), "%s: has notes (got %d)", difficulty_name((Difficulty)d), c->count);
        int min_expected = d == DIFF_EASY ? 40 : d == DIFF_EXPERT ? 90 : 60;
        CHECK(c->count >= min_expected, label);

        snprintf(label, sizeof(label), "%s: BPM in [112,128] (got %.1f)", difficulty_name((Difficulty)d), c->bpm);
        CHECK(c->bpm >= 112.0f && c->bpm <= 128.0f, label);

        double max_err = 0, mean_err = 0;
        CHECK(nearest_expected_error(c, &max_err, &mean_err), "lanes in range 0..4");
        snprintf(label, sizeof(label), "%s: grid snap mean error < 35 ms (got %.1f ms)",
                 difficulty_name((Difficulty)d), mean_err * 1000);
        CHECK(mean_err < 0.035, label);

        /* density ordering: easy <= normal <= hard <= expert */
        if (d > DIFF_EASY) {
            Chart *prev = analysis_generate(mono, SR, frames, (Difficulty)(d - 1), 4, false, false);
            if (prev) {
                snprintf(label, sizeof(label), "%s >= %s density", difficulty_name((Difficulty)d),
                         difficulty_name((Difficulty)(d - 1)));
                CHECK(c->count >= prev->count * 0.9, label);
                chart_free(prev);
            }
        }

        /* save/load roundtrip */
        if (d == DIFF_NORMAL) {
            CHECK(chart_save(c, "/tmp/musi_test.chart"), "chart saved");
            Chart *l = chart_load("/tmp/musi_test.chart");
            CHECK(l != NULL, "chart loaded");
            if (l) {
                CHECK(l->count == c->count, "roundtrip note count");
                CHECK(fabsf(l->bpm - c->bpm) < 0.01f, "roundtrip bpm");
                int same = 1;
                for (int i = 0; i < c->count && same; i++)
                    same = fabsf(l->notes[i].time - c->notes[i].time) < 1e-4 &&
                           l->notes[i].lane == c->notes[i].lane;
                CHECK(same, "roundtrip notes identical");
                chart_free(l);
            }
            remove("/tmp/musi_test.chart");

            /* roundtrip con sostenidas: la duration (v2) debe sobrevivir */
            Chart *hc = analysis_generate(mono, SR, frames, DIFF_NORMAL, 4, false, true);
            CHECK(hc != NULL && hc->count > 0, "chart con holds generado");
            if (hc && hc->count > 0) {
                int con_holds = 0;
                for (int i = 0; i < hc->count; i++)
                    if (hc->notes[i].duration > 0.01f) con_holds++;
                CHECK(con_holds > 0, "holds: hay notas con duration > 0");
                CHECK(chart_save(hc, "/tmp/musi_test_holds.chart"), "holds: chart saved");
                Chart *hl = chart_load("/tmp/musi_test_holds.chart");
                CHECK(hl != NULL && hl->count == hc->count, "holds: roundtrip cargado");
                if (hl) {
                    int same = 1;
                    for (int i = 0; i < hc->count && same; i++)
                        same = fabsf(hl->notes[i].time - hc->notes[i].time) < 1e-4 &&
                               hl->notes[i].lane == hc->notes[i].lane &&
                               fabsf(hl->notes[i].duration - hc->notes[i].duration) < 1e-4;
                    CHECK(same, "holds: duration persiste en el roundtrip");
                    chart_free(hl);
                }
                remove("/tmp/musi_test_holds.chart");
            }
            chart_free(hc);
        }
        chart_free(c);
    }

    /* silence should not crash and should give an empty chart */
    float *silence = calloc((size_t)SR * 10, sizeof(float));
    Chart *c = analysis_generate(silence, SR, SR * 10, DIFF_NORMAL, 4, false, false);
    CHECK(c == NULL || c->count == 0, "silence handled");
    if (c) chart_free(c);
    free(silence);

    /* A4 regression: playable min gap in EXPERT (DIFF_MIN_GAP_ALL, ~13 nps) */
    Chart *expt = analysis_generate(mono, SR, frames, DIFF_EXPERT, 4, false, false);
    CHECK(expt != NULL && expt->count > 0, "EXPERT chart generated (dense track)");
    if (expt && expt->count > 1) {
        double mg = chart_min_gap(expt);
        char label[128];
        snprintf(label, sizeof(label), "EXPERT min gap >= 75 ms (got %.1f ms)", mg * 1000);
        CHECK(mg >= 0.075, label);
    }
    chart_free(expt);

    /* A4 regression: refine_grid picks the triplet division (Ellis 2007) */
    int tframes = 0;
    float *trip = make_triplet_track(&tframes);
    CHECK(trip != NULL, "triplet signal generated");
    Chart *tc = analysis_generate(trip, SR, tframes, DIFF_EXPERT, 4, false, false);
    CHECK(tc != NULL && tc->count > 0, "triplet: chart generated");
    if (tc && tc->count > 0) {
        char label[128];
        /* 200 ms pulses are metrically ambiguous: 100 BPM triplets == 150 BPM
         * straight eighths (same tatum); both readings are correct */
        snprintf(label, sizeof(label), "triplet: BPM 100 or 150 (got %.1f)", tc->bpm);
        CHECK((tc->bpm >= 96.0f && tc->bpm <= 104.0f) ||
              (tc->bpm >= 146.0f && tc->bpm <= 154.0f), label);
        /* notes must sit on the triplet grid beat/3 (200 ms at 100 BPM) */
        double phase = tc->notes[0].time;
        double worst = 0;
        for (int i = 1; i < tc->count; i++) {
            double r = fmod(tc->notes[i].time - phase, 0.2);
            if (r < 0) r += 0.2;
            if (r > 0.1) r = 0.2 - r;
            if (r > worst) worst = r;
        }
        snprintf(label, sizeof(label), "triplet: notes on beat/3 grid (worst %.1f ms)", worst * 1000);
        CHECK(worst < 0.030, label);
        chart_free(tc);
    }
    free(trip);
    free(mono);

    printf(failures ? "\n[test] %d FAILURES\n" : "\n[test] all passed\n", failures);
    return failures ? 1 : 0;
}
