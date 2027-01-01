#include "screens.h"
#include "plat.h"
#include "store.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define NAP_OFF_AFTER 180000               /* ms of screen-off before powering down */

/* ---- bits and pieces ---- */
const Theme *theme(void)
{
    static const Theme kids = { C_INK, C_SOFT, C_WHITE, C_LINE, C_MITTEN, C_INK, C_INK, C_SOFT };
    static const Theme grown = { 0x27303d, 0x5b6470, 0xf8f6f1, 0xe3e1dc, 0x8f5d3f, 0x141a24, C_WHITE, 0xf0f3f7 };
    return gloves_off ? &grown : &kids;
}

void screen_backdrop(void)
{
    if (gloves_off) brand_suit(); else brand_backdrop(false);
}

int screen_round(int r) { return gloves_off ? r / 3 : r; }

void screen_card(int x, int y, int w, int h, int r)
{
    r = screen_round(r);
    ui_shadow(x, y + 4, w, h, r, 12, theme()->shadow, 60);
    ui_box(x, y, w, h, r, theme()->panel, 255);
}

void screen_volume(int percent)
{
    screen_card(180, 12, 280, 44, 22);
    ui_box(200, 29, 7, 10, 2, theme()->ink, 255);                  /* a loudspeaker */
    for (int i = 0; i < 9; i++) ui_box(206 + i, 29 - i * 7 / 8, 1, 10 + i * 7 / 8 * 2, 0, theme()->ink, 255);
    ui_box(228, 28, 212, 12, screen_round(6), theme()->line, 255);
    if (percent) ui_box(228, 28, 12 + 200 * percent / 100, 12, screen_round(6), theme()->accent, 255);
}

void screen_battery(int x, int y, int percent, bool charging)
{
    if (percent < 0) return;
    Px c = percent <= BATTERY_LOW && !charging ? C_RED : C_GREEN;
    screen_card(x - 9, y - 8, 66, 40, 20);
    ui_box(x, y, 44, 24, gloves_off ? 4 : 7, theme()->ink, 255);
    ui_box(x + 44, y + 7, 4, 10, 2, theme()->ink, 255);
    ui_box(x + 3, y + 3, 38, 18, gloves_off ? 2 : 5, theme()->panel, 255);
    int w = 32 * percent / 100;
    ui_box(x + 6, y + 6, w < 4 ? 4 : w, 12, gloves_off ? 1 : 3, c, 255);
    if (!charging) return;
    static const signed char bolt[16][2] = {               /* from, to: a flash of lightning, row by row */
        {3,6}, {2,6}, {2,5}, {1,5}, {1,4}, {0,4}, {0,9}, {0,9}, {1,9}, {4,8}, {4,7}, {4,7}, {3,6}, {3,5}, {3,4}, {2,3} };
    for (int i = 0; i < 16; i++) ui_box(x + 17 + bolt[i][0], y + 4 + i, bolt[i][1] - bolt[i][0] + 1, 1, 0, theme()->ink, 255);
}

int screen_button(int x, int y, const char *letter, const char *what)
{
    int w = ui_text_width(letter, 19) + 16;
    if (w < 26) w = 26;
    ui_box(x, y, w, 26, screen_round(13), theme()->ink, 255);
    ui_text(x + w / 2, y + 3, letter, 19, theme()->panel, 0, 0);
    ui_text(x + w + 8, y + 1, what, 21, theme()->on_soft, -1, 0);
    return x + w + 8 + ui_text_width(what, 21) + 26;
}

/* The top of every grown-ups' screen */
void screen_heading(const char *title, const char *note)
{
    screen_backdrop();
    ui_text(28, 10, title, 32, theme()->on, -1, 430);
    if (note) ui_text(28, 47, note, 21, theme()->on_soft, -1, 584);
    if (gloves_off) ui_text(W - 28, 16, "Gloves Off", 22, theme()->on_soft, 1, 0);
    else brand_name(W - 28, 13, 27, 1, false);
}

