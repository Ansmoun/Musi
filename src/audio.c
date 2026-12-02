/* audio.c - decoding + streaming playback */
#include "audio.h"
#include "diag.h"
#include "util.h"
#include <raylib.h>

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* buffer grande: en equipos lentos (Celeron 847) un frame trabado de ~100 ms
 * agotaba el buffer de 2048 frames (~46 ms) y el audio se cortaba */
#define STREAM_BUFFER_FRAMES 8192
/* cada UpdateAudioStream no puede exceder el buffer del stream:
 * raylib rechaza la escritura completa y no entra audio */
#define FEED_FRAMES          STREAM_BUFFER_FRAMES

/* ------------------------------ WAV parsing ------------------------------ */

static unsigned read_u32le(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
static unsigned read_u16le(const uint8_t *p) { return p[0] | (p[1] << 8); }

static int16_t f32_to_s16(float v)
{
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return (int16_t)(v * 32767.0f);
}

static float pcm_get_sample(const uint8_t *p, int fmt, int bits)
{
    if (fmt == 3 && bits == 32) return *(const float *)p;
    if (fmt == 1 && bits == 16) return *(const int16_t *)p / 32768.0f;
    if (fmt == 1 && bits == 24) {
        int v = p[0] | (p[1] << 8) | (p[2] << 16);
        if (v & 0x800000) v |= ~0xFFFFFF;
        return v / 8388608.0f;
    }
    if (fmt == 1 && bits == 8)  return (*(const int8_t *)p) / 128.0f;
    if (fmt == 1 && bits == 32) return *(const int32_t *)p / 2147483648.0f;
    return 0.0f;
}

/* Convert arbitrary PCM data to interleaved stereo s16 at 44100 Hz. */
static int16_t *convert_pcm(const uint8_t *data, long bytes, int src_rate, int src_ch,
                            int fmt, int bits, long *out_frames)
{
    int bps = bits / 8; /* bytes per sample */
    if (bps < 1) return NULL;
    long src_frames = bytes / (bps * src_ch);
    if (src_frames <= 0) return NULL;

    const long dst_rate = 44100;
    long dst_frames = (long)((double)src_frames * dst_rate / src_rate);
    if (dst_frames < 1) return NULL;
    int16_t *out = malloc(sizeof(int16_t) * dst_frames * 2);
    if (!out) return NULL;

    double step = (double)src_rate / dst_rate;
    double pos = 0.0;
    for (long i = 0; i < dst_frames; i++) {
        long i0 = (long)pos;
        if (i0 >= src_frames) i0 = src_frames - 1;
        long i1 = i0 + 1 < src_frames ? i0 + 1 : i0;
        float t = (float)(pos - i0);
        for (int ch = 0; ch < 2; ch++) {
            int c = ch < src_ch ? ch : src_ch - 1;
            float s0 = pcm_get_sample(data + ((long)(i0 * src_ch) + c) * bps, fmt, bits);
            float s1 = pcm_get_sample(data + ((long)(i1 * src_ch) + c) * bps, fmt, bits);
            out[i * 2 + ch] = f32_to_s16(s0 + (s1 - s0) * t);
        }
        pos += step;
    }
    *out_frames = dst_frames;
    return out;
}

static int16_t *load_wav_memory(const uint8_t *data, long size, long *out_frames, int *out_rate)
{
    if (size < 44 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0)
        return NULL;
    long pos = 12;
    int fmt = -1, bits = 0, channels = 0, rate = 0;
    const uint8_t *samples = NULL;
    long sample_bytes = 0;
    while (pos + 8 <= size) {
        unsigned cid   = read_u32le(data + pos);
        unsigned clen  = read_u32le(data + pos + 4);
        long body = pos + 8;
        if (body + clen > size) clen = size - body;
        if (cid == 0x20746D66) { /* "fmt " */
            fmt      = read_u16le(data + body);
            channels = read_u16le(data + body + 2);
            rate     = (int)read_u32le(data + body + 4);
            bits     = read_u16le(data + body + 14);
            if (fmt == 0xFFFE && clen >= 40) { /* extensible */
                unsigned sub = read_u16le(data + body + 24);
                if (sub == 1 || sub == 3) fmt = (int)sub;
            }
        } else if (cid == 0x61746164) { /* "data" */
            samples = data + body;
            sample_bytes = clen;
        }
        pos = body + clen + (clen & 1);
    }
    if (fmt < 0 || !samples || channels < 1 || channels > 8 || rate < 4000) return NULL;
    /* solo PCM aceptable; a-law/mu-law/etc. caen al decoder ffmpeg */
    if (fmt == 1 && bits != 8 && bits != 16 && bits != 24 && bits != 32) return NULL;
    if (fmt == 3 && bits != 32) return NULL;
    if (fmt != 1 && fmt != 3) return NULL;
    int16_t *out = convert_pcm(samples, sample_bytes, rate, channels, fmt, bits, out_frames);
    if (out) *out_rate = 44100;
    return out;
}

static uint8_t *read_entire_file(const char *path, long *out_size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0) { fclose(f); return NULL; }
    uint8_t *buf = malloc(size);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, size, f);
    fclose(f);
    if ((long)got != size) { free(buf); return NULL; }
    *out_size = size;
    return buf;
}

