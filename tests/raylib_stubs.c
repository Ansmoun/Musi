/* stubs: audio player is not exercised in this test */
#include <raylib.h>
#include <stdlib.h>
#include <string.h>
void SetAudioStreamBufferSizeDefault(int size) { (void)size; }
AudioStream LoadAudioStream(unsigned int sr, unsigned int ss, unsigned int ch) {
    AudioStream s = { 0 }; (void)sr; (void)ss; (void)ch; return s;
}
void SetAudioStreamVolume(AudioStream s, float v) { (void)s; (void)v; }
void StopAudioStream(AudioStream s) { (void)s; }
void PlayAudioStream(AudioStream s) { (void)s; }
void PauseAudioStream(AudioStream s) { (void)s; }
void ResumeAudioStream(AudioStream s) { (void)s; }
void UpdateAudioStream(AudioStream s, const void *d, int fc) { (void)s; (void)d; (void)fc; }
bool IsAudioStreamProcessed(AudioStream s) { (void)s; return false; }
bool IsAudioStreamValid(AudioStream s) { (void)s; return true; }
void UnloadAudioStream(AudioStream s) { (void)s; }
const char *GetFileName(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}
