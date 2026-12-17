/* test_audio.c - WAV decode + util smoke test (no raylib needed: stubs) */
#include "../src/audio.h"
#include "../src/util.h"
#include "../src/cover.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static void put32(FILE *f, unsigned v) { fwrite(&v, 1, 4, f); }

/* helpers del stub de raylib (tests/raylib_stubs.c) */
void stub_set_now(double t);
void stub_device_reset(void);
void stub_device_consume(int subs);
static void put16(FILE *f, unsigned v) { fwrite(&v, 1, 2, f); }

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  FAIL: %s\n", msg); failures++; } \
    else printf("  ok:   %s\n", msg); \
} while (0)

/* A/B de la cadena de decodificacion con un M4A minimo a una sample rate dada:
 * el mismo archivo pasa por audio_decode (dr_mp3/dr_flac/vorbis fallan ->
 * ffmpeg) y por la referencia directa de ffmpeg; ambos deben coincidir tras
 * normalizar. Sin ffmpeg en PATH la prueba se omite (el build Android no la
 * usa). Android suele mezclar a 48000 Hz: se prueba 44100 y 48000. */
static void ab_m4a(int ar)
{
    char ruta[64], cmd[256];
    snprintf(ruta, sizeof(ruta), "/tmp/musi_test_ab_%d.m4a", ar);
    int hay_ffmpeg = 0;
    FILE *v = popen("ffmpeg -version 2>/dev/null", "r");
    if (v) { char linea[64]; hay_ffmpeg = fgets(linea, sizeof(linea), v) != NULL; pclose(v); }
    if (!hay_ffmpeg) {
        printf("  SKIP: ffmpeg no esta en PATH, A/B M4A %d Hz omitido\n", ar);
        return;
    }
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -v error -y -f lavfi -i sine=frequency=440:duration=2 "
             "-ac 2 -ar %d -c:a aac -b:a 128k %s", ar, ruta);
    int rc = system(cmd);
    char label[96];
    snprintf(label, sizeof(label), "m4a minimo generado (2s, 440 Hz, %d Hz)", ar);
    CHECK(rc == 0, label);

    snprintf(cmd, sizeof(cmd),
             "ffmpeg -v error -i %s -f s16le -acodec pcm_s16le -ac 2 -ar 44100 pipe:1",
             ruta);
    FILE *ref = popen(cmd, "r");
    size_t nref = 0, cref = 1 << 16;
    int16_t *bufref = malloc(cref);
    if (ref) {
        for (;;) {
            if (nref + 4096 > cref) { cref *= 2; bufref = realloc(bufref, cref); }
            size_t got = fread((uint8_t *)bufref + nref, 1, 4096, ref);
            if (got == 0) break;
            nref += got;
        }
        pclose(ref);
    }
    char err[256] = { 0 };
    SongData *s = audio_decode(ruta, err, sizeof(err));
    snprintf(label, sizeof(label), "m4a %d Hz decodificado por la cadena del juego", ar);
    CHECK(s != NULL, label);
    if (s && nref >= 4) {
        long nframes_ref = (long)(nref / 4);
        snprintf(label, sizeof(label), "m4a %d Hz: mismo numero de frames", ar);
        CHECK(labs(s->frame_count - nframes_ref) <= 1, label);
        /* normalizar ambos a pico 31133 como hace audio_decode */
        int16_t p1 = 0, p2 = 0;
        for (long i = 0; i < s->frame_count * 2; i++)
            if (abs(s->samples[i]) > p1) p1 = (int16_t)abs(s->samples[i]);
        for (size_t i = 0; i < nref / 2; i++)
            if (abs(bufref[i]) > p2) p2 = (int16_t)abs(bufref[i]);
        double g1 = p1 > 0 ? 31133.0 / p1 : 0, g2 = p2 > 0 ? 31133.0 / p2 : 0;
        long ncmp = s->frame_count * 2 < (long)(nref / 2)
                  ? s->frame_count * 2 : (long)(nref / 2);
        double suma = 0;
        for (long i = 0; i < ncmp; i++) {
            double a = s->samples[i] * g1, b = bufref[i] * g2;
            double d = a - b;
            suma += d * d;
        }
        double rms = sqrt(suma / ncmp);
        snprintf(label, sizeof(label),
                 "m4a %d Hz: la cadena del juego coincide con ffmpeg (rms < 300)", ar);
        CHECK(rms < 300.0, label);
        printf("  info: rms A/B %d Hz = %.1f sobre %ld muestras\n", ar, rms, ncmp);
    }
    free(bufref);
    if (s) song_data_free(s);
    remove(ruta);
}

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
    printf("[test] audio decode + util\n");

    write_test_wav("/tmp/musi_test.wav", 4);
    char err[256] = { 0 };
    SongData *s = audio_decode("/tmp/musi_test.wav", err, sizeof(err));
    CHECK(s != NULL, "wav decoded");
    if (s) {
        CHECK(s->frame_count == 44100 * 4, "frame count");
        CHECK(s->channels == 2 && s->sample_rate == 44100, "format");
        int peak = 0;
        for (long i = 0; i < s->frame_count; i++)
            if (abs(s->samples[i * 2]) > peak) peak = abs(s->samples[i * 2]);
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

    ab_m4a(44100);
    ab_m4a(48000);

    /* non-existent file must fail gracefully */
    s = audio_decode("/tmp/definitely_missing_file.wav", err, sizeof(err));
    CHECK(s == NULL, "missing file -> NULL");
    CHECK(err[0] != 0, "error message set");

    /* regression cover: M4A malformado con 'meta' como ultimo atomo (payload
     * vacio, termina en EOF): mp4_find restaba el skip de 4 bytes a un
     * remaining de 0 -> underflow de size_t -> over-read de heap */
    {
        FILE *f = fopen("/tmp/musi_bad_cover.m4a", "wb");
        if (f) {
            static const uint8_t ftyp[16] =
                { 0,0,0,16,'f','t','y','p','M','4','A',' ',0,0,0,0 };
            uint8_t fre[40] = { 0 };
            fre[3] = 40; fre[4]='f'; fre[5]='r'; fre[6]='e'; fre[7]='e';
            uint8_t moov[24] = { 0 };   /* moov(24){ udta(16){ meta(8) } } */
            moov[3] = 24; moov[4]='m'; moov[5]='o'; moov[6]='o'; moov[7]='v';
            moov[11] = 16; moov[12]='u'; moov[13]='d'; moov[14]='t'; moov[15]='a';
            moov[19] = 8; moov[20]='m'; moov[21]='e'; moov[22]='t'; moov[23]='a';
            fwrite(ftyp, 1, 16, f);
            fwrite(fre, 1, 40, f);
            fwrite(moov, 1, 24, f);
            fclose(f);
            char out[512];
            CHECK(!cover_extract_to_cache("/tmp/musi_bad_cover.m4a", out, sizeof(out)),
                  "m4a malformado (meta ultimo atomo) rechazado sin over-read");
            remove("/tmp/musi_bad_cover.m4a");
        }
    }

    /* reloj de reproduccion: referencia por flip del dispositivo + interpolacion
     * suave (regresion del escalon de +186 ms que sacaba el timing del juego) */
    {
        SongData sd = { 0 };
        sd.frame_count = 44100 * 4;
        sd.sample_rate = 44100;
        sd.samples = calloc((size_t)sd.frame_count * 2, sizeof(int16_t));
        Player pl;
        stub_set_now(0.0);
        audio_player_open(&pl, &sd);
        audio_player_play(&pl, 0.0);
        audio_player_update(&pl);
        CHECK(fabs(audio_player_time(&pl) - 0.0) < 0.19, "reloj arranca en 0");
        stub_set_now(0.09);
        CHECK(fabs(audio_player_time(&pl) - 0.09) < 0.01, "reloj continuo entre flips");
        stub_set_now(0.20);
        stub_device_consume(1);
        audio_player_update(&pl);
        CHECK(fabs(audio_player_time(&pl) - 8192.0 / 44100.0) < 0.01,
              "flip ancla la posicion real del dispositivo");
        stub_set_now(0.30);
        CHECK(fabs(audio_player_time(&pl) - (8192.0 / 44100.0 + 0.10)) < 0.01,
              "interpola en tiempo real tras el flip");
        stub_set_now(1.50);
        CHECK(audio_player_time(&pl) <= 2.0 * 8192.0 / 44100.0 + 1e-9,
              "reloj acotado si el dispositivo deja de consumir");
        audio_player_close(&pl);
        free(sd.samples);
    }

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
    BestScore top[16];
    int ntop = scores_top(top, 16);
    int a_rows = 0, a_idx = -1;
    for (int i = 0; i < ntop; i++)
        if (!strncmp(top[i].key, "/tmp/a.mp3|", 11)) { a_rows++; a_idx = i; }
    CHECK(a_rows == 1, "scores_top agrega variantes en una fila por cancion");
    CHECK(a_idx >= 0 && top[a_idx].score == 123456, "scores_top conserva la mejor marca");
    scores_record("/tmp/b.flac", DIFF_EASY, 3, 200, 50.0f, 10, 5);
    ntop = scores_top(top, 16);
    int b_rows = 0;
    for (int i = 0; i < ntop; i++)
        if (!strncmp(top[i].key, "/tmp/b.flac|", 11)) b_rows++;
    CHECK(b_rows == 1, "scores_top no duplica otras canciones");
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
