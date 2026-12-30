#include "screens.h"
#include "plat.h"
#include "store.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAP_OFF_AFTER 180000               /* ms of screen-off before powering down */

/* ---- bits and pieces ---- */
static void card(int x, int y, int w, int h, int r)
{
    ui_shadow(x, y + 4, w, h, r, 12, C_INK, 60);
    ui_box(x, y, w, h, r, C_WHITE, 255);
}

void screen_volume(int percent)
{
    card(180, 12, 280, 44, 22);
    ui_box(200, 29, 7, 10, 2, C_INK, 255);                  /* a loudspeaker */
    for (int i = 0; i < 9; i++) ui_box(206 + i, 29 - i * 7 / 8, 1, 10 + i * 7 / 8 * 2, 0, C_INK, 255);
    ui_box(228, 28, 212, 12, 6, C_LINE, 255);
    if (percent) ui_box(228, 28, 12 + 200 * percent / 100, 12, 6, C_MITTEN, 255);
}

void screen_battery(int x, int y, int percent, bool charging)
{
    if (percent < 0) return;
    Px c = percent <= BATTERY_LOW && !charging ? C_RED : C_GREEN;
    card(x - 9, y - 8, 66, 40, 20);
    ui_box(x, y, 44, 24, 7, C_INK, 255);
    ui_box(x + 44, y + 7, 4, 10, 2, C_INK, 255);
    ui_box(x + 3, y + 3, 38, 18, 5, C_WHITE, 255);
    int w = 32 * percent / 100;
    ui_box(x + 6, y + 6, w < 4 ? 4 : w, 12, 3, c, 255);
    if (!charging) return;
    static const signed char bolt[16][2] = {               /* from, to: a flash of lightning, row by row */
        {3,6}, {2,6}, {2,5}, {1,5}, {1,4}, {0,4}, {0,9}, {0,9}, {1,9}, {4,8}, {4,7}, {4,7}, {3,6}, {3,5}, {3,4}, {2,3} };
    for (int i = 0; i < 16; i++) ui_box(x + 17 + bolt[i][0], y + 4 + i, bolt[i][1] - bolt[i][0] + 1, 1, 0, C_INK, 255);
}

int screen_button(int x, int y, const char *letter, const char *what)
{
    int w = ui_text_width(letter, 19) + 16;
    if (w < 26) w = 26;
    ui_box(x, y, w, 26, 13, C_INK, 255);
    ui_text(x + w / 2, y + 3, letter, 19, C_WHITE, 0, 0);
    ui_text(x + w + 8, y + 1, what, 21, C_SOFT, -1, 0);
    return x + w + 8 + ui_text_width(what, 21) + 26;
}

/* The top of every grown-ups' screen */
static void heading(const char *title, const char *note)
{
    brand_backdrop(false);
    ui_text(28, 10, title, 32, C_INK, -1, 430);
    if (note) ui_text(28, 47, note, 21, C_SOFT, -1, 584);
    brand_name(W - 28, 13, 27, 1, false);
}

void screen_message(const char *big, const char *small, Mood mood)
{
    brand_backdrop(false);
    brand_mitten(W / 2 + 5, 160, 190, mood == SAD ? -0.08f : 0.14f, mood);
    ui_text(W / 2, 278, big, 50, C_INK, 0, 600);
    if (small) ui_text_wrap(W / 2, 342, small, 26, C_SOFT, 0, 560);
    brand_name(W / 2, 430, 28, 0, false);
}

void screen_time_up(StopReason why)
{
    bool bed = why == STOP_BEDTIME;
    brand_backdrop(bed);
    if (bed) {
        static const short star[][3] = { {90,80,3},{170,150,2},{520,190,3},{570,250,2},{390,50,2},{60,220,2},{240,60,2},{600,60,2} };
        for (int i = 0; i < 8; i++) ui_circle(star[i][0], star[i][1], star[i][2], 0xfff1c2, 220);
        for (int y = 40; y < 140; y++)                     /* a new moon: one circle without another */
            for (int x = 430; x < 530; x++) {
                float in = 44.5f - hypotf(x - 480, y - 90), out = hypotf(x - 500, y - 78) - 37.5f, a = in < out ? in : out;
                ui_put(x, y, C_SUN, a <= 0 ? 0 : a >= 1 ? 255 : (int)(a * 255));
            }
        ui_text(388, 92, "z", 34, 0xb9c6ee, -1, 0);
        ui_text(410, 60, "z", 44, 0xb9c6ee, -1, 0);
        brand_mitten(W / 2 - 8, 170, 180, -0.12f, ASLEEP);
    } else {
        ui_circle(W / 2, 160, 122, C_SUN, 255);
        brand_mitten(W / 2 + 5, 166, 186, 0.14f, HAPPY);
    }
    ui_text(W / 2, 288, bed ? "Time for bed!" : "All done for today!", 50, bed ? C_WHITE : C_INK, 0, 600);
    ui_text(W / 2, 352, "Your games are saved. See you next time!", 26, bed ? 0xb9c6ee : C_SOFT, 0, 600);
    brand_name(W / 2, 430, 28, 0, bed);
}

