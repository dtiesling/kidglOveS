/* Everything that touches the machine. plat_linux.c is the real one;
 * plat_test.c replaces it with a scripted, fake one for tests. */
#ifndef PLAT_H
#define PLAT_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "policy.h"

enum {
    K_UP = 1 << 0, K_DOWN = 1 << 1, K_LEFT = 1 << 2, K_RIGHT = 1 << 3,
    K_A = 1 << 4, K_B = 1 << 5, K_X = 1 << 6, K_Y = 1 << 7,
    K_L1 = 1 << 8, K_R1 = 1 << 9, K_L2 = 1 << 10, K_R2 = 1 << 11,
    K_START = 1 << 12, K_SELECT = 1 << 13, K_MENU = 1 << 14,
    K_VOLUP = 1 << 15, K_VOLDN = 1 << 16, K_POWER = 1 << 17,
};

bool plat_init(void);
long long plat_ms(void);                   /* steady clock */
void plat_sleep(int ms);

/* Show fb[]. With wait=false a frame is dropped if the screen is still busy. */
void plat_present(bool wait);
void plat_screen(bool on);
void plat_brightness(int percent);

extern unsigned keys_held;                 /* the left stick counts as the D-pad */
extern unsigned keys_stick;                /* those of keys_held that only the stick is holding */
typedef struct { int x, y; } Stick;        /* -32767..32767, right and down are positive */
extern Stick sticks[2];                    /* left, right */
unsigned plat_poll(void);                  /* updates keys_held, returns new presses */

/* Ask the buttons themselves what is down, after another process has read their events. */
void plat_keys_resync(void);

bool plat_audio_open(void);                /* 48 kHz stereo; false = no sound */
bool plat_audio_write(const int16_t *lr, size_t frames);
void plat_audio_close(void);
#define AUDIO_RATE 48000

int  plat_battery(bool *charging);         /* percent, -1 if unknown */
void plat_now(Now *n);
void plat_set_clock(int y, int mo, int d, int h, int mi);
#define CLOCK_SLACK 3600
void plat_clock_not_before(long long epoch);
#endif