/* Escape a path for single-quoted shell use. */
static char *shell_quote(const char *s)
{
    size_t n = strlen(s);
    char *q = malloc(n * 4 + 3);
    char *w = q;
    *w++ = '\'';
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\'') { *w++ = '\''; *w++ = '\\'; *w++ = '\''; *w++ = '\''; }
        else *w++ = s[i];
    }
    *w++ = '\'';
    *w = 0;
    return q;
}

/* Decode non-WAV formats through ffmpeg, reading raw s16le stereo from its stdout. */
static int16_t *decode_with_ffmpeg(const char *path, long *out_frames, char *err, int err_size)
{
    char *quoted = shell_quote(path);
    char *errfile = make_temp_path("musi-ffmpeg");
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -v error -nostats -i %s -ac 2 -ar 44100 -f s16le pipe:1 2>%s",
             quoted, errfile);
    free(quoted);

    FILE *p = popen(cmd, "r");
    if (!p) {
        snprintf(err, err_size, "No se pudo ejecutar ffmpeg");
        return NULL;
    }
    size_t cap = 1 << 22, len = 0;
    uint8_t *buf = malloc(cap);
    for (;;) {
        if (len + 65536 > cap) { cap *= 2; buf = realloc(buf, cap); }
        size_t got = fread(buf + len, 1, 65536, p);
        if (got == 0) break;
        len += got;
    }
    int rc = pclose(p);
    if (len == 0) {
        char why[256] = { 0 };
        FILE *ef = fopen(errfile, "r");
        if (ef) {
            char line[256] = { 0 }, last[256] = { 0 };
            while (fgets(line, sizeof(line), ef)) snprintf(last, sizeof(last), "%s", line);
            fclose(ef);
            last[strcspn(last, "\n")] = 0;
            snprintf(why, sizeof(why), ": %.120s", last);
        }
        unlink(errfile);
        free(buf);
        snprintf(err, err_size,
                 "ffmpeg no pudo decodificar este archivo (o no esta instalado)%s. "
                 "Instalalo con: sudo xbps-install ffmpeg", why);
        return NULL;
    }
    unlink(errfile);
    if (rc != 0)
        diag_step("ffmpeg aviso: estado de salida %d con %zu bytes decodificados", rc, len);
    *out_frames = (long)(len / 4);
    return (int16_t *)buf;
}

SongData *audio_decode(const char *path, char *err, int err_size)
{
    SongData *s = calloc(1, sizeof(SongData));
    long frames = 0;
    long size = 0;
    uint8_t *raw = read_entire_file(path, &size);
    int rate = 0;
    const char *how = "wav";
    if (raw) {
        s->samples = load_wav_memory(raw, size, &frames, &rate);
        free(raw);
    }
    if (!s->samples) {
        how = "ffmpeg";
        s->samples = decode_with_ffmpeg(path, &frames, err, err_size);
    }
    if (!s->samples) { free(s); return NULL; }

    /* normalizar a pico 0.95: pistas poco voluminosas quedan casi sin
     * notas (umbral de flujo espectral) y casi inaudibles */
    long n = frames * 2;
    int16_t peak = 0;
    for (long i = 0; i < n; i++) {
        int16_t v = s->samples[i];
        if (v < 0) v = (int16_t)(-v);
        if (v > peak) peak = v;
    }
    if (peak > 0 && peak < 31133) {
        float g = 31133.0f / (float)peak;
        for (long i = 0; i < n; i++) {
            int v = (int)((float)s->samples[i] * g);
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            s->samples[i] = (int16_t)v;
        }
    }

    s->frame_count = frames;
    s->sample_rate = 44100;
    s->channels = 2;
    diag_step("decode ok: %s | %.1fs (%ld frames) via %s, pico pre-normalizado %d/32767",
              GetFileName(path), (double)frames / 44100.0, frames, how, peak);
    return s;
}

void song_data_free(SongData *s)
{
    if (!s) return;
    free(s->samples);
    free(s);
}

/* Mono float view for the analyzer. */
float *song_data_mono_float(const SongData *s)
{
    float *m = malloc(sizeof(float) * s->frame_count);
    if (!m) return NULL;
    for (long i = 0; i < s->frame_count; i++)
        m[i] = (s->samples[i * 2] + s->samples[i * 2 + 1]) * (1.0f / 65536.0f);
    return m;
}

/* ------------------------------ playback ------------------------------ */

void audio_player_init(void)
{
    SetAudioStreamBufferSizeDefault(STREAM_BUFFER_FRAMES);
}