bool volume_keys(unsigned k)
{
    if (!(k & (K_VOLUP | K_VOLDN))) return false;
    int v = state.volume + (k & K_VOLUP ? 10 : -10);
    state.volume = v < 0 ? 0 : v > 100 ? 100 : v;
    return true;
}

bool battery_empty(void)
{
    bool charging;
    int b = plat_battery(&charging);
    return b >= 0 && b <= 3 && !charging;
}

bool nap(void)
{
    long long off_at = plat_ms() + NAP_OFF_AFTER;
    file_wait();
    plat_screen(false);
    while (plat_ms() < off_at && !battery_empty()) {
        if (plat_poll() & K_POWER) { plat_screen(true); return true; }
        plat_sleep(40);
    }
    return false;
}

/* ---- number pad ---- */
/* Fills pin with 4 digits. False if the person backed out. */
static bool pin_pad(const char *title, const char *note, char pin[8], bool can_leave)
{
    int at = 4, n = 0;                     /* start on the 5 */
    static const char *key[12] = { "1","2","3","4","5","6","7","8","9","Del","0","Back" };
    long long quit_at = plat_ms() + 60000;
    pin[0] = 0;
    for (;;) {
        heading(title, note);
        for (int i = 0; i < 4; i++) {
            ui_circle(W / 2 - 60 + i * 40, 104, 12, i < n ? C_MITTEN : C_SOFT, 255);
            if (i >= n) ui_circle(W / 2 - 60 + i * 40, 104, 9, C_WHITE, 255);
        }
        for (int i = 0; i < 12; i++) {
            int x = 160 + i % 3 * 110, y = 134 + i / 3 * 74;
            bool word = key[i][1];
            if (i == 11 && !can_leave) continue;
            ui_shadow(x, y + 3, 100, 64, 20, 8, C_INK, 55);
            ui_box(x, y, 100, 64, 20, i == at ? C_MITTEN : C_WHITE, 255);
            ui_text(x + 50, y + (word ? 17 : 11), key[i], word ? 26 : 36, i == at ? C_WHITE : word ? C_SOFT : C_INK, 0, 0);
        }
        screen_button(28, 444, "A", "Choose");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k) quit_at = plat_ms() + 60000;
        if (can_leave && plat_ms() > quit_at) return false;
        if (k & K_UP) at = (at + 9) % 12;
        if (k & K_DOWN) at = (at + 3) % 12;
        if (k & K_LEFT) at = at % 3 ? at - 1 : at + 2;
        if (k & K_RIGHT) at = at % 3 < 2 ? at + 1 : at - 2;
        if (k & K_B) { if (n) pin[--n] = 0; else if (can_leave) return false; }
        if (!(k & K_A)) continue;
        if (at == 9) { if (n) pin[--n] = 0; }
        else if (at == 11) { if (can_leave) return false; }
        else { pin[n++] = key[at][0]; pin[n] = 0; }
        if (n == 4) return true;
    }
}

static bool pin_choose(bool can_leave)
{
    char a[8], b[8];
    const char *note = "Grown-ups only: pick 4 numbers";
    for (;;) {
        if (!pin_pad("Make a PIN", note, a, can_leave)) return false;
        if (!pin_pad("Type it once more", NULL, b, true)) { note = "Grown-ups only: pick 4 numbers"; continue; }
        if (!strcmp(a, b)) break;
        note = "Those were different. Try again!";
    }
    strcpy(settings.pin, a);
    settings_save();
    return true;
}

static bool pin_ask(void)
{
    static int wrong;
    static long long locked_until;
    char p[8];
    const char *note = NULL;
    while (settings.pin[0]) {
        if (plat_ms() < locked_until) {
            screen_message("Too many tries", "Wait half a minute, then try again", ASLEEP);
            plat_present(true);
            for (int i = 0; i < 180; i++) { plat_poll(); plat_sleep(16); }
            return false;
        }
        if (!pin_pad("Grown-ups only", note, p, true)) return false;
        if (!strcmp(p, settings.pin)) { wrong = 0; return true; }
        note = "Not quite. Try again!";
        if (++wrong >= 5) { wrong = 0; locked_until = plat_ms() + 30000; }
    }
    return pin_choose(true);
}