void screen_message(const char *big, const char *small, Mood mood)
{
    screen_backdrop();
    if (gloves_off) {                      /* no faces for grown-ups */
        ui_text(W / 2, 180, big, 36, theme()->on, 0, 600);
        if (small) ui_text_wrap(W / 2, 234, small, 22, theme()->on_soft, 0, 560);
        return;
    }
    brand_mitten(W / 2 + 5, 160, 190, mood == SAD ? -0.08f : 0.14f, mood);
    ui_text(W / 2, 278, big, 50, theme()->ink, 0, 600);
    if (small) ui_text_wrap(W / 2, 342, small, 26, theme()->soft, 0, 560);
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

void show_for(int ms)
{
    plat_present(true);
    for (long long end = plat_ms() + ms; plat_ms() < end;) { plat_poll(); plat_sleep(16); }
}

void screen_goodbye(const char *why)
{
    screen_message(gloves_off ? "Switching off" : "Bye bye!", why, HAPPY);
    show_for(1200);
    state_save(false);
}

bool screen_ready(const System *sys)
{
    char missing[64], s[200];
    if (bios_ready(sys, missing)) return true;
    snprintf(s, sizeof s, "%s%s games need a file called %s. See READ ME on the card.", gloves_off ? "" : "Grown-ups: ", sys->label, missing);
    screen_message("Not ready yet", s, SAD);
    show_for(4000);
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
        screen_heading(title, note);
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
void screen_panel(int y, int n, int step)
{
    screen_card(20, y - 6, W - 40, n * step + 10, 20);
    for (int i = 1; i < n; i++) ui_box(40, y + i * step - 1, W - 80, 1, 0, theme()->line, 255);
}

/* The left half of a row: made smaller, then put on two lines, to stay within room */
static void row_name(int y, bool on, const char *left, int room)
{
    if (on) ui_box(26, y - 1, W - 52, 36, screen_round(14), theme()->accent, 255);
    int size = 25;
    while (size > 18 && ui_text_width(left, size) > room) size--;
    if (size > 18) ui_text(42, y + 4 + (25 - size) / 2, left, size, on ? C_WHITE : theme()->ink, -1, 0);
    else ui_text_wrap(42, y - 1, left, 18, on ? C_WHITE : theme()->ink, -1, room);
}

/* dir: the arrows change it */
void screen_row(int y, bool on, const char *left, const char *right, bool dir)
{
    int end = W - 42;
    row_name(y, on, left, right ? 330 : 550);
    if (!right) return;
    if (on && dir) {
        ui_text(end, y + 4, ">", 25, C_WHITE, 1, 0);
        end -= 24;
        ui_text(end - ui_text_width(right, 25) - 10, y + 4, "<", 25, C_WHITE, 1, 0);
    }
    ui_text(end, y + 4, right, 25, on ? C_WHITE : theme()->soft, 1, 230);
}

void clock_text(int minutes, char out[16])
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
        screen_heading("Date and time", note);
        screen_panel(94, 6, 46);
        for (int i = 0; i < 5; i++) screen_row(94 + 5 + i * 46, i == at, name[i], s[i], true);
        screen_row(94 + 5 + 5 * 46, at == 5, "Save", NULL, false);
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

/* ---- choosing games ---- */
#define ARROWS (K_UP | K_DOWN | K_LEFT | K_RIGHT)
#define LIST_ROWS 8

/* The arrows that have been down long enough to count as pressed again */
unsigned held_on(unsigned pressed)
{
    static long long next;
    long long now = plat_ms();
    unsigned dir = keys_held & ARROWS;
    if (!dir || (pressed & ARROWS)) { next = now + 400; return 0; }
    if (now < next) return 0;
    next = now + 60;
    return dir;
}

/* Only small letters and digits are left, and letters lose their accents: "Pokémon: Red" is "pokemonred" */
static void fold(const char *s, char *out, size_t size)
{
    static const char plain[] = "aaaaaaaceeeeiiiidnooooo ouuuuypsaaaaaaaceeeeiiiidnooooo ouuuuypy";     /* U+00C0 to U+00FF */
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && n + 1 < size; p++) {
        int c = *p;
        if (c == 0xc3 && p[1] >= 0x80 && p[1] <= 0xbf) c = plain[*++p - 0x80];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out[n++] = c;
    }
    out[n] = 0;
}

/* Puts the places in games[] of those that fit into list. Returns how many. */
int find_games(const Find *f, int *list)
{
    char want[sizeof f->name], name[sizeof games->name];
    int n = 0;
    fold(f->name, want, sizeof want);
    for (int i = 0; i < ngames; i++) {
        if ((f->sys && games[i].sys != f->sys) || (f->on_shelf && games[i].hidden)) continue;
        fold(games[i].name, name, sizeof name);
        if (strstr(name, want)) list[n++] = i;
    }
    return n;
}

/* "12 of 340 games: "mar", Game Boy, on the shelf" */
static void find_note(const Find *f, int n, char out[128])
{
    if (!f->name[0] && !f->sys && !f->on_shelf) { snprintf(out, 128, "%d game%s", ngames, ngames == 1 ? "" : "s"); return; }
    int k = snprintf(out, 128, "%d of %d game%s", n, ngames, ngames == 1 ? "" : "s");
    const char *between = ": ";
    if (f->name[0]) { k += snprintf(out + k, 128 - k, "%s\"%s\"", between, f->name); between = ", "; }
    if (f->sys) { k += snprintf(out + k, 128 - k, "%s%s", between, f->sys->label); between = ", "; }
    if (f->on_shelf) snprintf(out + k, 128 - k, "%son the shelf", between);
}

/* Letters to pick from. The list for counting is lent. */
void type_name(Find *f, int *list)
{
    enum { COLS = 10, KEYS = 40, SPACE = 37, DEL, DONE, CLEAR = 29 };
    static const char letters[] = "1234567890QWERTYUIOPASDFGHJKL ZXCVBNM";
    int at = 10;
    for (;;) {
        char note[128], shown[sizeof f->name + 1];
        int n = find_games(f, list), len = strlen(f->name);
        find_note(f, n, note);
        screen_heading("Name", note);
        screen_card(28, 84, W - 56, 50, 16);
        snprintf(shown, sizeof shown, "%s_", f->name);
        ui_text(46, 93, shown, 30, theme()->ink, -1, 0);
        for (int i = 0; i < KEYS; i++) {
            int x = 28 + i % COLS * 59, y = 150 + i / COLS * 56;
            char one[2] = { i < SPACE ? letters[i] : 0, 0 };
            const char *word = i == SPACE ? "Space" : i == DEL ? "Del" : i == DONE ? "Done" : i == CLEAR ? "Clear" : NULL;
            ui_shadow(x, y + 3, 53, 48, screen_round(14), 8, theme()->shadow, 55);
            ui_box(x, y, 53, 48, screen_round(14), i == at ? theme()->accent : theme()->panel, 255);
            ui_text(x + 26, y + (word ? 13 : 7), word ? word : one, word ? 18 : 28, i == at ? C_WHITE : word ? theme()->soft : theme()->ink, 0, 0);
        }
        for (int i = 0; i < n && i < 2; i++) ui_text(W / 2, 378 + i * 28, games[list[i]].name, 22, theme()->on_soft, 0, 560);
        screen_button(screen_button(screen_button(28, 444, "A", "Type"), 444, "B", len ? "Delete" : "Back"), 444, "START", "Done");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        k |= held_on(k);
        if (k & K_UP) at = (at + KEYS - COLS) % KEYS;
        if (k & K_DOWN) at = (at + COLS) % KEYS;
        if (k & K_LEFT) at = at % COLS ? at - 1 : at + COLS - 1;
        if (k & K_RIGHT) at = at % COLS < COLS - 1 ? at + 1 : at - COLS + 1;
        if ((k & (K_START | K_MENU)) || ((k & K_A) && at == DONE) || ((k & K_B) && !len)) return;
        if ((k & K_B) || ((k & K_A) && at == DEL)) { if (len) f->name[len - 1] = 0; }
        else if (!(k & K_A)) continue;
        else if (at == CLEAR) f->name[0] = 0;
        else if (len + 1 < (int)sizeof f->name && !(at == SPACE && !len)) {
            f->name[len] = at == SPACE ? ' ' : letters[at];
            f->name[len + 1] = 0;
        }
    }
}

static int by_label(const void *a, const void *b)
{
    return strcasecmp((*(const System *const *)a)->label, (*(const System *const *)b)->label);
}

/* Which games to list */
static void find_screen(Find *f, int *list)
{
    enum { NAME, SYS, SHELF, ALL, COUNT };
    const System *sys[64] = { NULL };      /* those there are games for, after "All" */
    int nsys = 1, at = 0, now = 0;
    for (int i = 0; i < ngames; i++) {
        int j = 1;
        while (j < nsys && sys[j] != games[i].sys) j++;
        if (j == nsys && nsys < 64) sys[nsys++] = games[i].sys;
    }
    qsort(sys + 1, nsys - 1, sizeof *sys, by_label);
    while (now < nsys - 1 && sys[now] != f->sys) now++;
    for (;;) {
        char note[128];
        find_note(f, find_games(f, list), note);
        screen_heading("Find games", note);
        screen_panel(94, COUNT, 46);
        screen_row(99 + NAME * 46, at == NAME, "Name", f->name[0] ? f->name : "Any", false);
        screen_row(99 + SYS * 46, at == SYS, "Console", f->sys ? f->sys->label : "All", true);
        screen_row(99 + SHELF * 46, at == SHELF, "Show", f->on_shelf ? "On the shelf" : "All games", true);
        screen_row(99 + ALL * 46, at == ALL, "Start again with all games", NULL, false);
        int x = 28;
        if (at == SYS || at == SHELF) x = screen_button(x, 444, "<  >", "Change");
        else x = screen_button(x, 444, "A", at == NAME ? "Type" : "Choose");
        screen_button(x, 444, "B", "Show games");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        k |= held_on(k);
        if (k & K_UP) at = (at + COUNT - 1) % COUNT;
        if (k & K_DOWN) at = (at + 1) % COUNT;
        int d = (k & (K_RIGHT | K_A) ? 1 : 0) - (k & K_LEFT ? 1 : 0);
        if (d && at == SYS) { now = (now + d + nsys) % nsys; f->sys = sys[now]; }
        if (d && at == SHELF) f->on_shelf = !f->on_shelf;
        if ((k & K_A) && at == NAME) type_name(f, list);
        if ((k & K_A) && at == ALL) { *f = (Find){ 0 }; now = 0; }
        if (k & (K_B | K_Y | K_MENU)) return;
    }
}

static void games_screen(void)
{
    int *list = malloc(ngames * sizeof *list + 1), at = 0, top = 0;
    if (!list) return;
    Find find = { 0 };
    int n = find_games(&find, list);           /* a game hidden here stays in sight until the next search */
    bool changed = false;
    for (;;) {
        char note[128];
        bool any = false;                      /* X takes all in the list off, or puts them on when none is left */
        for (int i = 0; i < n; i++) any |= !games[list[i]].hidden;
        find_note(&find, n, note);
        screen_heading("Games on the shelf", note);
        if (n) screen_panel(84, n < LIST_ROWS ? n : LIST_ROWS, 43);
        else ui_text(W / 2, 220, "No games like that", 34, theme()->on, 0, 0);
        for (int i = top; i < n && i < top + LIST_ROWS; i++) {
            const Game *g = &games[list[i]];
            int y = 84 + 3 + (i - top) * 43;
            Px soft = i == at ? C_WHITE : theme()->soft;
            row_name(y, i == at, g->name, 255);
            ui_text(308, y + 8, g->sys->label, 18, soft, -1, 150);
            ui_text(W - 42, y + 5, g->hidden ? "Hidden" : "On the shelf", 23, soft, 1, 0);
        }
        int x = 28;
        if (n) x = screen_button(screen_button(x, 444, "A", "Show or hide"), 444, "X",
                any ? n < ngames ? "Hide these" : "Hide all" : n < ngames ? "Show these" : "Show all");
        screen_button(screen_button(x, 444, "Y", "Find"), 444, "B", "Done");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll(), held = held_on(k);
        if (k & (K_B | K_MENU)) break;
        if (k & K_Y) {
            int was = n ? list[at] : -1;
            find_screen(&find, list);
            n = find_games(&find, list);
            at = top = 0;
            for (int i = 0; i < n; i++) if (list[i] == was) at = i;
            if (at >= LIST_ROWS) top = at - LIST_ROWS / 2;
            if (top > n - LIST_ROWS) top = n > LIST_ROWS ? n - LIST_ROWS : 0;
            continue;
        }
        if (!n) continue;
        if (k & K_UP) at = at ? at - 1 : n - 1;
        if (k & K_DOWN) at = at < n - 1 ? at + 1 : 0;
        if ((held & K_UP) && at > 0) at--;     /* held down, it stops at the end */
        if ((held & K_DOWN) && at < n - 1) at++;
        if ((k | held) & (K_L1 | K_LEFT)) at = at > LIST_ROWS ? at - LIST_ROWS : 0;
        if ((k | held) & (K_R1 | K_RIGHT)) at = at + LIST_ROWS < n ? at + LIST_ROWS : n - 1;
        if (at < top) top = at;
        if (at > top + LIST_ROWS - 1) top = at - LIST_ROWS + 1;
        if (k & K_A) { games[list[at]].hidden = !games[list[at]].hidden; changed = true; }
        else if (k & K_X) {
            for (int i = 0; i < n; i++) games[list[i]].hidden = any;
            changed = true;
        }
    }
    free(list);
    if (changed) settings_save();
}

/* Only the games that were left somewhere. It takes A twice: there is no way back. */
void over_screen(void)
{
    int *list = malloc(ngames * sizeof *list + 1), n = 0, at = 0, top = 0;
    bool sure = false;
    long long quit_at = plat_ms() + 120000;
    for (int i = 0; list && i < ngames; i++) if (progress_kept(&games[i])) list[n++] = i;
    for (;;) {
        screen_heading("Start a game over", !n ? "No game has been left halfway" :
                game_built_in(&games[list[at]]) ? "The best score goes too" : "The game's own saves are kept");
        if (n) screen_panel(94, n < 7 ? n : 7, 48);
        for (int i = top; i < n && i < top + 7; i++) {
            const Game *g = &games[list[i]];
            int y = 94 + 5 + (i - top) * 48;
            Px soft = i == at ? C_WHITE : theme()->soft;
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

/* Lends the second card to a computer. The handheld stays awake, and can't read the card meanwhile.
 * Or the part of the first one with the system, for an update. True: turn off, to start the new one. */
static bool usb_screen(bool system)
{
    enum { NO_CABLE_FOR = 600000 };        /* ms */
    screen_message("One moment", NULL, HAPPY);
    plat_present(true);
    file_wait();
    settings_save();                       /* the list of games is made anew below */
    ShareStart start = plat_share_start(system);
    long long quit_at = plat_ms() + NO_CABLE_FOR;
    if (start != SHARE_OK) {
        if (start == SHARE_NO_CARD) screen_message("No second card", "Put one into slot TF2 while the handheld is off", SAD);
        else screen_message("That didn't work", "Switch the handheld off and on, then try again", SAD);
        screen_button(28, 444, "B", "Back");
        plat_present(true);
        for (long long end = plat_ms() + 60000; plat_ms() < end && !(plat_poll() & (K_A | K_B | K_MENU));) plat_sleep(16);
        return false;
    }
    bool sure = false, redraw = true, ejected = false;
    for (Share was = SHARE_WAITING;;) {
        Share s = plat_share_state();
        if ((ejected = s == SHARE_EJECTED) || battery_empty()) break;
        if (s != was) { was = s; sure = false; redraw = true; }
        if (s == SHARE_CONNECTED) quit_at = plat_ms() + NO_CABLE_FOR;
        else if (plat_ms() > quit_at) break;
        if (redraw) {                      /* only then: copying needs the processor */
            if (sure) screen_message("Not ejected yet", "Stopping now can damage what is on the card. Eject the drive on the computer first.", SAD);
            else if (s == SHARE_CONNECTED) screen_message("Connected", system ? "Run the updater on the computer, then eject the drive KGBOOT there"
                    : "Copy games onto the drive, then eject it on the computer", HAPPY);
            else screen_message("Plug in the cable", system ? "The system shows up on the computer as a drive called KGBOOT"
                    : "The second card shows up on the computer as a drive", HAPPY);
            if (sure) screen_button(screen_button(28, 444, "A", "Stop"), 444, "B", "Back");
            else screen_button(28, 444, "B", "Stop");
            plat_present(true);
            redraw = false;
        }
        plat_sleep(30);
        unsigned k = plat_poll();
        if (sure) {
            if (k & K_A) break;
            if (k & (K_B | K_MENU)) { sure = false; redraw = true; }
        } else if (k & (K_B | K_MENU)) {
            if (s != SHARE_CONNECTED) break;
            sure = redraw = true;
        }
    }
    if (system) {
        plat_share_stop();
        if (!ejected) return false;
        screen_message("Almost done", "If the updater is done, turn the handheld off and on again to start the new version", HAPPY);
        screen_button(screen_button(28, 444, "A", "Turn off"), 444, "B", "Back");
        plat_present(true);
        for (long long end = plat_ms() + 60000; plat_ms() < end;) {
            plat_sleep(16);
            unsigned k = plat_poll();
            if (k & K_A) return true;
            if (k & (K_B | K_MENU)) break;
        }
        return false;
    }
    screen_message("One moment", "Looking for new games", HAPPY);
    plat_present(true);
    bool readable = plat_share_stop();
    library_scan();
    if (!readable) {
        screen_message("Can't read the card", "It needs to be formatted as exFAT or FAT32", SAD);
        plat_present(true);
        for (long long end = plat_ms() + 5000; plat_ms() < end && !(plat_poll() & (K_A | K_B | K_MENU));) plat_sleep(16);
    }
    return false;
}

static int step_in(const int *list, int n, int now, int d)
{
    int i = 0;
    while (i < n - 1 && list[i] < now) i++;
    i += d;
    return list[i < 0 ? 0 : i >= n ? n - 1 : i];
}

ParentEnd parent_menu(void)
{
    static const int minutes[] = { 0, 15, 30, 45, 60, 75, 90, 120, 150, 180, 240 };
    enum { GLOVES, EXTRA, DAILY, BED, WAKE, LOUD, BRIGHT, GAMES, OVER, USB, UPDATE, CLOCK, PIN, OFF, COUNT };
    Limits *l = &settings.limits;
    int at = 0, given = 0;
    long long quit_at = plat_ms() + 120000;    /* don't leave this open for small hands */
    if (!pin_ask()) return PARENT_DONE;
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
        strcpy(s[GLOVES], "Play yourself");
        static const char *name[COUNT] = { "Take the gloves off", "Give 15 more minutes", "Play time each day", "Bedtime",
            "Wake-up time", "Loudest volume", "Brightness", "Choose games", "Start a game over", "Copy games by USB",
            "Update by USB", "Date and time", "Change PIN", "Turn off" };
        screen_heading("For grown-ups", NULL);
        screen_panel(53, COUNT, 27);
        for (int j = 0; j < COUNT; j++) {  /* the chosen one first: it is higher than a row, and would cover letters */
            int i = (at + j) % COUNT;
            screen_row(53 + i * 27, i == at, name[i], s[i][0] ? s[i] : NULL, i >= DAILY && i <= BRIGHT);
        }
        screen_button(screen_button(screen_button(28, 446, "<  >", "Change"), 446, "A", "Choose"), 446, "B", "Done");
        plat_present(true);
        plat_sleep(5);
        unsigned k = plat_poll();
        if (k) quit_at = plat_ms() + 120000;
        else if (at == GLOVES) brand_glove_prepare(8);        /* so that it starts at once. In small steps: buttons are not read meanwhile */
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
        case USB:
        case UPDATE:
            if (usb_screen(at == UPDATE)) { settings_save(); state_save(false); return PARENT_POWER_OFF; }
            quit_at = battery_empty() ? 0 : plat_ms() + 120000;
            break;
        case CLOCK: clock_screen("Bedtime and daily play time need this"); break;
        case PIN: pin_choose(true); break;
        case GLOVES: settings_save(); state_save(false); return PARENT_GLOVES_OFF;
        case OFF: settings_save(); state_save(false); return PARENT_POWER_OFF;
        }
        if ((k & (K_B | K_MENU)) || plat_ms() > quit_at) {
            settings_save();
            state_save(false);
            return PARENT_DONE;
        }
    }
}
