#include "off.h"
#include "brand.h"
#include "game.h"
#include "plat.h"
#include "screens.h"
#include "store.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define ROWS 12
#define ROW_H 28
#define LIST_Y 92
#define LIST_W 380
#define PIC_X 427
#define PIC_W 192
#define PIC_H 144
#define PIC_AFTER 120                      /* ms on a game before its picture is loaded, to keep scrolling quick */

/* ---- tabs: the favorites, everything, and each console there are games for ---- */
enum { FAVORITES, ALL, CONSOLES };
static const System *tab_sys[64];
static int ntabs, tab;
static int *list, n, at, top;              /* places in games[] of what the tab lists */
static Find find;
static struct { int game; Image im; } pic = { -1 };

static int by_label(const void *a, const void *b)
{
    return strcasecmp((*(const System *const *)a)->label, (*(const System *const *)b)->label);
}

static void tabs_build(void)
{
    ntabs = CONSOLES;
    for (int i = 0; i < ngames; i++) {
        int j = CONSOLES;
        while (j < ntabs && tab_sys[j] != games[i].sys) j++;
        if (j == ntabs && ntabs < 64 && !game_built_in(&games[i])) tab_sys[ntabs++] = games[i].sys;
    }
    qsort(tab_sys + CONSOLES, ntabs - CONSOLES, sizeof *tab_sys, by_label);
}

static const char *tab_name(int i) { return i == FAVORITES ? "Favorites" : i == ALL ? "All" : tab_sys[i]->mark; }

static void list_build(void)
{
    find.sys = tab < CONSOLES ? NULL : tab_sys[tab];
    n = tab == FAVORITES ? favorites_list(list) : find_games(&find, list);
    at = top = 0;
}

static void tab_go(int to)
{
    tab = (to + ntabs) % ntabs;
    if (tab == FAVORITES) find.name[0] = 0;
    list_build();
}

/* On or off for the chosen game. On their own tab it is gone at once, and the next one is chosen. */
static void favorite_press(void)
{
    favorite_switch(&games[list[at]]);
    if (tab != FAVORITES) return;
    n = favorites_list(list);
    if (at >= n) at = n ? n - 1 : 0;
    if (top > n - ROWS) top = n > ROWS ? n - ROWS : 0;
}

/* ---- drawing ---- */
static void draw_star(float cx, float cy, float r, Px c)
{
    for (int y = cy - r - 1; y <= cy + r + 1; y++)
        for (int x = cx - r - 1; x <= cx + r + 1; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, step = 2 * (float)M_PI / 5;
            float a = fabsf(remainderf(atan2f(dx, -dy), step)), l = hypotf(dx, dy);     /* as if in the upper point */
            /* how far outside the side from the tip at r down to the notch, half as far out */
            float ix = r * 0.5f * sinf(step / 2), iy = r * 0.5f * cosf(step / 2), ex = ix, ey = iy - r;
            float d = (l * sinf(a) * -ey + (l * cosf(a) - r) * ex) / hypotf(ex, ey);
            if (d < 0.5f) ui_put(x, y, c, d < -0.5f ? 255 : (int)((0.5f - d) * 255));
        }
}

static void draw_tabs(void)
{
    const Theme *c = theme();
    int first = 0, end = W - 62, x = 62;
    for (int w = 0, i = tab; i >= 0; i--) {            /* as many before it as leave it in sight */
        w += ui_text_width(tab_name(i), 19) + 26;
        if (w > end - x) break;
        first = i;
    }
    ui_text(20, 55, "L1", 19, c->on_soft, -1, 0);
    ui_text(W - 20, 55, "R1", 19, c->on_soft, 1, 0);
    for (int i = first; i < ntabs; i++) {
        int w = ui_text_width(tab_name(i), 19) + 20;
        if (x + w > end) break;
        if (i == tab) ui_box(x, 51, w, 28, 3, c->accent, 255);
        ui_text(x + 10, 55, tab_name(i), 19, i == tab ? C_WHITE : c->on_soft, -1, 0);
        x += w + 6;
    }
}

static void draw_details(const Game *g)
{
    const Theme *c = theme();
    int y = LIST_Y;
    screen_card(PIC_X - 7, y - 7, PIC_W + 14, ROWS * ROW_H + 14, 15);
    ui_box(PIC_X, y, PIC_W, PIC_H, 2, c->line, 255);
    if (pic.game == list[at] && pic.im.px) ui_image(&pic.im, PIC_X, y, PIC_W, PIC_H, 2);
    else ui_text(PIC_X + PIC_W / 2, y + 50, *g->sys->mark ? g->sys->mark : g->name, 40, c->soft, 0, PIC_W - 20);
    y += PIC_H + 12;
    ui_text_wrap(PIC_X, y, g->name, 23, c->ink, -1, PIC_W);
    y += 56;
    ui_text(PIC_X, y, g->sys->label, 19, c->soft, -1, PIC_W);
    ui_text(PIC_X, y + 24, progress_kept(g) ? "Left halfway" : "Not started", 19, c->soft, -1, PIC_W);
    ui_text(PIC_X, y + 48, g->hidden ? "Hidden from the kids" : "On the kids' shelf", 19, c->soft, -1, PIC_W);
}

