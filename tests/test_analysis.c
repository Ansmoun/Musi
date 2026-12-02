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
        }
        chart_free(c);
    }

    /* silence should not crash and should give an empty chart */
    float *silence = calloc((size_t)SR * 10, sizeof(float));
    Chart *c = analysis_generate(silence, SR, SR * 10, DIFF_NORMAL, 4, false, false);
    CHECK(c == NULL || c->count == 0, "silence handled");
    if (c) chart_free(c);
    free(silence);
    free(mono);

    printf(failures ? "\n[test] %d FAILURES\n" : "\n[test] all passed\n", failures);
    return failures ? 1 : 0;
}
