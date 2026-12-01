/* sfx.h - small UI/gameplay sound effects (CC0 assets in assets/) */
#ifndef MUSI_SFX_H
#define MUSI_SFX_H

#include <raylib.h>

typedef enum {
    SFX_CLICK = 0,
    SFX_CONFIRM,
    SFX_BACK,
    SFX_PERFECT,
    SFX_GREAT,
    SFX_GOOD,
    SFX_MISS,
    SFX_COUNT
} Sfx;

void sfx_init(void);                 /* after InitAudioDevice */
void sfx_set_master(float volume);   /* multiplicador global 0..1 */
void sfx_shutdown(void);
void sfx_play(Sfx s, float volume);  /* volume 0..1, no-op if not loaded */

#endif