/* ---- lists ---- */
/* A white card with n rows, step pixels apart */
static void panel(int y, int n, int step)
{
    card(20, y - 6, W - 40, n * step + 10, 20);
    for (int i = 1; i < n; i++) ui_box(40, y + i * step - 1, W - 80, 1, 0, C_LINE, 255);
}

/* The left half of a row: made smaller, then put on two lines, to stay within room */
static void row_name(int y, bool on, const char *left, int room)
{
    if (on) ui_box(26, y - 1, W - 52, 36, 14, C_MITTEN, 255);
    int size = 25;
    while (size > 18 && ui_text_width(left, size) > room) size--;
    if (size > 18) ui_text(42, y + 4 + (25 - size) / 2, left, size, on ? C_WHITE : C_INK, -1, 0);
    else ui_text_wrap(42, y - 1, left, 18, on ? C_WHITE : C_INK, -1, room);
}

/* dir: the arrows change it */
static void row(int y, bool on, const char *left, const char *right, bool dir)
{
    int end = W - 42;
    row_name(y, on, left, right ? 330 : 550);
    if (!right) return;
    if (on && dir) {
        ui_text(end, y + 4, ">", 25, C_WHITE, 1, 0);
        end -= 24;
        ui_text(end - ui_text_width(right, 25) - 10, y + 4, "<", 25, C_WHITE, 1, 0);
    }
    ui_text(end, y + 4, right, 25, on ? C_WHITE : C_SOFT, 1, 230);
}

static void clock_text(int minutes, char out[16])
{
    int h = minutes / 60, h12 = h % 12 ? h % 12 : 12;
    snprintf(out, 16, "%d:%02d %s", h12, minutes % 60, h < 12 ? "am" : "pm");
}

static int days_in(int y, int m)
{
    static const char d[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && (y % 4 == 0 && (y % 100 || y % 400 == 0)) ? 29 : d[m - 1];
}

static void clock_screen(const char *note)
{
    static const char *mon[] = { "January", "February", "March", "April", "May", "June", "July", "August",
                                 "September", "October", "November", "December" };
    Now n;
    plat_now(&n);
    int v[5] = { n.day / 10000, n.day / 100 % 100, n.day % 100, n.minute / 60, n.minute % 60 }, at = 0;
    if (v[0] < 2026) v[0] = 2026;
    for (;;) {
        char s[5][16];
        snprintf(s[0], 16, "%d", v[0]);
        snprintf(s[1], 16, "%s", mon[v[1] - 1]);
        snprintf(s[2], 16, "%d", v[2]);
        snprintf(s[3], 16, "%d %s", v[3] % 12 ? v[3] % 12 : 12, v[3] < 12 ? "am" : "pm");
        snprintf(s[4], 16, "%02d", v[4]);
        static const char *name[] = { "Year", "Month", "Day", "Hour", "Minutes" };
        heading("Date and time", note);
        panel(94, 6, 46);
        for (int i = 0; i < 5; i++) row(94 + 5 + i * 46, i == at, name[i], s[i], true);
        row(94 + 5 + 5 * 46, at == 5, "Save", NULL, false);
        screen_button(screen_button(28, 444, "<  >", "Change"), 444, "B", "Leave it");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k & K_UP) at = (at + 5) % 6;
        if (k & K_DOWN) at = (at + 1) % 6;
        int d = (k & K_RIGHT ? 1 : 0) - (k & K_LEFT ? 1 : 0);
        if (at == 0) { v[0] += d; if (v[0] < 2026) v[0] = 2026; if (v[0] > 2099) v[0] = 2099; }
        if (at == 1) v[1] = (v[1] - 1 + d + 12) % 12 + 1;
        int dim = days_in(v[0], v[1]);
        if (at == 2) v[2] = (v[2] - 1 + d + dim) % dim + 1;
        if (v[2] > dim) v[2] = dim;
        if (at == 3) v[3] = (v[3] + d + 24) % 24;
        if (at == 4) v[4] = (v[4] + d + 60) % 60;
        if (k & K_B) return;
        if ((k & K_A) && at < 5) at++;
        else if (k & K_A) {
            plat_set_clock(v[0], v[1], v[2], v[3], v[4]);
            /* The day may have moved either way: count what was played against the new one. */
            plat_now(&n);
            state.usage.day = n.day;
            state.usage.bed_pass_until = 0;
            state_save(false);
            return;
        }
    }
}

