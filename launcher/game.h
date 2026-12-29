#ifndef GAME_H
#define GAME_H
#include "store.h"
typedef enum { GAME_HOME, GAME_TIME_UP, GAME_POWER_OFF, GAME_LOW_BATTERY, GAME_BROKEN } GameEnd;
/* Runs in its own process, so a crashing or stuck emulator can't take the launcher along. */
GameEnd game_play(const Game *g, bool start_over);
#endif
