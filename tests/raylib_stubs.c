/* stubs: audio player is not exercised in this test */
#include <raylib.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* reloj virtual controlable por el test */
static double g_now = 0.0;
double GetTime(void) { return g_now; }
void stub_set_now(double t) { g_now = t; }

/* simulacion fiel del doble sub-buffer de raudio.c: el dispositivo consume
 * sub-buffers en orden alternado; UpdateAudioStream rellena los procesados */
static int g_sub_state[2] = { 1, 1 };   /* 1 = procesado (libre) */
static int g_device_sub = 0;            /* sub-buffer que esta reproduciendo */
void stub_device_reset(void) { g_sub_state[0] = g_sub_state[1] = 1; g_device_sub = 0; }
void stub_device_consume(int subs) {
    for (int k = 0; k < subs; k++) {
        g_sub_state[g_device_sub] = 1;
        g_device_sub = (g_device_sub + 1) % 2;
    }
}

void SetAudioStreamBufferSizeDefault(int size) { (void)size; }
AudioStream LoadAudioStream(unsigned int sr, unsigned int ss, unsigned int ch) {
    AudioStream s = { 0 }; (void)sr; (void)ss; (void)ch; stub_device_reset(); return s;
}
void SetAudioStreamVolume(AudioStream s, float v) { (void)s; (void)v; }
void StopAudioStream(AudioStream s) { (void)s; stub_device_reset(); }
void PlayAudioStream(AudioStream s) { (void)s; }
void PauseAudioStream(AudioStream s) { (void)s; }
void ResumeAudioStream(AudioStream s) { (void)s; }
void UpdateAudioStream(AudioStream s, const void *d, int fc) {
    (void)s; (void)d; (void)fc;
    if (g_sub_state[0] && g_sub_state[1]) { g_sub_state[0] = 0; g_device_sub = 0; return; }
    if (g_sub_state[0]) g_sub_state[0] = 0;
    else if (g_sub_state[1]) g_sub_state[1] = 0;
}
bool IsAudioStreamProcessed(AudioStream s) { (void)s; return g_sub_state[0] || g_sub_state[1]; }
bool IsAudioStreamValid(AudioStream s) { (void)s; return true; }
void UnloadAudioStream(AudioStream s) { (void)s; }
const char *GetFileName(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* input controlable por los tests (platform_input) */
static bool g_key_down[342] = { 0 };
static int g_key_queue[64] = { 0 };
static int g_key_queue_n = 0;
static int g_char_queue[64] = { 0 };
static int g_char_queue_n = 0;
void stub_key_set(int key, bool down) { g_key_down[key] = down; }
void stub_key_push(int key) { if (g_key_queue_n < 64) g_key_queue[g_key_queue_n++] = key; }
void stub_char_push(int c) { if (g_char_queue_n < 64) g_char_queue[g_char_queue_n++] = c; }
bool IsKeyDown(int key) { return key > 0 && key < 342 ? g_key_down[key] : false; }
bool IsKeyPressed(int key) { (void)key; return false; }
int GetKeyPressed(void) {
    if (g_key_queue_n == 0) return 0;
    int k = g_key_queue[0];
    for (int i = 1; i < g_key_queue_n; i++) g_key_queue[i - 1] = g_key_queue[i];
    g_key_queue_n--;
    return k;
}
int GetCharPressed(void) {
    if (g_char_queue_n == 0) return 0;
    int c = g_char_queue[0];
    for (int i = 1; i < g_char_queue_n; i++) g_char_queue[i - 1] = g_char_queue[i];
    g_char_queue_n--;
    return c;
}
