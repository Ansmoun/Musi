/* text.h - shared embedded font */
#ifndef MUSI_TEXT_H
#define MUSI_TEXT_H

#include <raylib.h>

void text_init(void);                                   /* after InitWindow */
void text_draw(const char *s, int x, int y, int size, Color c);
void text_draw_centered(const char *s, int cx, int y, int size, Color c);
int  text_measure(const char *s, int size);

#endif