static void games_screen(void)
{
    int at = 0, top = 0;
    bool changed = false;
    for (;;) {
        bool any = false;                      /* X takes them all off, or puts them all on when none is left */
        for (int i = 0; i < ngames; i++) any |= !games[i].hidden;
        heading("Games on the shelf", NULL);
        int shown = ngames < 8 ? ngames : 8;
        panel(62, shown, 45);
        for (int i = top; i < ngames && i < top + 8; i++) {
            int y = 62 + 4 + (i - top) * 45;
            Px soft = i == at ? C_WHITE : C_SOFT;
            row_name(y, i == at, games[i].name, 255);
            ui_text(308, y + 8, games[i].sys->label, 18, soft, -1, 150);
            ui_text(W - 42, y + 5, games[i].hidden ? "Hidden" : "On the shelf", 23, soft, 1, 0);
        }
        screen_button(screen_button(screen_button(28, 444, "A", "Show or hide"), 444, "X", any ? "Hide all" : "Show all"), 444, "B", "Done");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k & K_UP) at = at ? at - 1 : ngames - 1;
        if (k & K_DOWN) at = at < ngames - 1 ? at + 1 : 0;
        if (k & K_L1) at = at > 8 ? at - 8 : 0;
        if (k & K_R1) at = at + 8 < ngames ? at + 8 : ngames - 1;
        if (at < top) top = at;
        if (at > top + 7) top = at - 7;
        if (k & (K_A | K_LEFT | K_RIGHT)) { games[at].hidden = !games[at].hidden; changed = true; }
        else if (k & K_X) {
            for (int i = 0; i < ngames; i++) games[i].hidden = any;
            changed = true;
        }
        if (k & (K_B | K_MENU)) break;
    }
    if (changed) settings_save();
}

/* Only the games that were left somewhere. It takes A twice: there is no way back. */
static void over_screen(void)
{
    int *list = malloc(ngames * sizeof *list + 1), n = 0, at = 0, top = 0;
    bool sure = false;
    long long quit_at = plat_ms() + 120000;
    for (int i = 0; list && i < ngames; i++) if (progress_kept(&games[i])) list[n++] = i;
    for (;;) {
        heading("Start a game over", !n ? "No game has been left halfway" :
                game_built_in(&games[list[at]]) ? "The best score goes too" : "The game's own saves are kept");
        if (n) panel(94, n < 7 ? n : 7, 48);
        for (int i = top; i < n && i < top + 7; i++) {
            const Game *g = &games[list[i]];
            int y = 94 + 5 + (i - top) * 48;
            Px soft = i == at ? C_WHITE : C_SOFT;
            row_name(y, i == at, g->name, 255);
            ui_text(308, y + 8, g->sys->label, 18, soft, -1, 130);
            ui_text(W - 42, y + 5, !progress_kept(g) ? "Starts over" : sure && i == at ? "Sure?" : "Left halfway", 23, soft, 1, 0);
        }
        int x = 28;
        if (n && progress_kept(&games[list[at]])) x = screen_button(x, 444, "A", sure ? "Yes, start over" : "Start over");
        screen_button(x, 444, "B", sure ? "No" : "Done");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k) quit_at = plat_ms() + 120000;
        if ((k & K_MENU) || plat_ms() > quit_at) break;
        if (k & K_B) { if (!sure) break; sure = false; continue; }
        if (!n) continue;
        int was = at;
        if (k & K_UP) at = at ? at - 1 : n - 1;
        if (k & K_DOWN) at = at < n - 1 ? at + 1 : 0;
        if (k & K_L1) at = at > 7 ? at - 7 : 0;
        if (k & K_R1) at = at + 7 < n ? at + 7 : n - 1;
        if (at < top) top = at;
        if (at > top + 6) top = at - 6;
        if (at != was) sure = false;
        else if ((k & K_A) && progress_kept(&games[list[at]])) {
            if (sure) progress_forget(&games[list[at]]);
            sure = !sure;
        }
    }
    free(list);
}

static int step_in(const int *list, int n, int now, int d)
{
    int i = 0;
    while (i < n - 1 && list[i] < now) i++;
    i += d;
    return list[i < 0 ? 0 : i >= n ? n - 1 : i];
}

