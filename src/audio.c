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

/* decodificadores nativos (cabeceras unicas, dominio publico): permiten
 * reproducir MP3/FLAC/OGG sin ffmpeg, imprescindible en Android */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wchar-subscripts"
#pragma GCC diagnostic ignored "-Wtype-limits"
/* prefijo musi_: raylib ya instancia dr_mp3 y stb_vorbis dentro de raudio.c
 * (y versiones nuevas tambien dr_flac); renombramos los nuestros para no
 * chocar en el enlace con ninguna version de raylib */
#define drflac_close                  musi_drflac_close
#define drflac_free                   musi_drflac_free
#define drflac_init_cuesheet_track_iterator musi_drflac_init_cuesheet_track_iterator
#define drflac_init_vorbis_comment_iterator musi_drflac_init_vorbis_comment_iterator
#define drflac_next_cuesheet_track    musi_drflac_next_cuesheet_track
#define drflac_next_vorbis_comment    musi_drflac_next_vorbis_comment
#define drflac_open                   musi_drflac_open
#define drflac_open_and_read_pcm_frames_f32 musi_drflac_open_and_read_pcm_frames_f32
#define drflac_open_and_read_pcm_frames_s16 musi_drflac_open_and_read_pcm_frames_s16
#define drflac_open_and_read_pcm_frames_s32 musi_drflac_open_and_read_pcm_frames_s32
#define drflac_open_file              musi_drflac_open_file
#define drflac_open_file_and_read_pcm_frames_f32 musi_drflac_open_file_and_read_pcm_frames_f32
#define drflac_open_file_and_read_pcm_frames_s16 musi_drflac_open_file_and_read_pcm_frames_s16
#define drflac_open_file_and_read_pcm_frames_s32 musi_drflac_open_file_and_read_pcm_frames_s32
#define drflac_open_file_w            musi_drflac_open_file_w
#define drflac_open_file_with_metadata musi_drflac_open_file_with_metadata
#define drflac_open_file_with_metadata_w musi_drflac_open_file_with_metadata_w
#define drflac_open_memory            musi_drflac_open_memory
#define drflac_open_memory_and_read_pcm_frames_f32 musi_drflac_open_memory_and_read_pcm_frames_f32
#define drflac_open_memory_and_read_pcm_frames_s16 musi_drflac_open_memory_and_read_pcm_frames_s16
#define drflac_open_memory_and_read_pcm_frames_s32 musi_drflac_open_memory_and_read_pcm_frames_s32
#define drflac_open_memory_with_metadata musi_drflac_open_memory_with_metadata
#define drflac_open_relaxed           musi_drflac_open_relaxed
#define drflac_open_with_metadata     musi_drflac_open_with_metadata
#define drflac_open_with_metadata_relaxed musi_drflac_open_with_metadata_relaxed
#define drflac_read_pcm_frames_f32    musi_drflac_read_pcm_frames_f32
#define drflac_read_pcm_frames_s16    musi_drflac_read_pcm_frames_s16
#define drflac_read_pcm_frames_s32    musi_drflac_read_pcm_frames_s32
#define drflac_seek_to_pcm_frame      musi_drflac_seek_to_pcm_frame
#define drflac_version                musi_drflac_version
#define drflac_version_string         musi_drflac_version_string
#define drmp3_bind_seek_table         musi_drmp3_bind_seek_table
#define drmp3_calculate_seek_points   musi_drmp3_calculate_seek_points
#define drmp3dec_decode_frame         musi_drmp3dec_decode_frame
#define drmp3dec_f32_to_s16           musi_drmp3dec_f32_to_s16
#define drmp3dec_init                 musi_drmp3dec_init
#define drmp3_free                    musi_drmp3_free
#define drmp3_get_mp3_and_pcm_frame_count musi_drmp3_get_mp3_and_pcm_frame_count
#define drmp3_get_mp3_frame_count     musi_drmp3_get_mp3_frame_count
#define drmp3_get_pcm_frame_count     musi_drmp3_get_pcm_frame_count
#define drmp3_init                    musi_drmp3_init
#define drmp3_init_file               musi_drmp3_init_file
#define drmp3_init_file_w             musi_drmp3_init_file_w
#define drmp3_init_file_with_metadata musi_drmp3_init_file_with_metadata
#define drmp3_init_file_with_metadata_w musi_drmp3_init_file_with_metadata_w
#define drmp3_init_memory             musi_drmp3_init_memory
#define drmp3_init_memory_with_metadata musi_drmp3_init_memory_with_metadata
#define drmp3_malloc                  musi_drmp3_malloc
#define drmp3_open_and_read_pcm_frames_f32 musi_drmp3_open_and_read_pcm_frames_f32
#define drmp3_open_and_read_pcm_frames_s16 musi_drmp3_open_and_read_pcm_frames_s16
#define drmp3_open_file_and_read_pcm_frames_f32 musi_drmp3_open_file_and_read_pcm_frames_f32
#define drmp3_open_file_and_read_pcm_frames_s16 musi_drmp3_open_file_and_read_pcm_frames_s16
#define drmp3_open_memory_and_read_pcm_frames_f32 musi_drmp3_open_memory_and_read_pcm_frames_f32
#define drmp3_open_memory_and_read_pcm_frames_s16 musi_drmp3_open_memory_and_read_pcm_frames_s16
#define drmp3_read_pcm_frames_f32     musi_drmp3_read_pcm_frames_f32
#define drmp3_read_pcm_frames_s16     musi_drmp3_read_pcm_frames_s16
#define drmp3_seek_to_pcm_frame       musi_drmp3_seek_to_pcm_frame
#define drmp3_uninit                  musi_drmp3_uninit
#define drmp3_version                 musi_drmp3_version
#define drmp3_version_string          musi_drmp3_version_string
#define stb_vorbis_close              musi_stb_vorbis_close
#define stb_vorbis_decode_filename    musi_stb_vorbis_decode_filename
#define stb_vorbis_decode_memory      musi_stb_vorbis_decode_memory
#define stb_vorbis_get_comment        musi_stb_vorbis_get_comment
#define stb_vorbis_get_error          musi_stb_vorbis_get_error
#define stb_vorbis_get_file_offset    musi_stb_vorbis_get_file_offset
#define stb_vorbis_get_frame_float    musi_stb_vorbis_get_frame_float
#define stb_vorbis_get_frame_short    musi_stb_vorbis_get_frame_short
#define stb_vorbis_get_frame_short_interleaved musi_stb_vorbis_get_frame_short_interleaved
#define stb_vorbis_get_info           musi_stb_vorbis_get_info
#define stb_vorbis_get_playback_sample_offset musi_stb_vorbis_get_playback_sample_offset
#define stb_vorbis_get_playback_sample_offset64 musi_stb_vorbis_get_playback_sample_offset64
#define stb_vorbis_get_sample_offset  musi_stb_vorbis_get_sample_offset
#define stb_vorbis_get_sample_offset64 musi_stb_vorbis_get_sample_offset64
#define stb_vorbis_get_samples_float  musi_stb_vorbis_get_samples_float
#define stb_vorbis_get_samples_float_interleaved musi_stb_vorbis_get_samples_float_interleaved
#define stb_vorbis_get_samples_short  musi_stb_vorbis_get_samples_short
#define stb_vorbis_get_samples_short_interleaved musi_stb_vorbis_get_samples_short_interleaved
#define stb_vorbis_open_file          musi_stb_vorbis_open_file
#define stb_vorbis_open_filename      musi_stb_vorbis_open_filename
#define stb_vorbis_open_file_section  musi_stb_vorbis_open_file_section
#define stb_vorbis_open_memory        musi_stb_vorbis_open_memory
#define stb_vorbis_seek               musi_stb_vorbis_seek
#define stb_vorbis_seek64             musi_stb_vorbis_seek64
#define stb_vorbis_seek_frame         musi_stb_vorbis_seek_frame
#define stb_vorbis_seek_frame64       musi_stb_vorbis_seek_frame64
#define stb_vorbis_seek_start         musi_stb_vorbis_seek_start
#define stb_vorbis_stream_length_in_samples musi_stb_vorbis_stream_length_in_samples
#define stb_vorbis_stream_length_in_samples64 musi_stb_vorbis_stream_length_in_samples64
#define stb_vorbis_stream_length_in_seconds musi_stb_vorbis_stream_length_in_seconds

