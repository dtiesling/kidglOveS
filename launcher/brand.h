/* What makes it kidglOveS: the mitten, the name and the knitted background. */
#ifndef BRAND_H
#define BRAND_H
#include "ui.h"
typedef enum { HAPPY, SAD, ASLEEP } Mood;

void brand_backdrop(bool night);
void brand_tweed(void);                    /* the one for grown-ups: fine wool instead of big stitches */
/* Centred on cx, cy. h: height in pixels. tilt in radians, to wave with. */
void brand_mitten(float cx, float cy, float h, float tilt, Mood mood);
/* The name. y is the top of the text, align as for ui_text. */
void brand_name(int x, int y, int size, int align, bool night);
/* Says hello, waving, for as long as the file is not there: never a moment longer than the card needs. */
void brand_hello(const char *until);
#endif
