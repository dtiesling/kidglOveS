#ifndef SCREENS_H
#define SCREENS_H
#include <stdbool.h>
#include "brand.h"
#include "policy.h"
#include "store.h"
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

/* Colours of whoever's turn it is: the kids' as above, or a slate blue suit with cognac leather with gloves off.
 * on, on_soft: text straight on the background */
typedef struct { Px ink, soft, panel, line, accent, shadow, on, on_soft; } Theme;
const Theme *theme(void);

void screen_backdrop(void);
int  screen_round(int r);                  /* corners are for kids: a third of that with gloves off */
void screen_card(int x, int y, int w, int h, int r);
void screen_volume(int percent);                 /* small bar at the top */
#define NAP_AFTER 180000                   /* ms without a button on the shelf */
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

void show_for(int ms);                      /* what is in fb[] */
void screen_goodbye(const char *why);      /* saves the state too */
/* False, after saying so, if a file from the real console is missing */
bool screen_ready(const System *sys);

/* ---- for the grown-ups' menu and with gloves off ---- */
void screen_heading(const char *title, const char *note);
/* A card with n rows, step pixels apart, and one of them. dir: the arrows change it */
void screen_panel(int y, int n, int step);
void screen_row(int y, bool on, const char *left, const char *right, bool dir);
void clock_text(int minutes, char out[16]);
unsigned held_on(unsigned pressed);        /* the arrows that have been down long enough to count as pressed again */

typedef struct {
    char name[24];                         /* what was typed. Empty: any */
    const System *sys;                     /* NULL: all */
    bool on_shelf;                         /* only those */
} Find;
int  find_games(const Find *f, int *list); /* their places in games[]. Returns how many */
void type_name(Find *f, int *list);        /* the list is only lent */
void over_screen(void);                    /* start a game over */

/* Asks for the PIN (or, the first time, to make one), then shows the grown-ups' menu. */
typedef enum { PARENT_DONE, PARENT_POWER_OFF, PARENT_GLOVES_OFF } ParentEnd;
ParentEnd parent_menu(void);
#endif
