/* What lives on the SD card: games, saves, settings. */
#ifndef STORE_H
#define STORE_H
#include <stdbool.h>
#include <stddef.h>
#include "policy.h"
#include "ui.h"

/* mark: the label, short enough for a corner of the cover. Empty: none */
typedef struct { const char *ext, *core, *label, *mark; float aspect; } System;

typedef struct {
    char id[256];            /* path below Games/, or "builtin/2048" */
    char name[128];
    const System *sys;
    bool hidden;
    bool looked;             /* for a picture, since switching on */
} Game;

typedef struct {
    char pin[8];             /* empty until a grown-up picks one */
    Limits limits;
    int max_volume;          /* percent */
    int brightness;          /* percent */
} Settings;

typedef struct {
    Usage usage;
    int volume;              /* percent of max_volume */
    long long last_seen;     /* for when the clock's battery dies */
} State;

extern Settings settings;
extern State state;
extern Game *games;
extern int ngames;

void store_init(const char *root);          /* e.g. /games */
void settings_save(void);                   /* also saves which games are hidden */
void state_load(void);
void state_save(bool background);
void library_scan(void);
void library_played(const Game *g);         /* move to the front of the shelf */

/* Path of one of a game's files, e.g. save_path(g, "srm", buf) */
void save_path(const Game *g, const char *ext, char out[512]);
Image game_picture(const Game *g, int w, int h);
void  game_snapshot(const Game *g);         /* picture for the shelf, from fb[] */

/* The game's data, unzipped if need be. *ext gets the real extension. */
unsigned char *game_load(const Game *g, size_t *size, char ext[8], char path[512]);

unsigned char *file_read(const char *path, size_t *size, size_t max);
/* Survives a power cut: the old or the new contents are always there. In the background: from a forked copy, so play goes on. */
bool file_save(const char *path, const void *data, size_t n, bool background);
/* For things that are nice to have. On the card at the next real save. */
bool file_save_plain(const char *path, const void *data, size_t n);
void file_wait(void);
#endif
