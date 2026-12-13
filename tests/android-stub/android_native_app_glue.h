/* Stubs SOLO de compilacion (android-check): parte de native_app_glue que
 * usa src/platform_input.c. No implementan nada. */
#ifndef MUSI_STUB_APP_GLUE_H
#define MUSI_STUB_APP_GLUE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct ANativeActivity ANativeActivity;

enum { ANATIVEACTIVITY_SHOW_SOFT_INPUT_FORCED = 2 };
enum { ANATIVEACTIVITY_HIDE_SOFT_INPUT_NOT_ALWAYS = 2 };

struct ANativeActivity {
    void *internalDataPath;
    void *externalDataPath;
    void (*showSoftInput)(ANativeActivity *activity, uint32_t flags);
    void (*hideSoftInput)(ANativeActivity *activity, uint32_t flags);
};

struct android_app {
    ANativeActivity *activity;
};

static inline void ANativeActivity_showSoftInput(ANativeActivity *activity, uint32_t flags)
{
    (void)activity; (void)flags;
}

static inline void ANativeActivity_hideSoftInput(ANativeActivity *activity, uint32_t flags)
{
    (void)activity; (void)flags;
}

#endif
