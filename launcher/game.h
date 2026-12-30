#ifndef GAME_H
#define GAME_H
#include "store.h"
typedef enum { GAME_HOME, GAME_TIME_UP, GAME_POWER_OFF, GAME_LOW_BATTERY, GAME_BROKEN } GameEnd;
/* Runs in its own process, so a crashing or stuck emulator can't take the launcher along. */
GameEnd game_play(const Game *g);

/* A picture for a game that has none: it runs unseen and unheard for ten seconds, and the last
 * thing that stood still on its screen goes on the shelf. Nothing is saved and no play time is used. One at a time. */
typedef enum { PHOTO_TAKEN, PHOTO_NOT_NEEDED, PHOTO_FAILED, PHOTO_BUSY } Photo;
void  photo_start(const Game *g, int w, int h);      /* the size of a picture on the shelf */
Photo photo_check(void);                   /* anything but PHOTO_BUSY: it is over */
void  photo_stop(void);
#endif
