#ifndef SCREENS_H
#define SCREENS_H
#include <stdbool.h>
#include "policy.h"
#include "ui.h"
#define C_BG1 0x2b2d6e
#define C_BG2 0x4b2e83
#define C_INK 0xffffff
#define C_SOFT 0xc9c6ee
#define C_SUN 0xffd23f
#define C_CARD 0x3a3c8c
#define C_RED 0xff5d5d
#define C_GREEN 0x5fd38d

void screen_volume(int percent);                 /* small bar at the top */
void screen_battery(int x, int y, int percent, bool charging);
void screen_button(int x, int y, const char *letter, const char *what);
int  screen_button_width(const char *letter, const char *what);
void screen_message(const char *big, const char *small, Px glow);
void screen_time_up(StopReason why);
/* Turns the screen off. False if nobody came back and it is time to power off. */
bool nap(void);
bool battery_empty(void);
/* Volume keys, wherever we are. True if the volume changed. */
bool volume_keys(unsigned pressed);

/* Asks for the PIN (or, the first time, to make one), then shows the grown-ups' menu. True = power off. */
bool parent_menu(void);
#endif
