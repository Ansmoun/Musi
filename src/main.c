/* main.c - Musi: juega tu propia musica */
#include "ui.h"
#include "text.h"
#include "sfx.h"
#include "diag.h"
#include "platform_input.h"
#include <raylib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

#if defined(PLATFORM_ANDROID)
#include <android_native_app_glue.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
struct android_app *GetAndroidApp(void);

/* registro de crash nativo: al recibir una señal fatal se anexa la señal y
 * su direccion al log; MainActivity lo publica en Descargas al proximo
 * arranque junto al log de pasos, para depurar sin adb */
static char g_crash_log[512] = { 0 };

static void crash_handler(int sig, siginfo_t *info, void *ucontext)
{
    (void)ucontext;
    if (g_crash_log[0]) {
        int fd = open(g_crash_log, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd >= 0) {
            char head[160];
            int n = snprintf(head, sizeof(head),
                             "[nativo] senal %d en addr=%p\n", sig,
                             info ? info->si_addr : NULL);
            (void)!write(fd, head, (size_t)n);
            close(fd);
        }
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void install_crash_handlers(void)
{
    const char *ext = getenv("MUSI_MUSIC_DIR");
    if (ext && *ext)
        snprintf(g_crash_log, sizeof(g_crash_log), "%s/musi-crash.log", ext);
    else {
        const char *home = getenv("HOME");
        if (home && *home)
            snprintf(g_crash_log, sizeof(g_crash_log), "%s/musi-crash.log", home);
        else return;
    }
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO;
    const int sigs[] = { SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE };
    for (unsigned i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++)
        sigaction(sigs[i], &sa, NULL);
    diag_step("android: crash log en %s", g_crash_log);
}

/* en Android no hay HOME/TMPDIR: derivarlos de la activity para que config,
 * cache y temporales caigan en el almacenamiento privado de la app */
static void android_env_setup(void)
{
    struct android_app *aapp = GetAndroidApp();
    if (!aapp || !aapp->activity) return;
    const char *internal = aapp->activity->internalDataPath;
    const char *external = aapp->activity->externalDataPath;
    if (internal && *internal) {
        setenv("HOME", internal, 1);
        setenv("TMPDIR", internal, 1);
    }
    if (external && *external) setenv("MUSI_MUSIC_DIR", external, 1);
    diag_step("android: internal=%s external=%s",
              internal && *internal ? internal : "(nulo)",
              external && *external ? external : "(nulo)");
}
#endif

static void print_usage(const char *prog)
{
    printf("Uso: %s [carpeta_de_musica]\n\n", prog);
    printf("Juego de ritmo para Linux: analiza tu musica (M4A, MP3, FLAC, OGG, WAV...)\n");
    printf("y genera los pasos automaticamente.\n\n");
    printf("Modos de teclas: 3K = D F J, 4K = D F J K, 5K = D F ESPACIO J K (o flechas)\n");
    printf("Dependencia opcional: ffmpeg (necesario para M4A/MP3/FLAC/OGG)\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
        print_usage(argv[0]);
        return 0;
    }

    diag_init();
    srand((unsigned)time(NULL));
#if defined(PLATFORM_ANDROID)
    android_env_setup();
    install_crash_handlers();
#endif

    /* MUSI_TONE=1: prueba aislada del motor de audio (tono 440 Hz, 3 s). */
    if (getenv("MUSI_TONE")) {
        diag_step("prueba de tono: InitAudioDevice + AudioStream 44100/s16/2");
        InitAudioDevice();
        SetAudioStreamBufferSizeDefault(2048);
        AudioStream st = LoadAudioStream(44100, 16, 2);
        SetAudioStreamVolume(st, 1.0f);
        PlayAudioStream(st);
        short buf[2048 * 2];
        double t0 = GetTime();
        int processed = 0;
        while (GetTime() - t0 < 3.0) {
            if (IsAudioStreamProcessed(st)) {
                for (int i = 0; i < 2048; i++) {
                    double t = (double)(processed * 2048 + i) / 44100.0;
                    short v = (short)(sinf((float)(2.0 * M_PI * 440.0 * t)) * 12000.0f);
                    buf[i * 2] = v; buf[i * 2 + 1] = v;
                }
                UpdateAudioStream(st, buf, 2048);
                processed++;
            }
        }
        diag_step("prueba de tono: %d bloques de 2048 escritos en 3s (esperado ~64)", processed);
        StopAudioStream(st);
        UnloadAudioStream(st);
        CloseAudioDevice();
        diag_shutdown();
        return processed > 50 ? 0 : 3;
    }

    diag_step("antes SetConfigFlags/InitWindow");
    /* Sin MSAA: el visual multisample rompe la creacion de ventana en
     * varias GPU antiguas. Escapes de diagnostico en runtime:
     *   MUSI_NO_VSYNC=1 desactiva el hint de vsync. */
    unsigned flags = 0;
    if (!getenv("MUSI_NO_VSYNC")) flags |= FLAG_VSYNC_HINT;
    diag_step("flags=0x%x (vsync=%d)", flags, (flags & FLAG_VSYNC_HINT) ? 1 : 0);
    SetConfigFlags(flags);
#if defined(PLATFORM_ANDROID)
    /* 0x0: usar la resolucion nativa completa del panel; la UI se dibuja en
     * un lienzo virtual 720xH (ui.c) y se escala sin barras negras */
    InitWindow(0, 0, "Musi");
#else
    InitWindow(1280, 720, "Musi - tu musica, tu ritmo");
#endif
    /* ESC lo gestiona cada pantalla (atras/pausa); nunca cierra el programa */
    SetExitKey(KEY_NULL);
    diag_step("tras InitWindow");

    text_init();
    diag_step("tras text_init (fuente Orbitron)");

    diag_step("antes InitAudioDevice");
    InitAudioDevice();
    SetMasterVolume(1.0f);
    diag_step("tras InitAudioDevice (master=1.0)");

    SetTargetFPS(240);
    audio_player_init();
    sfx_init();
    diag_step("tras audio_player_init");

    App app;
    app_init(&app);
    if (argc > 1) {
        app_set_music_dir(&app, argv[1]);
        app.screen = SCR_BROWSER;
    }
    /* MUSI_SCREEN=titulo|browser|opciones|juego: pantalla inicial (diagnostico) */
    const char *fs = getenv("MUSI_SCREEN");
    if (fs) {
        if (!strcmp(fs, "titulo"))  app.screen = SCR_TITLE;
        if (!strcmp(fs, "browser")) app.screen = SCR_BROWSER;
        if (!strcmp(fs, "cancion")) {
            if (app.song_count > 0)
                snprintf(app.current_song, sizeof(app.current_song), "%s", app.songs[0]);
            app.screen = SCR_SONGINFO;
        }
        if (!strcmp(fs, "opciones")) app.screen = SCR_OPTIONS;
        if (!strcmp(fs, "juego") && app.song_count > 0) {
            snprintf(app.current_song, sizeof(app.current_song), "%s", app.songs[0]);
            app.screen = SCR_ANALYZE;
            app.analyze_started = false;
        }
    }
    diag_step("tras app_init (pantalla titulo)");

    /* MUSI_SHOT=/ruta.png: captura el frame a los 2s (diagnostico visual). */
    const char *shot = getenv("MUSI_SHOT");
    bool shot_done = !shot;
    double shot_delay = 2.0;
    const char *sd = getenv("MUSI_SHOT_DELAY");
    if (sd) {
        double v = atof(sd);
        if (v > 0) shot_delay = v;
    }
    double shot_at = GetTime() + shot_delay;

    /* MUSI_FRAME_LOG=1: registrar todo frame que tarde mas de 50 ms
     * (medicion A/B de bloqueos del hilo principal, p.ej. analisis) */
    bool frame_log = getenv("MUSI_FRAME_LOG") != NULL;
    double last_frame = GetTime();

    while (!WindowShouldClose() && app.screen != SCR_QUIT) {
        BeginDrawing();
        app_frame(&app);
        EndDrawing();
        input_diag_frame();
        if (!shot_done && GetTime() >= shot_at) {
            TakeScreenshot(shot);
            diag_step("captura guardada en %s", shot);
            shot_done = true;
        }
        if (frame_log) {
            double now = GetTime();
            double dt = now - last_frame;
            last_frame = now;
            if (dt > 0.05)
                diag_step("frame: pico %.0f ms", dt * 1000.0);
        }
    }

    diag_step("salida, liberando");
    app_shutdown(&app);
    sfx_shutdown();
    CloseAudioDevice();
    CloseWindow();
    diag_shutdown();
    return 0;
}
