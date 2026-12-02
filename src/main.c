/* main.c - Musi: juega tu propia musica */
#include "ui.h"
#include "text.h"
#include "sfx.h"
#include "diag.h"
#include <raylib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

#if defined(PLATFORM_ANDROID)
#include <android_native_app_glue.h>
#include <jni.h>
struct android_app *GetAndroidApp(void);

/* pide el permiso de lectura de audio en runtime: sin el, Android 10+ con
 * almacenamiento escalonado no deja leer la carpeta Music del sistema */
static void android_request_audio_permission(void)
{
    struct android_app *aapp = GetAndroidApp();
    if (!aapp || !aapp->activity) return;

    JavaVM *vm = aapp->activity->vm;
    JNIEnv *env = NULL;
    bool attached = false;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) {
        if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) return;
        attached = true;
    }

    const char *perm = "android.permission.READ_EXTERNAL_STORAGE";
    jclass ver = (*env)->FindClass(env, "android/os/Build$VERSION");
    if (ver) {
        jfieldID fid = (*env)->GetStaticFieldID(env, ver, "SDK_INT", "I");
        if (fid && (*env)->GetStaticIntField(env, ver, fid) >= 33)
            perm = "android.permission.READ_MEDIA_AUDIO";
    }

    jobject activity = aapp->activity->clazz;
    bool granted = false;
    jclass ctx = (*env)->FindClass(env, "android/content/Context");
    jmethodID chk = ctx ? (*env)->GetMethodID(env, ctx, "checkSelfPermission",
                                              "(Ljava/lang/String;)I") : NULL;
    if (chk && (*env)->CallIntMethod(env, activity, chk,
                                     (*env)->NewStringUTF(env, perm)) == 0)
        granted = true;

    if (!granted) {
        jclass act = (*env)->FindClass(env, "android/app/Activity");
        jmethodID req = act ? (*env)->GetMethodID(env, act, "requestPermissions",
                                                  "([Ljava/lang/String;I)V") : NULL;
        if (req) {
            jclass scls = (*env)->FindClass(env, "java/lang/String");
            jobjectArray arr = (*env)->NewObjectArray(env, 1, scls,
                                                      (*env)->NewStringUTF(env, perm));
            (*env)->CallVoidMethod(env, activity, req, arr, 1);
            diag_step("android: pedido permiso %s", perm);
        } else {
            diag_step("android: requestPermissions no disponible");
        }
    } else {
        diag_step("android: permiso ya concedido: %s", perm);
    }

    if (attached) (*vm)->DetachCurrentThread(vm);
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
    android_request_audio_permission();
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
    InitWindow(720, 1280, "Musi");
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

    while (!WindowShouldClose() && app.screen != SCR_QUIT) {
        BeginDrawing();
        app_frame(&app);
        EndDrawing();
        if (!shot_done && GetTime() >= shot_at) {
            TakeScreenshot(shot);
            diag_step("captura guardada en %s", shot);
            shot_done = true;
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
