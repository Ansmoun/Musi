/* audio.h - decoding (WAV native, ffmpeg for the rest) + streaming playback */
#ifndef MUSI_AUDIO_H
#define MUSI_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int16_t *samples;      /* interleaved stereo, 44100 Hz */
    long     frame_count;  /* stereo frames */
    int      sample_rate;
    int      channels;
} SongData;

/* Decode any supported file. Uses the native WAV parser when possible,
 * otherwise pipes through ffmpeg (required for M4A/AAC, MP3, FLAC, OGG...).
 * Returns NULL and fills err (256 bytes) on failure. */
SongData *audio_decode(const char *path, char *err, int err_size);
void      song_data_free(SongData *s);

typedef struct {
    SongData *song;
    void     *stream;      /* AudioStream, kept opaque */
    long      cursor;      /* next frame to submit */
    long      submitted;   /* frames handed to the mixer */
    double    base_time;   /* song position when playback (re)started */
    double    play_pos;    /* posicion de REPRODUCCION en el ultimo flip del dispositivo */
    double    flip_wall;   /* instante (GetTime) de esa referencia */
    float     volume;
    bool      playing;
    bool      finished;
} Player;

void  audio_player_init(void);                    /* SetAudioStreamBufferSizeDefault */
void  audio_player_open(Player *p, SongData *s);
void  audio_player_play(Player *p, double start_seconds);
void  audio_player_pause(Player *p);
void  audio_player_resume(Player *p);
void  audio_player_stop(Player *p);
/* call once per frame; advances the mixer feed */
void  audio_player_update(Player *p);
/* song position in seconds (sample-accurate, compensated for buffer latency) */
double audio_player_time(const Player *p);
void  audio_player_set_volume(Player *p, float vol);
void  audio_player_close(Player *p);

float *song_data_mono_float(const SongData *s);

#endif
