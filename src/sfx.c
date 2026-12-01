/* sfx.c - small UI/gameplay sound effects (CC0 assets in assets/) */
#include "sfx.h"

#include <string.h>

static const char *SFX_FILE[SFX_COUNT] = {
    [SFX_CLICK]   = "assets/sfx_click.ogg",
    [SFX_CONFIRM] = "assets/sfx_confirm.ogg",
    [SFX_BACK]    = "assets/sfx_back.ogg",
    [SFX_PERFECT] = "assets/sfx_perfect.ogg",
    [SFX_GREAT]   = "assets/sfx_great.ogg",
    [SFX_GOOD]    = "assets/sfx_good.ogg",
    [SFX_MISS]    = "assets/sfx_miss.ogg",
};

static Sound g_sfx[SFX_COUNT];
static bool g_loaded[SFX_COUNT];
static bool g_inited = false;
static float g_master = 0.8f;

void sfx_set_master(float volume)
{
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    g_master = volume;
}

void sfx_init(void)
{
    if (g_inited) return;
    g_inited = true;
    for (int i = 0; i < SFX_COUNT; i++) {
        if (!FileExists(SFX_FILE[i])) continue;
        g_sfx[i] = LoadSound(SFX_FILE[i]);
        g_loaded[i] = g_sfx[i].frameCount > 0;
    }
}

void sfx_shutdown(void)
{
    for (int i = 0; i < SFX_COUNT; i++) {
        if (g_loaded[i]) UnloadSound(g_sfx[i]);
        g_loaded[i] = false;
    }
    g_inited = false;
}

void sfx_play(Sfx s, float volume)
{
    if (s < 0 || s >= SFX_COUNT) return;
    if (!g_loaded[s]) return;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    SetSoundVolume(g_sfx[s], volume * g_master);
    PlaySound(g_sfx[s]);
}
