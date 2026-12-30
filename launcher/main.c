#include "game.h"
#include "plat.h"
#include "screens.h"
#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COLS 3
#define COL_W 204
#define ROW_H 322
#define ROWS 3                             /* one whole row, and a peek at those above and below */
#define TOP 24
#define PAGE (COLS * 2)
#define SLOTS (COLS * ROWS)
#define TILE_W 180                         /* 5:7, the shape of most game boxes */
#define TILE_H 252
#define ROW_NEEDS (TOP + TILE_H + 58)      /* with the yellow frame and two lines of name */
#define NAP_AFTER 180000                   /* ms without a button on the shelf */

static int shelf[4096], nshelf;            /* the games that aren't hidden */
static struct { int game; Image im; bool tried; } pic[SLOTS];

static void shelf_build(void)
{
    nshelf = 0;
    for (int i = 0; i < ngames && nshelf < 4096; i++) if (!games[i].hidden) shelf[nshelf++] = i;
    for (int i = 0; i < SLOTS; i++) { ui_free_image(&pic[i].im); pic[i].tried = false; }
}

static void draw_tile(int g, int x, int y, bool on)
{
    int slot = g % SLOTS;
    const Game *game = &games[g];
    if (!pic[slot].tried || pic[slot].game != g) {
        ui_free_image(&pic[slot].im);
        pic[slot].im = game_picture(game, TILE_W, TILE_H);
        pic[slot].game = g;
        pic[slot].tried = true;
    }
    if (on) ui_box(x - 7, y - 7, TILE_W + 14, TILE_H + 14, 28, C_SUN, 255);
    if (pic[slot].im.px) ui_image(&pic[slot].im, x, y, TILE_W, TILE_H, 22);
    else {
        ui_box(x, y, TILE_W, TILE_H, 22, game->sys->color, 255);
        ui_circle(x + TILE_W - 46, y + 46, 36, C_INK, 28);
        char first[5] = {0};
        first[0] = game->name[0];
        for (int i = 1; i < 4 && (game->name[i] & 0xc0) == 0x80; i++) first[i] = game->name[i];
        bool number = !strcmp(game->name, "2048");
        int size = number ? 68 : 120;
        ui_text(x + TILE_W / 2, y + TILE_H / 2 - size * 5 / 9, number ? "2048" : first, size, C_INK, 0, 0);
    }
    ui_text_wrap(x + TILE_W / 2, y + TILE_H + 9, game->name, 23, on ? C_SUN : C_INK, 0, COL_W - 12);
}

/* Nothing but the games. Only a nearly empty battery earns a place next to them. */
static void draw_shelf(int at)
{
    bool charging;
    int batt = plat_battery(&charging);
    /* The chosen row in the middle, but no empty space above the first or below the last. */
    int scroll = at / COLS * ROW_H - (H - ROW_NEEDS) / 2, end = (nshelf - 1) / COLS * ROW_H + ROW_NEEDS - H;
    if (scroll > end) scroll = end;
    if (scroll < 0) scroll = 0;
    ui_clear(C_BG1, C_BG2);
    for (int i = scroll / ROW_H * COLS; i < nshelf && i / COLS * ROW_H - scroll + TOP - 8 < H; i++)
        draw_tile(shelf[i], 26 + i % COLS * COL_W, TOP + i / COLS * ROW_H - scroll, i == at);
    if (!nshelf) ui_text(W / 2, 210, "No games yet", 36, C_SOFT, 0, 0);
    if (batt >= 0 && batt <= 15 && !charging) screen_battery(W - 60, 8, batt, charging);
}

static void show_for(int ms)
{
    plat_present(true);
    for (long long end = plat_ms() + ms; plat_ms() < end;) { plat_poll(); plat_sleep(16); }
}

static int goodbye(const char *why)
{
    screen_message("Bye bye!", why, C_SUN);
    show_for(1200);
    state_save(false);
    return 0;
}

/* Exit status 0 asks the system to power off; anything else restarts us. */
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *font = getenv("KG_FONT");
    if (!ui_init(font ? font : "/usr/share/kidgloves/Fredoka.ttf")) { printf("no font\n"); return 1; }
    store_init(argc > 1 ? argv[1] : "/games");
    if (!plat_init()) return 1;
    plat_clock_not_before(state.last_seen);
    plat_brightness(settings.brightness);
    plat_screen(true);
    if (getenv("KG_CARD_TROUBLE")) {
        screen_message("The card needs help", "Grown-ups: check it on a computer. Nothing will be saved.", C_RED);
        show_for(8000);
    }
    shelf_build();

    int at = 0, combo = 0, held_dir = 0, last_batt = -1;
    long long quiet_since = plat_ms(), volume_until = 0, next_look = 0;
    bool redraw = true, asked_time_up = false, last_charging = false;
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
            if (parent_menu()) return goodbye(NULL);
            shelf_build();
            if (at >= nshelf) at = nshelf ? nshelf - 1 : 0;
            redraw = true;
            continue;
        }
        if ((k & K_POWER) || now - quiet_since > NAP_AFTER) {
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
        if (at != was) redraw = true;

        if ((k & K_A) && nshelf) {           /* not START: it is half of the grown-ups' combination */
            if (left <= 0) { asked_time_up = true; redraw = true; }
            else {
                ui_dim(120);
                plat_present(true);
                library_played(&games[shelf[at]]);   /* moves it to games[0] */
                state_save(false);
                GameEnd e = game_play(&games[0]);
                if (e == GAME_POWER_OFF) return 0;
                if (e == GAME_LOW_BATTERY) return goodbye("The battery is empty. Time to charge!");
                if (e == GAME_BROKEN) {
                    screen_message("Oops!", "That game won't play. Pick another one.", C_RED);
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

        if (volume_until && now >= volume_until) { volume_until = 0; redraw = true; state_save(false); }
        if (redraw) {
            if (asked_time_up) screen_time_up(why);
            else draw_shelf(at);
            if (volume_until) screen_volume(state.volume);
            plat_present(true);
            redraw = false;
        }
        plat_sleep(12);
    }
}