bool parent_menu(void)
{
    static const int minutes[] = { 0, 15, 30, 45, 60, 75, 90, 120, 150, 180, 240 };
    enum { EXTRA, DAILY, BED, WAKE, LOUD, BRIGHT, GAMES, OVER, CLOCK, PIN, OFF, COUNT };
    Limits *l = &settings.limits;
    int at = 0, given = 0;
    long long quit_at = plat_ms() + 120000;    /* don't leave this open for small hands */
    if (!pin_ask()) return false;
    Now now;
    plat_now(&now);
    if (!now.valid) clock_screen("Set this once and the handheld remembers it");
    for (;;) {
        char s[COUNT][32] = {{0}};
        Now n;
        plat_now(&n);
        policy_roll_day(&state.usage, &n);
        bool bed = l->bed_start != l->bed_end;
        int left = policy_remaining(l, &state.usage, &n, NULL);
        if (given) snprintf(s[EXTRA], 32, "+%d minutes", given);
        else snprintf(s[EXTRA], 32, left == UNLIMITED ? "No limit now" : "%d min left", (left + 59) / 60);
        if (l->daily_min) snprintf(s[DAILY], 32, "%d minutes", l->daily_min); else strcpy(s[DAILY], "No limit");
        if (bed) { clock_text(l->bed_start, s[BED]); clock_text(l->bed_end, s[WAKE]); }
        else { strcpy(s[BED], "Off"); strcpy(s[WAKE], "-"); }
        snprintf(s[LOUD], 32, "%d%%", settings.max_volume);
        snprintf(s[BRIGHT], 32, "%d%%", settings.brightness);
        snprintf(s[GAMES], 32, "%d", ngames);
        if (n.valid) clock_text(n.minute, s[CLOCK]); else strcpy(s[CLOCK], "Please set");
        static const char *name[COUNT] = { "Give 15 more minutes", "Play time each day", "Bedtime", "Wake-up time",
            "Loudest volume", "Brightness", "Choose games", "Start a game over", "Date and time", "Change PIN", "Turn off" };
        heading("For grown-ups", NULL);
        panel(55, COUNT, 34);
        for (int i = 0; i < COUNT; i++) row(55 + i * 34, i == at, name[i], s[i][0] ? s[i] : NULL, i >= DAILY && i <= BRIGHT);
        screen_button(screen_button(screen_button(28, 446, "<  >", "Change"), 446, "A", "Choose"), 446, "B", "Done");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k) quit_at = plat_ms() + 120000;
        if (k & K_UP) at = (at + COUNT - 1) % COUNT;
        if (k & K_DOWN) at = (at + 1) % COUNT;
        int d = (k & K_RIGHT ? 1 : 0) - (k & K_LEFT ? 1 : 0);
        if (d) switch (at) {
        case DAILY: l->daily_min = step_in(minutes, 11, l->daily_min, d); break;
        case BED:                          /* off, then 5:00 pm to 11:45 pm */
            if (!bed) { if (d > 0) { l->bed_start = 17 * 60; l->bed_end = 7 * 60; } }
            else if (l->bed_start + d * 15 < 17 * 60) l->bed_start = l->bed_end = 0;
            else if (l->bed_start + d * 15 < 24 * 60) l->bed_start += d * 15;
            break;
        case WAKE:
            if (bed && l->bed_end + d * 15 >= 4 * 60 && l->bed_end + d * 15 <= 12 * 60) l->bed_end += d * 15;
            break;
        case LOUD: settings.max_volume += d * 10;
            if (settings.max_volume < 10) settings.max_volume = 10;
            if (settings.max_volume > 100) settings.max_volume = 100;
            break;
        case BRIGHT: settings.brightness += d * 10;
            if (settings.brightness < 10) settings.brightness = 10;
            if (settings.brightness > 100) settings.brightness = 100;
            plat_brightness(settings.brightness);
            break;
        }
        if (k & K_A) switch (at) {
        case EXTRA:
            if (left == UNLIMITED) break;
            policy_give_extra(l, &state.usage, &n, 15 * 60);
            given += 15;
            break;
        case GAMES: games_screen(); break;
        case OVER: over_screen(); break;
        case CLOCK: clock_screen("Bedtime and daily play time need this"); break;
        case PIN: pin_choose(true); break;
        case OFF: settings_save(); state_save(false); return true;
        }
        if ((k & (K_B | K_MENU)) || plat_ms() > quit_at) {
            settings_save();
            state_save(false);
            return false;
        }
    }
}
