/* main.c - Musi: juega tu propia musica */
#include "ui.h"
#include "text.h"
#include "diag.h"
#include <raylib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void print_usage(const char *prog)
{
    printf("Uso: %s [carpeta_de_musica]\n\n", prog);
    printf("Juego de ritmo para Linux: analiza tu musica (M4A, MP3, FLAC, OGG, WAV...)\n");
    printf("y genera los pasos automaticamente.\n\n");
    printf("Teclas de juego: D F J K (o flechas)\n");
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

    diag_step("antes SetConfigFlags/InitWindow");
    /* Variables de entorno para diagnosticar problemas de driver:
     *   MUSI_NO_VSYNC=1 / MUSI_NO_MSAA=1 desactivan cada hint. */
    unsigned flags = 0;
    if (!getenv("MUSI_NO_VSYNC")) flags |= FLAG_VSYNC_HINT;
    if (!getenv("MUSI_NO_MSAA"))  flags |= FLAG_MSAA_4X_HINT;
    diag_step("flags=0x%x (vsync=%d msaa=%d)", flags,
              (flags & FLAG_VSYNC_HINT) ? 1 : 0, (flags & FLAG_MSAA_4X_HINT) ? 1 : 0);
    SetConfigFlags(flags);
    InitWindow(1280, 720, "Musi - tu musica, tu ritmo");
    diag_step("tras InitWindow");

    text_init();
    diag_step("tras text_init (fuente Orbitron)");

    diag_step("antes InitAudioDevice");
    InitAudioDevice();
    diag_step("tras InitAudioDevice");

    SetTargetFPS(240);
    audio_player_init();
    diag_step("tras audio_player_init");

    App app;
    app_init(&app);
    if (argc > 1) {
        app_set_music_dir(&app, argv[1]);
        app.screen = SCR_BROWSER;
    }
    diag_step("tras app_init (pantalla titulo)");

    while (!WindowShouldClose() && app.screen != SCR_QUIT)
        app_frame(&app);

    diag_step("salida, liberando");
    app_shutdown(&app);
    CloseAudioDevice();
    CloseWindow();
    diag_shutdown();
    return 0;
}