#define DR_MP3_IMPLEMENTATION
#include "external/dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#include "external/dr_flac.h"
#define STB_VORBIS_IMPLEMENTATION
#define STB_VORBIS_NO_PUSHDATA_API
#include "external/stb_vorbis.c"
#pragma GCC diagnostic pop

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

/* variante de convert_pcm para PCM s16 ya decodificado (dr_mp3/dr_flac/ogg) */
static int16_t *convert_s16(const int16_t *src, long src_frames, int src_rate,
                            int src_ch, long *out_frames)
{
    if (!src || src_frames < 1 || src_rate < 4000 || src_ch < 1 || src_ch > 8)
        return NULL;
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
            float s0 = src[i0 * src_ch + c] / 32768.0f;
            float s1 = src[i1 * src_ch + c] / 32768.0f;
            out[i * 2 + ch] = f32_to_s16(s0 + (s1 - s0) * t);
        }
        pos += step;
    }
    *out_frames = dst_frames;
    return out;
}

static int16_t *decode_with_drmp3(const char *path, long *out_frames)
{
    drmp3 mp3;
    if (!drmp3_init_file(&mp3, path, NULL)) return NULL;
    drmp3_uint64 frames = drmp3_get_pcm_frame_count(&mp3);
    int rate = mp3.sampleRate, ch = mp3.channels;
    int16_t *buf = malloc(sizeof(int16_t) * (size_t)(frames * ch + 2));
    if (!buf) { drmp3_uninit(&mp3); return NULL; }
    drmp3_read_pcm_frames_s16(&mp3, (drmp3_uint64)frames, buf);
    drmp3_uninit(&mp3);
    int16_t *out = convert_s16(buf, (long)frames, rate, ch, out_frames);
    free(buf);
    return out;
}