static void draw(void)
{
    const Theme *c = theme();
    bool charging;
    int batt = plat_battery(&charging);
    char s[64];
    Now now;
    plat_now(&now);
    screen_backdrop();
    brand_hand(38, 29, 42, c->on);
    ui_text(60, 11, "Gloves Off", 26, c->on, -1, 0);
    if (find.name[0]) snprintf(s, sizeof s, "\"%s\": %d", find.name, n);
    else snprintf(s, sizeof s, "%d game%s", n, n == 1 ? "" : "s");
    ui_text(198, 16, s, 20, c->on_soft, -1, 250);
    screen_battery(W - 66, 14, batt, charging);
    if (now.valid) { clock_text(now.minute, s); ui_text(W - 88, 16, s, 20, c->on_soft, 1, 0); }
    draw_tabs();
    if (n) screen_card(13, LIST_Y - 7, LIST_W + 14 + (n > ROWS ? 6 : 0), ROWS * ROW_H + 14, 15);
    for (int i = top; i < n && i < top + ROWS; i++) {
        const Game *g = &games[list[i]];
        int y = LIST_Y + (i - top) * ROW_H, room = LIST_W - 20;
        if (i == at) ui_box(20, y, LIST_W, ROW_H, 3, c->accent, 255);
        if (tab < CONSOLES) {              /* otherwise they are all the same */
            ui_text(20 + LIST_W - 10, y + 6, g->sys->mark, 16, i == at ? C_WHITE : c->soft, 1, 0);
            room -= 66;
        }
        if (tab != FAVORITES && favorite(g)) {
            draw_star(30 + room - 8, y + ROW_H / 2, 8, i == at ? C_WHITE : c->accent);
            room -= 24;
        }
        ui_text(30, y + 3, g->name, 21, i == at ? C_WHITE : c->ink, -1, room);
    }
    if (n > ROWS) {                        /* how far down the list this is */
        int all = ROWS * ROW_H, h = all * ROWS / n < 16 ? 16 : all * ROWS / n;
        ui_box(404, LIST_Y + (all - h) * top / (n - ROWS), 4, h, 2, c->soft, 255);
    }
    if (n) draw_details(&games[list[at]]);
    else ui_text(W / 2, 220, tab == FAVORITES ? "No favorites yet" : "No games like that", 26, c->on_soft, 0, 0);
    if (!n && tab == FAVORITES) ui_text(W / 2, 256, "Press X on a game to add it", 20, c->on_soft, 0, 0);
    int x = 20;
    if (n) {
        x = screen_button(x, 447, "A", "Play");
        x = screen_button(x, 447, "X", favorite(&games[list[at]]) ? "Unfavorite" : "Favorite");
    }
    x = screen_button(x, 447, "Y", "Search");
    if (find.name[0]) x = screen_button(x, 447, "B", "Clear");
    screen_button(x, 447, "START", "Options");
}

/* ---- options ---- */
typedef enum { STAY, GLOVES_ON, POWER_OFF } Leave;

static Leave options(void)
{
    enum { BACK, BRIGHT, OVER, OFF, COUNT };
    static const char *name[COUNT] = { "Put the gloves back on", "Brightness", "Start a game over", "Turn off" };
    int row = 0;
    Leave leave = STAY;
    long long quit_at = plat_ms() + 120000;
    for (;;) {
        char bright[16];
        snprintf(bright, sizeof bright, "%d%%", settings.brightness);
        screen_heading("Options", NULL);
        screen_panel(70, COUNT, 46);
        for (int i = 0; i < COUNT; i++)
            screen_row(75 + i * 46, i == row, name[i], i == BRIGHT ? bright : i == BACK ? "Kids' shelf" : NULL, i == BRIGHT);
        int x = row == BRIGHT ? screen_button(20, 447, "<  >", "Change") : screen_button(20, 447, "A", "Choose");
        screen_button(x, 447, "B", "Back");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k) quit_at = plat_ms() + 120000;
        if (k & K_UP) row = (row + COUNT - 1) % COUNT;
        if (k & K_DOWN) row = (row + 1) % COUNT;
        int d = (k & K_RIGHT ? 10 : 0) - (k & K_LEFT ? 10 : 0), b = settings.brightness + d;
        if (d && row == BRIGHT) {
            settings.brightness = b < 10 ? 10 : b > 100 ? 100 : b;
            plat_brightness(settings.brightness);
        }
        if (k & K_A) switch (row) {
        case BACK: leave = GLOVES_ON; break;
        case OVER: over_screen(); quit_at = plat_ms() + 120000; break;
        case OFF: leave = POWER_OFF; break;
        }
        if (leave != STAY || (k & (K_B | K_START | K_MENU)) || plat_ms() > quit_at) {
            settings_save();
            return leave;
        }
    }
}

