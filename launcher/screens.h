#ifndef SCREENS_H
#define SCREENS_H
#include <stdbool.h>
#include "brand.h"
#include "policy.h"
#include "ui.h"
#define C_SKY1 0xc6e4f6                      /* the background, top and bottom */
#define C_SKY2 0xe6f3f5
#define C_INK 0x1f3158
#define C_SOFT 0x50648c
#define C_WHITE 0xffffff
#define C_LINE 0xdde6f0
#define C_MITTEN 0xef5350
#define C_SUN 0xffc83d
#define C_RED 0xd8343c
#define C_GREEN 0x2fae74

void screen_volume(int percent);                 /* small bar at the top */
#define BATTERY_LOW 15                     /* percent; red from here on */
void screen_battery(int x, int y, int percent, bool charging);
/* "A Choose". Returns where the next one goes. */
int  screen_button(int x, int y, const char *letter, const char *what);
void screen_message(const char *big, const char *small, Mood mood);
void screen_time_up(StopReason why);
/* Turns the screen off. False if nobody came back and it is time to power off. */
bool nap(void);
bool battery_empty(void);
/* Volume keys, wherever we are. True if the volume changed. */
bool volume_keys(unsigned pressed);

/* Asks for the PIN (or, the first time, to make one), then shows the grown-ups' menu. True = power off. */
bool parent_menu(void);
#endif
