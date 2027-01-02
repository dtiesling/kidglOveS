/* What lives on the SD card: games, saves, settings. A second card can hold more games, and is only read. */
#ifndef STORE_H
#define STORE_H
#include <stdbool.h>
#include <stddef.h>
#include "discs.h"
#include "policy.h"
#include "ui.h"

typedef struct {
    const char *label;
    const char *mark;        /* the label, short enough for a corner of the cover. Empty: none */
    const char *core;
    const char *exts;        /* "sfc smc" */
    float aspect;            /* shape of the picture on the original screen, 0 = square pixels */
    const char *folders;     /* names for a folder with its games, besides label and mark: small letters and digits only */
    const char *needs;       /* files from the real console, in BIOS: "exec.bin grom.bin", or "a|b" if one will do */
    Disc disc;               /* what its discs look like */
    bool loose;              /* its games are often just called .bin or .rom: then the folder has to say */
    bool own_saves;          /* the emulator writes saves itself, when the game is taken out */
} System;

typedef struct {
    char id[256];            /* path below its place, or "builtin/2048" */
    char name[128];
    const System *sys;
    int place;               /* 0: Games on the card with the saves, 1: the rest of that card, 2 and 3: the same on the second */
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
extern bool gloves_off;      /* a grown-up is playing: all games, no limits, and saves of their own. Never so after switching on */

void store_init(const char *root, const char *second);      /* e.g. /games, and /games2 or NULL. There may be nothing in it */
void settings_save(void);                   /* also saves which games are hidden */
void state_load(void);
void state_save(bool background);
/* Changes between the kids' saves and the grown-ups', with the volume that goes with them, and loads the favorites.
 * The places in games[] change. */
void gloves_take(bool off);
void library_scan(void);
void library_played(const Game *g);         /* move to the front of the kids' shelf. With gloves off, games[] stays in name order */
/* The grown-ups' favorites, only with gloves off */
bool favorite(const Game *g);
void favorite_switch(const Game *g);        /* on or off. Saves it */
int  favorites_list(int *list);             /* their places in games[]. Returns how many */

/* Path of one of a game's files, e.g. save_path(g, "srm", buf) */
void save_path(const Game *g, const char *ext, char out[512]);
/* There is a moment to go on from */
bool progress_kept(const Game *g);
/* Next time the game is just switched on. What it saved by itself stays, except for 2048: that is the board. */
void progress_forget(const Game *g);
/* A folder for emulators that write their saves themselves */
void saves_folder(const Game *g, char out[512]);
/* The folder for what "needs" is about. True: all there. If not, *missing is the first that isn't. */
bool bios_ready(const System *s, char missing[64]);
const char *bios_folder(void);
Image game_picture(const Game *g, int w, int h);
void  game_snapshot(const Game *g);         /* picture for the shelf, from fb[] */

bool bios_has(const char *file);
bool game_built_in(const Game *g);          /* there is no file */
/* The file as it is on the card, for discs: they are too big to be loaded. */
void game_path(const Game *g, char path[512]);
/* The game's data, unzipped if need be. *ext gets the real extension; path is empty if it came out of a zip. */
unsigned char *game_load(const Game *g, size_t *size, char ext[8], char path[512]);

unsigned char *file_read(const char *path, size_t *size, size_t max);
/* Survives a power cut: the old or the new contents are always there. In the background: from a forked copy, so play goes on. */
bool file_save(const char *path, const void *data, size_t n, bool background);
/* For things that are nice to have. On the card at the next real save. */
bool file_save_plain(const char *path, const void *data, size_t n);
void file_wait(void);
#endif
