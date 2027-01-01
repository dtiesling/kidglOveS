#include "game.h"
#include "plat.h"
#include "screens.h"
#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COLS 3
#define COL_W 204
#define ROW_H 235
#define ROWS 4                             /* as many as can be in sight at once, if only in part */
#define TOP 92                             /* room for the name above the first row */
#define PAGE (COLS * 2)
#define SLOTS (COLS * ROWS)
#define TILE_W 180                         /* 4:3, the shape of the screen and so of its pictures */
#define TILE_H 135
#define ROW_NEEDS (TILE_H + 62)            /* with the yellow frame and two lines of name */
#define GLIDE 150                          /* ms from one row to the next */
#define PHOTO_QUIET 1500                   /* ms without a button before looking for missing pictures */
#define NAP_AFTER 180000                   /* ms without a button on the shelf */

static int shelf[4096], nshelf;            /* the games that aren't hidden */
static struct { int game; Image im; bool tried; } pic[SLOTS];

static void shelf_build(void)
{
    nshelf = 0;
    for (int i = 0; i < ngames && nshelf < 4096; i++) if (!games[i].hidden) shelf[nshelf++] = i;
    for (int i = 0; i < SLOTS; i++) { ui_free_image(&pic[i].im); pic[i].tried = false; }
}

/* For games without a picture: a colour of their own, a big letter, and hills, a rainbow or bubbles. */
static void draw_plain(const Game *game, int x, int y)
{
    static const Px color[] = { 0x3f86c6, 0x23998c, 0x8b6bd0, 0xd9628f, 0x5b9f4c, 0xe07b39, 0x3a5fa8, 0xc9574f };
    static const Px light = C_WHITE;
    unsigned h = 2166136261u;
    int mx = x + TILE_W / 2;
    if (!strcmp(game->name, "2048")) {
        ui_box(x, y, TILE_W, TILE_H, 18, 0xf0a53a, 255);
        for (int i = 0; i < 4; i++) {
            char d[2] = { "2048"[i], 0 };
            int bx = mx - 55 + i % 2 * 57, by = y + TILE_H / 2 - 56 + i / 2 * 57;
            ui_box(bx, by + 3, 53, 53, 13, 0xb87414, 110);
            ui_box(bx, by, 53, 53, 13, i % 3 ? 0xffe3a6 : C_WHITE, 255);
            ui_text(bx + 26, by + 4, d, 43, 0xa9630a, 0, 0);
        }
        return;
    }
    for (const char *p = game->name; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    h ^= h >> 15;
    ui_box(x, y, TILE_W, TILE_H, 18, color[h % 8], 255);
    ui_clip(x, y, TILE_W, TILE_H, 18);
    switch (h / 8 % 3) {
    case 0:
        ui_circle(x + 40, y + TILE_H + 62, 120, light, 40);
        ui_circle(x + 158, y + TILE_H + 66, 104, light, 46);
        ui_circle(x + TILE_W - 38, y + 40, 18, light, 90);
        break;
    case 1:
        for (int i = 0; i < 4; i++) ui_circle(mx, y + TILE_H + 24, 104 - i * 19, light, 30);
        break;
    default:
        ui_circle(x + 30, y + 34, 40, light, 36);
        ui_circle(x + 152, y + 40, 16, light, 50);
        ui_circle(x + 148, y + TILE_H - 14, 38, light, 36);
        ui_circle(x + 34, y + TILE_H - 42, 12, light, 50);
    }
    ui_clip(0, 0, 0, 0, 0);
    char first[5] = { game->name[0] };
    for (int i = 1; i < 4 && (game->name[i] & 0xc0) == 0x80; i++) first[i] = game->name[i];
    ui_text(mx, y + 14, first, 96, C_WHITE, 0, 0);
}

/* Which console it is for, small in the bottom corner of the cover */
static void draw_mark(const char *mark, int x, int y)
{
    if (!*mark) return;
    int w = ui_text_width(mark, 16) + 16;
    ui_box(x + 8, y + TILE_H - 30, w, 22, 11, C_INK, 215);
    ui_text(x + 8 + w / 2, y + TILE_H - 28, mark, 16, C_WHITE, 0, 0);
}

static void draw_tile(int g, int x, int y, bool on, float peek)
{
    int slot = g % SLOTS;
    const Game *game = &games[g];
    if (!pic[slot].tried || pic[slot].game != g) {
        ui_free_image(&pic[slot].im);
        pic[slot].im = game_picture(game, TILE_W, TILE_H);
        pic[slot].game = g;
        pic[slot].tried = true;
    }
    ui_shadow(x, y + (on ? 9 : 5), TILE_W, TILE_H, 18, on ? 18 : 11, C_INK, on ? 95 : 75);
    if (on) {                              /* the mitten looks over the edge, never over the picture */
        brand_mitten(x + TILE_W - 46, y + 42 - peek * 46, 84, 0.1f, HAPPY);
        ui_box(x - 9, y - 9, TILE_W + 18, TILE_H + 18, 26, C_SUN, 255);
        ui_box(x - 4, y - 4, TILE_W + 8, TILE_H + 8, 22, C_WHITE, 255);
    }
    if (pic[slot].im.px) ui_image(&pic[slot].im, x, y, TILE_W, TILE_H, 18);
    else draw_plain(game, x, y);
    draw_mark(game->sys->mark, x, y);
    ui_text_wrap(x + TILE_W / 2, y + TILE_H + 13, game->name, 23, on ? C_INK : C_SOFT, 0, COL_W - 12);
}

/* The chosen row in the middle, but no empty space above the first or below the last. */
static int scroll_for(int at)
{
    int scroll = TOP + at / COLS * ROW_H - (H - ROW_NEEDS) / 2 - 10, end = TOP + (nshelf - 1) / COLS * ROW_H + ROW_NEEDS - H;
    if (scroll > end) scroll = end;
    return scroll < 0 ? 0 : scroll;
}

/* The name and the battery on top, and then nothing but the games. Both scroll away with the first row,
 * but a nearly empty battery stays in view. */
static void draw_shelf(int at, int scroll, float peek)
{
    bool charging;
    int batt = plat_battery(&charging);
    brand_backdrop(false);
    if (scroll < TOP) brand_name(26, 7 - scroll, 38, -1, false);
    int row = (scroll - TOP) / ROW_H;
    if (row < 0) row = 0;
    for (int i = row * COLS; i < nshelf && i / COLS * ROW_H - scroll + TOP - 45 < H; i++)
        draw_tile(shelf[i], 26 + i % COLS * COL_W, TOP + i / COLS * ROW_H - scroll, i == at, peek);
    if (!nshelf) {
        brand_mitten(W / 2 + 5, 190, 170, 0, HAPPY);
        ui_text(W / 2, 300, "No games right now", 40, C_INK, 0, 0);
        ui_text(W / 2, 352, "A grown-up can put some on the shelf", 25, C_SOFT, 0, 0);
    }
    bool low = batt <= BATTERY_LOW && !charging;
    if (low || scroll < TOP) screen_battery(W - 70, 16 - (low ? 0 : scroll), batt, charging);
}

static int photo_of = -1;                  /* place in games[] */

/* Before the games change places, and when the handheld should rest. That game gets another go later. */
static void photos_pause(void)
{
    photo_stop();
    photo_of = -1;
}

/* Takes pictures of the games on the shelf that have none, one after the other. True: there is a new one. */
static bool photos(bool quiet)
{
    bool fresh = false;
    if (photo_of >= 0) {
        Photo p = photo_check();
        if (p == PHOTO_BUSY) return false;
        games[photo_of].looked = true;
        if (p == PHOTO_TAKEN)
            for (int i = 0; i < SLOTS; i++) if (pic[i].game == photo_of) { pic[i].tried = false; fresh = true; }
        photo_of = -1;
    }
    for (int i = 0; quiet && i < nshelf; i++) {
        Game *g = &games[shelf[i]];
        if (g->looked || game_built_in(g)) continue;          /* 2048 brings its own */
        photo_start(g, TILE_W, TILE_H);
        photo_of = shelf[i];
        break;
    }
    return fresh;
}

static void show_for(int ms)
{
    plat_present(true);
    for (long long end = plat_ms() + ms; plat_ms() < end;) { plat_poll(); plat_sleep(16); }
}

static int goodbye(const char *why)
{
    screen_message("Bye bye!", why, HAPPY);
    show_for(1200);
    state_save(false);
    return 0;
}

/* What the start-up script wrote into the file we waited for. */
static bool card_trouble(const char *ready)
{
    char s[8] = "";
    FILE *f = ready ? fopen(ready, "r") : NULL;
    if (f) { fgets(s, sizeof s, f); fclose(f); }
    return !strncmp(s, "trouble", 7);
}

/* Exit status 0 asks the system to power off; anything else restarts us. */
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *font = getenv("KG_FONT");
    if (!ui_init(font ? font : "/usr/share/kidgloves/Fredoka.ttf")) { printf("no font\n"); return 1; }
    /* The screen comes before the card: on switching on, the card is still being made ready. */
    if (!plat_init()) return 1;
    plat_screen(true);
    const char *ready = getenv("KG_READY");
    if (ready) brand_hello(ready);
    store_init(argc > 1 ? argv[1] : "/games", argc > 2 ? argv[2] : NULL);
    plat_clock_not_before(state.last_seen);
    plat_brightness(settings.brightness);
    if (card_trouble(ready)) {
        screen_message("The card needs help", "Grown-ups: check it on a computer. Nothing will be saved.", SAD);
        show_for(8000);
    }
    shelf_build();
    atexit(photo_stop);

    int at = 0, scroll = 0, scroll_from = 0, scroll_to = 0, combo = 0, held_dir = 0, last_batt = -1;
    long long quiet_since = plat_ms(), moved = -GLIDE, volume_until = 0, next_look = 0;
    bool redraw = true, first = true, asked_time_up = false, last_charging = false;
    for (;;) {
        Now n;
        StopReason why;
        long long now = plat_ms();
        unsigned k = plat_poll();
        if (keys_held) quiet_since = now;

        plat_now(&n);
        policy_roll_day(&state.usage, &n);
        int left = policy_remaining(&settings.limits, &state.usage, &n, &why);
        if (left > 0) { if (asked_time_up) redraw = true; asked_time_up = false; }
        if (now >= next_look) {
            bool c;
            int b = plat_battery(&c);
            next_look = now + 5000;
            if (b != last_batt || c != last_charging) redraw = true;
            last_batt = b;
            last_charging = c;
            if (battery_empty()) return goodbye("The battery is empty. Time to charge!");
        }

        combo = (keys_held & (K_START | K_SELECT)) == (K_START | K_SELECT) ? combo + 1 : 0;
        if (combo == 60) {
            photos_pause();                    /* it may be using the second card, and games can change places */
            if (parent_menu()) return goodbye(NULL);
            shelf_build();
            if (at >= nshelf) at = nshelf ? nshelf - 1 : 0;
            redraw = true;
            continue;
        }
        if ((k & K_POWER) || now - quiet_since > NAP_AFTER) {
            photos_pause();
            state_save(false);
            if (!nap()) return 0;
            quiet_since = plat_ms();
            redraw = true;
            continue;
        }
        if (volume_keys(k)) { volume_until = now + 1500; redraw = true; }

        int dir = keys_held & (K_UP | K_DOWN | K_LEFT | K_RIGHT);
        held_dir = dir ? held_dir + 1 : 0;     /* keep moving while the button stays down */
        if (held_dir > 24 && held_dir % 8 == 0) k |= dir;
        int was = at;
        if ((k & K_LEFT) && at > 0) at--;
        if ((k & K_RIGHT) && at < nshelf - 1) at++;
        if ((k & K_UP) && at >= COLS) at -= COLS;
        if ((k & K_DOWN) && at / COLS < (nshelf - 1) / COLS) at = at + COLS < nshelf ? at + COLS : nshelf - 1;
        if (k & K_L1) at = at >= PAGE ? at - PAGE : 0;
        if (k & K_R1) at = at + PAGE < nshelf ? at + PAGE : nshelf ? nshelf - 1 : 0;
        if (at != was) { moved = now; scroll_from = scroll; redraw = true; }

        if ((k & K_A) && nshelf) {           /* not START: it is half of the grown-ups' combination */
            char missing[64];
            const System *sys = games[shelf[at]].sys;
            if (left <= 0) { asked_time_up = true; redraw = true; }
            else if (!bios_ready(sys, missing)) {
                char s[200];
                snprintf(s, sizeof s, "Grown-ups: %s games need a file called %s. See READ ME on the card.", sys->label, missing);
                screen_message("Not ready yet", s, SAD);
                show_for(4000);
                quiet_since = plat_ms();
                redraw = true;
                continue;
            } else {
                ui_dim(120);
                plat_present(true);
                photos_pause();
                library_played(&games[shelf[at]]);   /* moves it to games[0] */
                state_save(false);
                GameEnd e = game_play(&games[0]);
                if (e == GAME_POWER_OFF) return 0;
                if (e == GAME_LOW_BATTERY) return goodbye("The battery is empty. Time to charge!");
                if (e == GAME_BROKEN) {
                    screen_message("Oops!", "That game won't play. Pick another one.", SAD);
                    show_for(2500);
                }
                asked_time_up = e == GAME_TIME_UP;
                shelf_build();
                at = 0;
                quiet_since = plat_ms();
                redraw = true;
                continue;
            }
        } else if (asked_time_up && (k & (K_B | K_MENU))) { asked_time_up = false; redraw = true; }

        if (photos(now - quiet_since > PHOTO_QUIET)) redraw = true;
        if (volume_until && now >= volume_until) { volume_until = 0; redraw = true; state_save(false); }
        if (redraw) {
            float t = (plat_ms() - moved) / (float)GLIDE;
            bool gliding = t < 1;
            if (!gliding) t = 1;
            t = 1 - (1 - t) * (1 - t) * (1 - t);         /* quick off, gently in */
            scroll_to = scroll_for(at);
            scroll = scroll_from + (int)((scroll_to - scroll_from) * t);
            if (asked_time_up) screen_time_up(why);
            else draw_shelf(at, scroll, t);
            if (volume_until) screen_volume(state.volume);
            plat_present(true);
            if (first) printf("shelf after %lld ms\n", plat_ms());      /* since the kernel started */
            first = false;
            redraw = gliding;
        }
        plat_sleep(12);
    }
}