/* ---- the list ---- */
static void pic_drop(void)
{
    ui_free_image(&pic.im);
    pic.game = -1;
}

/* True: power off */
static bool play(const Game *g)
{
    if (!screen_ready(g->sys)) return false;
    ui_dim(120);
    plat_present(true);
    state_save(false);
    GameEnd e = game_play(g);
    if (e == GAME_LOW_BATTERY) screen_goodbye("The battery is empty");
    if (e == GAME_BROKEN) {
        screen_message("That game won't play", "There may be more about it in Logs on the card.", SAD);
        show_for(2500);
    }
    return e == GAME_POWER_OFF || e == GAME_LOW_BATTERY;
}

static bool run(void)
{
    long long quiet_since = plat_ms(), moved = 0, volume_until = 0, next_look = 0;
    int last_batt = -1, last_minute = -1;
    bool redraw = true, last_charging = false;
    for (;;) {
        long long now = plat_ms();
        unsigned k = plat_poll();
        if (keys_held) quiet_since = now;
        if (now >= next_look) {
            bool c;
            int b = plat_battery(&c);
            Now t;
            plat_now(&t);
            next_look = now + 5000;
            if (b != last_batt || c != last_charging || t.minute != last_minute) redraw = true;
            last_batt = b;
            last_charging = c;
            last_minute = t.minute;
            if (battery_empty()) { screen_goodbye("The battery is empty"); return true; }
        }
        if ((k & K_POWER) || now - quiet_since > NAP_AFTER) {
            state_save(false);
            if (!nap()) return true;
            quiet_since = plat_ms();
            redraw = true;
            continue;
        }
        if (volume_keys(k)) { volume_until = now + 1500; redraw = true; }

        int was = n ? list[at] : -1;
        if (k & K_START) {
            Leave l = options();
            if (l == POWER_OFF) screen_goodbye(NULL);
            if (l != STAY) return l == POWER_OFF;
            redraw = true;
        } else if (k & (K_L1 | K_R1)) {
            tab_go(tab + (k & K_R1 ? 1 : -1));
            redraw = true;
        } else if (k & K_Y) {
            type_name(&find, list);        /* borrows the list */
            tab_go(tab == FAVORITES && find.name[0] ? ALL : tab);
            redraw = true;
        } else if ((k & K_B) && find.name[0]) {
            find.name[0] = 0;
            list_build();
            redraw = true;
        } else if (n) {
            unsigned held = held_on(k);
            if (k & K_UP) at = at ? at - 1 : n - 1;
            if (k & K_DOWN) at = at < n - 1 ? at + 1 : 0;
            if ((held & K_UP) && at > 0) at--;         /* held down, it stops at the end */
            if ((held & K_DOWN) && at < n - 1) at++;
            if ((k | held) & K_LEFT) at = at > ROWS ? at - ROWS : 0;
            if ((k | held) & K_RIGHT) at = at + ROWS < n ? at + ROWS : n - 1;
            if (k & K_X) { favorite_press(); redraw = true; }
            else if (k & K_A) {
                if (play(&games[list[at]])) return true;
                pic_drop();                            /* and may look different */
                quiet_since = plat_ms();
                redraw = true;
            }
        }
        if (at < top) top = at;
        if (at > top + ROWS - 1) top = at - ROWS + 1;
        if ((n ? list[at] : -1) != was) { moved = now; redraw = true; }

        if (n && pic.game != list[at] && plat_ms() - moved > PIC_AFTER) {
            pic_drop();
            pic.im = game_picture(&games[list[at]], PIC_W, PIC_H);
            pic.game = list[at];
            redraw = true;
        }
        if (volume_until && now >= volume_until) { volume_until = 0; redraw = true; state_save(false); }
        if (redraw) {
            draw();
            if (volume_until) screen_volume(state.volume);
            plat_present(true);
            redraw = false;
        }
        plat_sleep(12);
    }
}

bool off_run(void)
{
    list = malloc(ngames * sizeof *list);
    if (!list) return false;
    find = (Find){ 0 };
    tabs_build();
    tab_go(FAVORITES);
    if (!n) tab_go(ALL);
    static Px before[W * H], after[W * H];             /* what is on screen now, and the list */
    memcpy(before, fb, sizeof fb);
    draw();
    memcpy(after, fb, sizeof fb);
    brand_glove_off(before, after);
    bool power_off = run();
    pic_drop();
    free(list);
    return power_off;
}
