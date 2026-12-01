/* audio_probe.c - sonda de audio raylib, sin ventana y sin tocar raylib.
 *
 * Reproduce tonos por cada camino de la API de raylib/miniaudio, uno a uno,
 * y pregunta si se oyo. Aisla cual variable rompe el sonido en una maquina:
 *
 *   1. LoadSound          (buffer estatico, el camino mas basico)
 *   2. LoadMusicStream WAV (default de raylib: lo mismo que usa open-aurum)
 *   3. LoadMusicStream WAV + SetAudioStreamBufferSizeDefault(2048) (Musi)
 *   4. LoadAudioStream manual (default)      [camino del juego Musi]
 *   5. LoadAudioStream manual con buffer 2048
 *   6. LoadMusicStream MP3  (opcional, ruta pasada como argumento)
 *
 * Uso:  ./build/audio_probe [ruta/a/cancion.mp3]
 * Compilar:  make probe
 */

#include <raylib.h>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Reloj monotono del sistema: el reloj de raylib se congela sin ventana. */
static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void msleep(int ms)
{
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void gen_tone(short *buf, int frames, long start)
{
    for (int i = 0; i < frames; i++) {
        double t = (double)(start + i) / 44100.0;
        short v = (short)(sinf((float)(2.0 * M_PI * 440.0 * t)) * 12000.0f);
        buf[i * 2] = v;
        buf[i * 2 + 1] = v;
    }
}

static int ask(const char *name)
{
    printf("  >>> Se oyo el tono en [%s]? (s/n): ", name);
    fflush(stdout);
    int c = getchar();
    int d;
    while ((d = getchar()) != EOF && d != '\n') {}
    return (c == 's' || c == 'S');
}

static void play_seconds(double secs)
{
    double t0 = now();
    while (now() - t0 < secs) msleep(5);
}

static void step_sound(void)
{
    Sound s = LoadSound("tools/tone.wav");
    if (s.frameCount == 0) { printf("  (no cargo tools/tone.wav)\n"); return; }
    PlaySound(s);
    play_seconds(2.5);
    StopSound(s);
    UnloadSound(s);
}

static void step_music_wav(void)
{
    Music m = LoadMusicStream("tools/tone.wav");
    if (m.frameCount == 0) { printf("  (no cargo tools/tone.wav)\n"); return; }
    PlayMusicStream(m);
    double t0 = now();
    while (now() - t0 < 2.5) { UpdateMusicStream(m); msleep(5); }
    StopMusicStream(m);
    UnloadMusicStream(m);
}

static void step_music_wav_2048(void)
{
    SetAudioStreamBufferSizeDefault(2048);
    Music m = LoadMusicStream("tools/tone.wav");
    if (m.frameCount == 0) { printf("  (no cargo tools/tone.wav)\n"); return; }
    PlayMusicStream(m);
    double t0 = now();
    while (now() - t0 < 2.5) { UpdateMusicStream(m); msleep(5); }
    StopMusicStream(m);
    UnloadMusicStream(m);
    SetAudioStreamBufferSizeDefault(0);
}

static void step_rawstream(void)
{
    AudioStream st = LoadAudioStream(44100, 16, 2);
    SetAudioStreamVolume(st, 1.0f);
    PlayAudioStream(st);
    short buf[2048 * 2];
    long fed = 0;
    double t0 = now();
    while (now() - t0 < 2.5) {
        if (IsAudioStreamProcessed(st)) {
            gen_tone(buf, 2048, fed);
            UpdateAudioStream(st, buf, 2048);
            fed += 2048;
        }
        msleep(5);
    }
    StopAudioStream(st);
    UnloadAudioStream(st);
}

static void step_rawstream_2048(void)
{
    SetAudioStreamBufferSizeDefault(2048);
    AudioStream st = LoadAudioStream(44100, 16, 2);
    SetAudioStreamVolume(st, 1.0f);
    PlayAudioStream(st);
    short buf[2048 * 2];
    long fed = 0;
    double t0 = now();
    while (now() - t0 < 2.5) {
        if (IsAudioStreamProcessed(st)) {
            gen_tone(buf, 2048, fed);
            UpdateAudioStream(st, buf, 2048);
            fed += 2048;
        }
        msleep(5);
    }
    StopAudioStream(st);
    UnloadAudioStream(st);
    SetAudioStreamBufferSizeDefault(0);
}

static void step_music_mp3(const char *path)
{
    Music m = LoadMusicStream(path);
    if (m.frameCount == 0) { printf("  (no cargo %s)\n", path); return; }
    SetMusicVolume(m, 1.0f);
    PlayMusicStream(m);
    double t0 = now();
    while (now() - t0 < 2.5) { UpdateMusicStream(m); msleep(5); }
    StopMusicStream(m);
    UnloadMusicStream(m);
}

int main(int argc, char **argv)
{
    const char *mp3 = NULL;
    if (argc > 1) mp3 = argv[1];
    else {
        static const char *cands[] = {
            "extracted/assets/res/sound/0.mp3",
            "../open-aurum/extracted/assets/res/sound/0.mp3",
            "/home/ansmoun/proyectos/open-aurum/extracted/assets/res/sound/0.mp3",
            NULL
        };
        for (int i = 0; cands[i]; i++) if (FileExists(cands[i])) { mp3 = cands[i]; break; }
    }

    printf("== Sonda de audio raylib (no se modifica raylib) ==\n\n");
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        printf("InitAudioDevice fallo: no hay dispositivo de audio disponible.\n");
        return 1;
    }
    SetMasterVolume(1.0f);
    printf("Dispositivo listo (ver arriba el Backend que eligio miniaudio).\n");
    if (mp3) printf("MP3 de prueba: %s\n", mp3);
    else printf("(sin mp3 de prueba: pasa la ruta como argumento para los pasos MP3)\n");

    int r[6] = { 0 };
    printf("\n=== paso 1/6: LoadSound (buffer estatico) ===\n");
    step_sound();
    r[0] = ask("1 LoadSound");

    printf("\n=== paso 2/6: LoadMusicStream WAV (default de raylib) ===\n");
    step_music_wav();
    r[1] = ask("2 Music WAV");

    printf("\n=== paso 3/6: LoadMusicStream WAV + BufferSizeDefault(2048) ===\n");
    step_music_wav_2048();
    r[2] = ask("3 Music WAV 2048");

    printf("\n=== paso 4/6: LoadAudioStream manual (default) ===\n");
    step_rawstream();
    r[3] = ask("4 Stream manual");

    printf("\n=== paso 5/6: LoadAudioStream manual + BufferSizeDefault(2048) ===\n");
    step_rawstream_2048();
    r[4] = ask("5 Stream manual 2048");

    if (mp3) {
        printf("\n=== paso 6/6: LoadMusicStream MP3 (camino open-aurum) ===\n");
        step_music_mp3(mp3);
        r[5] = ask("6 Music MP3");
    } else {
        printf("\n=== paso 6/6 omitido (no hay mp3) ===\n");
    }

    printf("\n== RESULTADO ==\n");
    const char *names[6] = { "1 LoadSound", "2 Music WAV", "3 Music WAV+2048",
                             "4 Stream manual", "5 Stream manual+2048", "6 Music MP3" };
    for (int i = 0; i < 6; i++) printf("  %-22s %s\n", names[i], r[i] ? "SUENO" : "mudo");

    printf("\n== LECTURA ==\n");
    if (!r[0])
        printf("El camino mas basico de raylib es mudo: miniaudio no entrega audio\n"
               "en esta maquina (backend roto). El juego no puede arreglarlo desde\n"
               "dentro; hay que reparar el servidor de sonido del sistema o hacer\n"
               "que miniaudio use otro backend.\n");
    else if (r[0] && r[1] && !r[2])
        printf("SetAudioStreamBufferSizeDefault(2048) es el culpable: lo quitamos\n"
               "del juego y listo.\n");
    else if (r[1] && r[2] && r[3] && r[4])
        printf("Todos los caminos suenan: el fallo estaria en la interaccion con\n"
               "la ventana/render del juego; compara con estos resultados.\n");
    else
        printf("Combina los resultados de arriba para identificar el camino roto.\n");

    CloseAudioDevice();
    return 0;
}