static int16_t *decode_with_drflac(const char *path, long *out_frames)
{
    drflac *flac = drflac_open_file(path, NULL);
    if (!flac) return NULL;
    drflac_uint64 frames = flac->totalPCMFrameCount;
    int rate = (int)flac->sampleRate, ch = flac->channels;
    int16_t *buf = malloc(sizeof(int16_t) * (size_t)(frames * ch + 2));
    if (!buf) { drflac_close(flac); return NULL; }
    drflac_read_pcm_frames_s16(flac, frames, buf);
    drflac_close(flac);
    int16_t *out = convert_s16(buf, (long)frames, rate, ch, out_frames);
    free(buf);
    return out;
}

static int16_t *decode_with_stbvorbis(const char *path, long *out_frames)
{
    int ch = 0, rate = 0;
    short *data = NULL;
    long total = stb_vorbis_decode_filename(path, &ch, &rate, &data);
    if (total <= 0 || !data) return NULL;
    int16_t *out = convert_s16(data, total / (ch > 0 ? ch : 1), rate, ch, out_frames);
    free(data);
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

#if !defined(PLATFORM_ANDROID)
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
#endif

#if defined(PLATFORM_ANDROID)
/* Decodificador AAC/M4A con las APIs nativas del sistema (AMediaExtractor +
 * AMediaCodec del NDK): no hace falta ffmpeg. Produce s16 a la tasa nativa y
 * convert_s16 lo pasa a 44100 Hz estereo como el resto de decoders. */
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#include <fcntl.h>
#include <unistd.h>

/* crea + configura + arranca un decodificador para 'mime'. Algunos
 * dispositivos no resuelven bien el decodificador por tipo: se reintenta con
 * decodificadores software conocidos por nombre. */
static AMediaCodec *create_codec(const char *mime, AMediaFormat *fmt,
                                 char *err, int err_size)
{
    AMediaCodec *codec = AMediaCodec_createDecoderByType(mime);
    if (codec && AMediaCodec_configure(codec, fmt, NULL, NULL, 0) == AMEDIA_OK &&
        AMediaCodec_start(codec) == AMEDIA_OK)
        return codec;
    media_status_t st = AMEDIA_ERROR_UNKNOWN;
    if (codec) {
        st = AMediaCodec_configure(codec, fmt, NULL, NULL, 0);
        AMediaCodec_delete(codec);
    }
    static const char *NAMES[] = {
        "c2.android.aac.decoder", "OMX.google.aac.decoder",
        "c2.android.flac.decoder", "OMX.google.flac.decoder",
    };
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
        codec = AMediaCodec_createCodecByName(NAMES[i]);
        if (!codec) continue;
        if (AMediaCodec_configure(codec, fmt, NULL, NULL, 0) == AMEDIA_OK &&
            AMediaCodec_start(codec) == AMEDIA_OK) {
            diag_step("mediacodec: usando decodificador por nombre %s", NAMES[i]);
            return codec;
        }
        AMediaCodec_delete(codec);
    }
    snprintf(err, err_size, "El sistema no tiene decodificador para %s (estado %d)",
             mime, (int)st);
    return NULL;
}

