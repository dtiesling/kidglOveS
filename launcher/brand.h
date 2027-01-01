/* What makes it kidglOveS: the mitten, the name and the knitted background. */
#ifndef BRAND_H
#define BRAND_H
#include "ui.h"
typedef enum { HAPPY, SAD, ASLEEP } Mood;

void brand_backdrop(bool night);
void brand_suit(void);                     /* the one for grown-ups: suit cloth instead of big stitches */
/* Centred on cx, cy. h: height in pixels. tilt in radians, to wave with. */
void brand_mitten(float cx, float cy, float h, float tilt, Mood mood);
/* A bare hand, in one colour */
void brand_hand(float cx, float cy, float h, Px c);
/* Draws the pieces for brand_glove_off ahead of time, for about that long. False: there is nothing left to do. */
bool brand_glove_prepare(int ms);
/* The mitten is pulled off a hand and takes one screen along with it, leaving the other. Under a second, any button skips it. */
void brand_glove_off(const Px *before, const Px *after);
/* The name. y is the top of the text, align as for ui_text. */
void brand_name(int x, int y, int size, int align, bool night);
/* Says hello, waving, for as long as the file is not there: never a moment longer than the card needs. */
void brand_hello(const char *until);
#endif