void audio_player_open(Player *p, SongData *song)
{
    memset(p, 0, sizeof(*p));
    p->song = song;
    p->volume = 0.8f;
    p->stream = malloc(sizeof(AudioStream));
    *(AudioStream *)p->stream = LoadAudioStream(44100, 16, 2);
    SetAudioStreamVolume(*(AudioStream *)p->stream, p->volume);
    AudioStream *st = (AudioStream *)p->stream;
    if (!IsAudioStreamValid(*st) || st->buffer == NULL)
        diag_step("AVISO: LoadAudioStream devolvio un stream invalido");
}

void audio_player_play(Player *p, double start_seconds)
{
    AudioStream *st = p->stream;
    diag_step("play: inicio en %.1fs, volumen=%.2f", start_seconds, p->volume);
    StopAudioStream(*st);
    long start_frame = (long)(start_seconds * p->song->sample_rate);
    if (start_frame < 0) start_frame = 0;
    if (start_frame > p->song->frame_count) start_frame = p->song->frame_count;
    p->cursor = start_frame;
    p->submitted = 0;
    p->base_time = start_seconds;
    p->play_pos = start_seconds;
    p->flip_wall = GetTime();
    p->playing = true;
    p->finished = false;
    PlayAudioStream(*st);
}

void audio_player_pause(Player *p)
{
    if (!p->playing) return;
    /* congelar la interpolacion en la posicion actual para que el reloj
     * no avance mientras el dispositivo esta en pausa */
    double now = GetTime();
    double el = now - p->flip_wall;
    double cap = (double)STREAM_BUFFER_FRAMES / p->song->sample_rate;
    if (el > cap) el = cap;
    if (el < 0) el = 0;
    p->play_pos += el;
    p->flip_wall = now;
    PauseAudioStream(*(AudioStream *)p->stream);
    p->playing = false;
}

void audio_player_resume(Player *p)
{
    if (!p->playing && !p->finished) {
        p->flip_wall = GetTime();
        ResumeAudioStream(*(AudioStream *)p->stream);
        p->playing = true;
    }
}
void audio_player_stop(Player *p) { StopAudioStream(*(AudioStream *)p->stream); p->playing = false; }

void audio_player_update(Player *p)
{
    if (!p->playing || p->finished) return;
    AudioStream *st = p->stream;
    static int no_feed = 0;
    int fed = 0;
    while (IsAudioStreamProcessed(*st)) {
        long remaining = p->song->frame_count - p->cursor;
        if (remaining <= 0) {
            /* todo alimentado y el ultimo bloque ya se consumio */
            p->finished = true;
            break;
        }
        long chunk = remaining < FEED_FRAMES ? remaining : FEED_FRAMES;
        UpdateAudioStream(*st, p->song->samples + p->cursor * 2, (int)chunk);
        p->cursor += chunk;
        p->submitted += chunk;
        fed++;
        if (chunk < FEED_FRAMES) break;
    }
    if (fed > 0) {
        /* referencia EXACTA de reproduccion: raylib marca un sub-buffer como
         * procesado justo cuando el dispositivo termino de consumirlo y (tras
         * rellenar) retoma desde el principio del sub-buffer mas viejo; en ese
         * instante hay exactamente 2 sub-buffers completos en cola. */
        p->play_pos = p->base_time
                    + (double)(p->submitted - 2 * (long)STREAM_BUFFER_FRAMES)
                      / p->song->sample_rate;
        if (p->play_pos < p->base_time) p->play_pos = p->base_time;
        p->flip_wall = GetTime();
        no_feed = 0;
    } else if (!p->finished && ++no_feed == 60) {
        diag_step("playback: el dispositivo lleva 1s sin consumir el stream ¿backend vivo?");
    }
}

/* posicion de REPRODUCCION: referencia de flip + interpolacion en tiempo real,
 * acotada a un bloque (si el dispositivo se detiene, el reloj se detiene con
 * el). El esquema anterior usaba el cursor de escritura: escalon de +186 ms
 * cada 186 ms que obligaba al reloj del juego a correderas visibles y sacaba
 * el timing de golpe hasta 90 ms. */
double audio_player_time(const Player *p)
{
    double sub_time = (double)STREAM_BUFFER_FRAMES / p->song->sample_rate;
    double t = p->play_pos + (GetTime() - p->flip_wall);
    if (t > p->play_pos + sub_time) t = p->play_pos + sub_time;
    if (t < p->play_pos) t = p->play_pos;
    double end = (double)p->song->frame_count / p->song->sample_rate;
    if (t > end) t = end;
    return t;
}

void audio_player_set_volume(Player *p, float vol)
{
    p->volume = vol;
    SetAudioStreamVolume(*(AudioStream *)p->stream, vol);
    if (vol <= 0.001f)
        diag_step("AVISO: volumen 0 configurado, no habra sonido (revisar ~/.config/musi/config.ini)");
}

void audio_player_close(Player *p)
{
    if (!p->stream) return;
    AudioStream *st = p->stream;
    StopAudioStream(*st);
    UnloadAudioStream(*st);
    free(st);
    p->stream = NULL;
}