static int16_t *decode_with_mediacodec(const char *path, long *out_frames,
                                       char *err, int err_size)
{
    *out_frames = 0;
    err[0] = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        snprintf(err, err_size, "No se pudo abrir el archivo");
        return NULL;
    }
    off_t fsize = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);

    AMediaExtractor *ex = AMediaExtractor_new();
    if (!ex || AMediaExtractor_setDataSourceFd(ex, fd, 0, fsize) != AMEDIA_OK) {
        snprintf(err, err_size, "No se pudo leer el contenedor (M4A/MP4)");
        if (ex) AMediaExtractor_delete(ex);
        close(fd);
        return NULL;
    }

    int track = -1;
    const char *mime = NULL;
    AMediaFormat *fmt = NULL;
    int ntr = AMediaExtractor_getTrackCount(ex);
    for (int i = 0; i < ntr; i++) {
        AMediaFormat *f = AMediaExtractor_getTrackFormat(ex, i);
        const char *m = NULL;
        if (f && AMediaFormat_getString(f, AMEDIAFORMAT_KEY_MIME, &m) &&
            m && strncmp(m, "audio/", 6) == 0) {
            track = i;
            mime = m;
            fmt = f;
            break;
        }
        if (f) AMediaFormat_delete(f);
    }
    if (track < 0 || !mime) {
        snprintf(err, err_size, "El archivo no tiene pista de audio");
        if (fmt) AMediaFormat_delete(fmt);
        AMediaExtractor_delete(ex);
        close(fd);
        return NULL;
    }

    /* pedir s16 explicito: algunos decodificadores (Codec2) salen en float
     * por defecto; los que no soportan la clave la ignoran */
    AMediaFormat_setInt32(fmt, "pcm-encoding", 2);

    AMediaCodec *codec = create_codec(mime, fmt, err, err_size);
    if (!codec) {
        AMediaFormat_delete(fmt);
        AMediaExtractor_delete(ex);
        close(fd);
        return NULL;
    }
    AMediaFormat_delete(fmt);
    AMediaExtractor_selectTrack(ex, track);
    diag_step("mediacodec: decodificando %s via %s", GetFileName(path), mime);

    int src_ch = 2, src_rate = 44100, pcm_enc = 2;
    size_t cap = 1 << 22;
    int16_t *acc = malloc(cap);
    size_t used = 0;
    bool eos_in = false, eos_out = false, failed = false;
    int idle = 0;
    /* trazabilidad del fallo: el error de pantalla lo detalla todo */
    long n_in = 0, n_out = 0;
    int n_fmt = 0;
    const char *why = "sin salida";

    while (!eos_out && !failed) {
        if (!eos_in) {
            ssize_t idx = AMediaCodec_dequeueInputBuffer(codec, 2000);
            if (idx >= 0) {
                size_t bufsz = 0;
                uint8_t *ib = AMediaCodec_getInputBuffer(codec, (size_t)idx, &bufsz);
                ssize_t got = ib ? AMediaExtractor_readSampleData(ex, ib, 0) : -1;
                if (got < 0) {
                    AMediaCodec_queueInputBuffer(codec, (size_t)idx, 0, 0, 0,
                                                 AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                    eos_in = true;
                } else {
                    AMediaCodec_queueInputBuffer(codec, (size_t)idx, 0, (size_t)got,
                                                 AMediaExtractor_getSampleTime(ex), 0);
                    AMediaExtractor_advance(ex);
                    n_in++;
                }
                idle = 0;
            }
        }

        AMediaCodecBufferInfo info;
        memset(&info, 0, sizeof(info));
        ssize_t oidx = AMediaCodec_dequeueOutputBuffer(codec, &info, 2000);
        if (oidx >= 0) {
            /* el primer buffer suele ser cabecera de códec (csd), no audio */
            if (info.size > 0 &&
                !(info.flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG)) {
                size_t obufsz = 0;
                uint8_t *ob = AMediaCodec_getOutputBuffer(codec, (size_t)oidx, &obufsz);
                if (!ob) {
                    snprintf(err, err_size, "Buffer de salida del decodificador no disponible");
                    failed = true;
                }
                size_t need = used + (size_t)info.size + 4096;
                if (need > cap) {
                    while (cap < need) cap <<= 1;
                    int16_t *na = realloc(acc, cap);
                    if (!na) failed = true;
                    else acc = na;
                }
                if (!failed) {
                    n_out++;
                    if (pcm_enc == 4) {
                        const float *f = (const float *)(ob + info.offset);
                        size_t nf = (size_t)info.size / 4;
                        for (size_t i = 0; i < nf; i++) {
                            float v = f[i];
                            if (v > 1.0f) v = 1.0f;
                            if (v < -1.0f) v = -1.0f;
                            acc[used / 2 + i] = (int16_t)(v * 32767.0f);
                        }
                        used += nf * 2;
                    } else {
                        memcpy((uint8_t *)acc + used, ob + info.offset, (size_t)info.size);
                        used += (size_t)info.size;
                    }
                }
            }
            AMediaCodec_releaseOutputBuffer(codec, (size_t)oidx, false);
            if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) eos_out = true;
            idle = 0;
        } else if (oidx == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
            n_fmt++;
            AMediaFormat *of = AMediaCodec_getOutputFormat(codec);
            if (of) {
                AMediaFormat_getInt32(of, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &src_ch);
                AMediaFormat_getInt32(of, AMEDIAFORMAT_KEY_SAMPLE_RATE, &src_rate);
                /* literal: la constante AMEDIAFORMAT_KEY_PCM_ENCODING solo existe desde API 28 */
                AMediaFormat_getInt32(of, "pcm-encoding", &pcm_enc);
                AMediaFormat_delete(of);
            }
            diag_step("mediacodec: salida %d Hz x %d ch (enc=%d)", src_rate, src_ch, pcm_enc);
        } else if (++idle > 5000) {
            diag_step("mediacodec: tiempo de espera agotado sin datos");
            why = "tiempo de espera agotado sin salida";
            failed = true;
        }
    }

    if (!failed && eos_out && used == 0)
        why = "el decodificador termino sin entregar audio";

    AMediaCodec_stop(codec);
    AMediaCodec_delete(codec);
    AMediaExtractor_delete(ex);
    close(fd);

    if (failed || used == 0) {
        free(acc);
        if (err[0] == 0)
            snprintf(err, err_size,
                     "Fallo el decodificador del sistema (%s): %ld muestras leidas "
                     "del archivo, %ld bloques de salida, %d cambios de formato - %s",
                     mime, n_in, n_out, n_fmt, why);
        return NULL;
    }

    long src_frames = (long)(used / (sizeof(int16_t) * (size_t)(src_ch > 0 ? src_ch : 1)));
    int16_t *out = convert_s16(acc, src_frames, src_rate, src_ch, out_frames);
    free(acc);
    diag_step("mediacodec: %ld frames nativos -> %ld frames 44100", src_frames, *out_frames);
    return out;
}
#endif

#if !defined(PLATFORM_ANDROID)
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
#endif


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
        how = "dr_mp3";
        s->samples = decode_with_drmp3(path, &frames);
    }
    if (!s->samples) {
        how = "dr_flac";
        s->samples = decode_with_drflac(path, &frames);
    }
    if (!s->samples) {
        how = "stb_vorbis";
        s->samples = decode_with_stbvorbis(path, &frames);
    }
#if defined(PLATFORM_ANDROID)
    if (!s->samples) {
        how = "mediacodec";
        s->samples = decode_with_mediacodec(path, &frames, err, err_size);
    }
#else
    if (!s->samples) {
        how = "ffmpeg";
        s->samples = decode_with_ffmpeg(path, &frames, err, err_size);
    }
#endif
    if (!s->samples) {
        free(s);
        return NULL;
    }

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
