/* Which console a disc is for, and which files belong to it. */
#ifndef DISCS_H
#define DISCS_H
#include <stdbool.h>

/* NONE: the console has no discs. CANT_TELL: compressed or missing. OTHER: readable, but for no console we know. */
typedef enum { DISC_NONE, DISC_PS1, DISC_MCD, DISC_PCE, DISC_NEO, DISC_CANT_TELL, DISC_OTHER } Disc;

bool disc_file(const char *path);          /* by its ending: .cue .chd .iso .m3u */
Disc disc_kind(const char *path);          /* looks inside */

/* Calls back with the name of every file a .cue or .m3u mentions, as it is written there. */
void disc_parts(const char *path, void (*part)(const char *name, void *arg), void *arg);
#endif
