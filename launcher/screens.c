#include "screens.h"
#include "plat.h"
#include "store.h"
#include <stdio.h>
#include <string.h>

#define NAP_OFF_AFTER 180000               /* ms of screen-off before powering down */
#define DARK 0x2b2d6e

/* ---- bits and pieces ---- */
void screen_volume(int percent)
{
    ui_box(190, 14, 260, 40, 20, C_CARD, 235);
    ui_box(212, 28, 216, 12, 6, 0x23255c, 255);
    if (percent) ui_box(212, 28, 12 + 204 * percent / 100, 12, 6, C_SUN, 255);
}

void screen_battery(int x, int y, int percent, bool charging)
{
    if (percent < 0) return;
    Px c = charging ? C_SUN : percent <= 15 ? C_RED : C_GREEN;
    ui_box(x, y, 44, 24, 7, C_INK, 255);
    ui_box(x + 44, y + 7, 4, 10, 2, C_INK, 255);
    ui_box(x + 3, y + 3, 38, 18, 5, DARK, 255);
    int w = 32 * percent / 100;
    ui_box(x + 6, y + 6, w < 4 ? 4 : w, 12, 3, c, 255);
}

int screen_button_width(const char *letter, const char *what)
{
    int b = ui_text_width(letter, 20) + 16;
    return (b < 28 ? 28 : b) + 8 + ui_text_width(what, 22);
}

void screen_button(int x, int y, const char *letter, const char *what)
{
    int w = ui_text_width(letter, 20) + 16;
    if (w < 28) w = 28;
    ui_box(x, y, w, 28, 14, C_INK, 255);
    ui_text(x + w / 2, y + 4, letter, 20, DARK, 0, 0);
    ui_text(x + w + 8, y + 2, what, 22, C_SOFT, -1, 0);
}

void screen_message(const char *big, const char *small, Px glow)
{
    ui_clear(C_BG1, C_BG2);
    ui_face(W / 2, 170, 64, glow, DARK, glow == C_RED ? -1 : 1);
    ui_text(W / 2, 262, big, 44, C_INK, 0, 600);
    if (small) ui_text_wrap(W / 2, 322, small, 26, C_SOFT, 0, 600);
}

void screen_time_up(StopReason why)
{
    bool bed = why == STOP_BEDTIME;
    ui_clear(bed ? 0x14163f : C_BG1, bed ? 0x2b2d6e : 0xa8557a);
    if (bed) {
        static const short star[][3] = { {90,80,3},{170,150,2},{520,90,3},{570,190,2},{450,50,2},{60,220,2},{240,60,2},{600,60,2} };
        for (int i = 0; i < 8; i++) ui_circle(star[i][0], star[i][1], star[i][2], C_INK, 220);
        ui_circle(W / 2, 160, 66, C_SUN, 255);
        ui_circle(W / 2 + 30, 142, 58, 0x1b1d4e, 255);
    } else {
        ui_circle(W / 2, 160, 84, C_SUN, 70);
        ui_face(W / 2, 160, 62, C_SUN, DARK, 1);
    }
    ui_text(W / 2, 258, bed ? "Time for bed!" : "All done for today!", 48, C_INK, 0, 600);
    ui_text(W / 2, 322, "Your games are saved. See you next time!", 26, C_SOFT, 0, 600);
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
        ui_clear(C_BG1, C_BG2);
        ui_text(W / 2, 18, title, 36, C_INK, 0, 600);
        if (note) ui_text(W / 2, 60, note, 22, C_SOFT, 0, 600);
        for (int i = 0; i < 4; i++) ui_circle(W / 2 - 60 + i * 40, 112, 11, i < n ? C_SUN : C_CARD, 255);
        for (int i = 0; i < 12; i++) {
            int x = 170 + i % 3 * 104, y = 144 + i / 3 * 72;
            if (i == 11 && !can_leave) continue;
            ui_box(x, y, 92, 62, 18, i == at ? C_SUN : C_CARD, 255);
            ui_text(x + 46, y + 14, key[i], 32, i == at ? DARK : C_INK, 0, 0);
        }
        screen_button(24, 440, "A", "Choose");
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
            screen_message("Too many tries", "Wait half a minute, then try again", C_SUN);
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
static void row(int y, bool on, const char *left, const char *right)
{
    if (on) ui_box(24, y, W - 48, 38, 14, C_SUN, 255);
    int room = right ? 330 : 550, size = 26;
    while (size > 19 && ui_text_width(left, size) > room) size--;
    if (size > 19) ui_text(42, y + 5 + (26 - size) / 2, left, size, on ? DARK : C_INK, -1, 0);
    else ui_text_wrap(42, y + 1, left, 19, on ? DARK : C_INK, -1, room);
    if (right) ui_text(W - 42, y + 5, right, 26, on ? DARK : C_SOFT, 1, 230);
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
        ui_clear(C_BG1, C_BG2);
        ui_text(W / 2, 18, "Date and time", 36, C_INK, 0, 0);
        ui_text(W / 2, 62, note, 22, C_SOFT, 0, 600);
        for (int i = 0; i < 5; i++) row(110 + i * 46, i == at, name[i], s[i]);
        row(110 + 5 * 46, at == 5, "Save", NULL);
        screen_button(24, 440, "<  >", "Change");
        screen_button(170, 440, "B", "Leave it");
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
        ui_clear(C_BG1, C_BG2);
        ui_text(W / 2, 18, "Which games are on the shelf?", 34, C_INK, 0, 600);
        for (int i = top; i < ngames && i < top + 8; i++) {
            int y = 74 + (i - top) * 44;
            row(y, i == at, games[i].name, games[i].hidden ? "Hidden" : "On the shelf");
        }
        screen_button(24, 440, "A", "Show or hide");
        screen_button(230, 440, "B", "Done");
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
        if (k & (K_B | K_MENU)) break;
    }
    if (changed) settings_save();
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
    enum { EXTRA, DAILY, BED, WAKE, LOUD, BRIGHT, GAMES, CLOCK, PIN, OFF, COUNT };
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
            "Loudest volume", "Brightness", "Choose games", "Date and time", "Change PIN", "Turn off" };
        ui_clear(C_BG1, C_BG2);
        ui_text(W / 2, 10, "For grown-ups", 34, C_INK, 0, 0);
        for (int i = 0; i < COUNT; i++) row(52 + i * 38, i == at, name[i], s[i][0] ? s[i] : NULL);
        screen_button(24, 442, "<  >", "Change");
        screen_button(170, 442, "A", "Choose");
        screen_button(300, 442, "B", "Done");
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
