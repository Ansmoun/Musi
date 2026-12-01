/* main.c - Musi: juega tu propia musica */
#include "ui.h"
#include "text.h"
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

    srand((unsigned)time(NULL));
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 720, "Musi - tu musica, tu ritmo");
    text_init();
    InitAudioDevice();
    SetTargetFPS(240);
    audio_player_init();

    App app;
    app_init(&app);
    if (argc > 1) {
        app_set_music_dir(&app, argv[1]);
        app.screen = SCR_BROWSER;
    }

    while (!WindowShouldClose() && app.screen != SCR_QUIT)
        app_frame(&app);

    app_shutdown(&app);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
