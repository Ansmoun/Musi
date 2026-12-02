/* test_audio.c - WAV decode + util smoke test (no raylib needed: stubs) */
#include "../src/audio.h"
#include "../src/util.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static void put32(FILE *f, unsigned v) { fwrite(&v, 1, 4, f); }
static void put16(FILE *f, unsigned v) { fwrite(&v, 1, 2, f); }

static void write_test_wav(const char *path, int seconds)
{
    FILE *f = fopen(path, "wb");
    assert(f);
    int sr = 44100;
    int data_bytes = sr * seconds * 2; /* mono s16 */
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + data_bytes);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 1);
    put32(f, sr); put32(f, sr * 2); put16(f, 2); put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, data_bytes);
    for (int i = 0; i < sr * seconds; i++) {
        double t = (double)i / sr;
        short v = (short)(12000 * sin(2 * M_PI * 220 * t) * exp(-fmod(t, 0.25) * 30));
        fwrite(&v, 1, 2, f);
    }
    fclose(f);
}

int main(void)
{
    int failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  FAIL: %s\n", msg); failures++; } \
    else printf("  ok:   %s\n", msg); \
} while (0)

    printf("[test] audio decode + util\n");

    write_test_wav("/tmp/musi_test.wav", 4);
    char err[256] = { 0 };
    SongData *s = audio_decode("/tmp/musi_test.wav", err, sizeof(err));
    CHECK(s != NULL, "wav decoded");
    if (s) {
        CHECK(s->frame_count == 44100 * 4, "frame count");
        CHECK(s->channels == 2 && s->sample_rate == 44100, "format");
        float peak = 0;
        for (long i = 0; i < s->frame_count; i++)
            if (fabsf(s->samples[i * 2]) > peak) peak = fabsf(s->samples[i * 2]);
        CHECK(peak > 1000, "signal present");
        float *mono = song_data_mono_float(s);
        CHECK(mono != NULL, "mono float view");
        if (mono) {
            Chart *c = analysis_generate(mono, s->sample_rate, s->frame_count, DIFF_NORMAL, 4, false, false);
            CHECK(c != NULL, "chart from decoded wav");
            if (c) {
                CHECK(c->count >= 10, "notes found (15 onsets at 4 Hz over ~4s)");
                CHECK(fabsf(c->bpm - 240.0f) < 12.0f || fabsf(c->bpm - 120.0f) < 12.0f,
                      "bpm plausible");
                chart_free(c);
            }
            free(mono);
        }
        song_data_free(s);
    }
    remove("/tmp/musi_test.wav");

    /* non-existent file must fail gracefully */
    s = audio_decode("/tmp/definitely_missing_file.wav", err, sizeof(err));
    CHECK(s == NULL, "missing file -> NULL");
    CHECK(err[0] != 0, "error message set");

    /* util: is_audio_file */
    CHECK(is_audio_file("song.M4A"), "m4a accepted (case-insensitive)");
    CHECK(is_audio_file("x.flac") && is_audio_file("x.mp3"), "flac/mp3 accepted");
    CHECK(!is_audio_file("x.txt") && !is_audio_file("x"), "non-audio rejected");

    /* config roundtrip */
    Config cfg;
    config_load(&cfg);
    cfg.offset_ms = 33;
    cfg.scroll_speed = 7;
    cfg.volume = 0.55f;
    cfg.difficulty = DIFF_HARD;
    config_save(&cfg);
    Config cfg2;
    config_load(&cfg2);
    CHECK(cfg2.offset_ms == 33 && cfg2.scroll_speed == 7, "config roundtrip");
    CHECK(fabsf(cfg2.volume - 0.55f) < 1e-5 && cfg2.difficulty == DIFF_HARD, "config roundtrip 2");

    /* scores */
    scores_init();
    scores_record("/tmp/a.mp3", DIFF_NORMAL, 4, 123456, 97.5f, 210, 1);
    scores_record("/tmp/a.mp3", DIFF_NORMAL, 4, 999, 40.0f, 3, 5);   /* lower: ignored */
    scores_record("/tmp/a.mp3", DIFF_HARD, 4, 55555, 80.0f, 90, 3);
    const BestScore *b = scores_find("/tmp/a.mp3", DIFF_NORMAL, 4);
    CHECK(b && b->score == 123456 && fabsf(b->accuracy - 97.5f) < 0.01f, "best kept, lower ignored");
    CHECK(scores_find("/tmp/a.mp3", DIFF_HARD, 4) != NULL, "per-difficulty scores");
    CHECK(scores_find("/tmp/a.mp3", DIFF_NORMAL, 5) == NULL, "per-lane-mode scores");
    CHECK(scores_find("/tmp/nonexistent", DIFF_EASY, 4) == NULL, "unknown -> NULL");
    scores_shutdown();
    scores_init();
    b = scores_find("/tmp/a.mp3", DIFF_NORMAL, 4);
    CHECK(b && b->score == 123456, "scores persisted across sessions");
    scores_shutdown();

    /* chart cache path */
    char *cp = chart_cache_path("/tmp/a.mp3", DIFF_NORMAL, 4, false, false);
    CHECK(cp && strstr(cp, ".chart"), "cache path generated");
    free(cp);

    printf(failures ? "\n[test] %d FAILURES\n" : "\n[test] all passed\n", failures);
    return failures ? 1 : 0;
}
