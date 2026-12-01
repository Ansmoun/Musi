/* compat.h - abstractions over raylib API changes (5.5 vs 6.x) */
#ifndef MUSI_COMPAT_H
#define MUSI_COMPAT_H

#include <raylib.h>

/* DrawCircleGradient takes (int, int, float, Color, Color) up to raylib 5.5
 * and (Vector2, float, Color, Color) from 6.0 on. */
#if !defined(RAYLIB_VERSION_MAJOR) || RAYLIB_VERSION_MAJOR < 6
#define DRAW_CIRCLE_GRADIENT(cx, cy, radius, inner, outer) \
    DrawCircleGradient((int)(cx), (int)(cy), (radius), (inner), (outer))
#else
#define DRAW_CIRCLE_GRADIENT(cx, cy, radius, inner, outer) \
    DrawCircleGradient((Vector2){ (float)(cx), (float)(cy) }, (radius), (inner), (outer))
#endif

#endif
