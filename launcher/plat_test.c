/* A pretend handheld for tests. Time is simulated: every plat_poll() is one 60 Hz frame.
 * KG_SCRIPT names a file of commands, one per line:
 *   wait N          let N frames pass
 *   press A         tap (or: press START+SELECT)
 *   hold A N        hold for N frames
 *   keep A N        the same, but without letting go at the end
 *   stick X Y N     push the left stick for N frames, X and Y in percent; cstick: the right one
 *   shot FILE       save what is on screen as a PPM
 *   background      let frames pass until the launcher's other processes are done
 *   battery N       set the charge (-1: unknown)
 *   charging N      1: plugged in, 0: not
 *   end             stop here (exit status 0)
 */
#define _GNU_SOURCE
#include "plat.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Shared, so the script carries on inside the game process and back out again. */
static struct {
    long long us, start;
    int pos, left, battery;
    unsigned hold;
    bool keep;
    Stick push[2];
    bool clock_ok, screen, done, charging;
    Px shown[W * H];
} *t;
static char *script;
unsigned keys_held, keys_stick;
Stick sticks[2];

bool plat_init(void)
{
    t = mmap(NULL, sizeof *t, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    const char *now = getenv("KG_NOW");
    t->start = now ? atoll(now) : 1798718400;        /* 2026-12-31 12:00 */
    t->clock_ok = !getenv("KG_NO_CLOCK");
    t->battery = 80;
    t->screen = true;
    FILE *f = fopen(getenv("KG_SCRIPT"), "r");
    if (!f) return false;
    script = calloc(1, 65536);
    fread(script, 1, 65535, f);
    fclose(f);
    return true;
}

long long plat_ms(void) { return t->us / 1000; }
void plat_sleep(int ms) { t->us += ms * 1000LL; }
void plat_present(bool wait) { (void)wait; memcpy(t->shown, fb, sizeof fb); }
void plat_screen(bool on) { t->screen = on; }
void plat_brightness(int p) { (void)p; }
bool plat_audio_open(void) { return true; }
bool plat_audio_write(const int16_t *lr, size_t n) { (void)lr; (void)n; return true; }
void plat_audio_close(void) {}
int plat_battery(bool *c) { *c = t->charging; return t->battery; }

void plat_now(Now *n)
{
    time_t now = t->start + t->us / 1000000;
    struct tm m;
    gmtime_r(&now, &m);
    *n = (Now){ (m.tm_year + 1900) * 10000 + (m.tm_mon + 1) * 100 + m.tm_mday,
                m.tm_hour * 60 + m.tm_min, m.tm_sec, now, t->clock_ok };
}

void plat_set_clock(int y, int mo, int d, int h, int mi)
{
    struct tm m = { .tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi };
    t->start = timegm(&m) - t->us / 1000000;
    t->clock_ok = true;
}

void plat_clock_not_before(long long e)
{
    long long now = t->start + t->us / 1000000;
    if (now >= e) return;
    if (e - now > CLOCK_SLACK) t->clock_ok = false;
    t->start += e - now;
}

static unsigned stick_keys(Stick s)
{
    const int half = 32767 / 2;
    return (s.x < -half ? K_LEFT : s.x > half ? K_RIGHT : 0) | (s.y < -half ? K_UP : s.y > half ? K_DOWN : 0);
}

static unsigned parse_keys(const char *s)
{
    static const char *names[] = { "UP", "DOWN", "LEFT", "RIGHT", "A", "B", "X", "Y", "L1", "R1", "L2", "R2",
                                   "START", "SELECT", "MENU", "VOLUP", "VOLDN", "POWER" };
    unsigned k = 0;
    char b[64], *save;
    snprintf(b, sizeof b, "%s", s);
    for (char *p = strtok_r(b, "+", &save); p; p = strtok_r(NULL, "+", &save))
        for (int i = 0; i < 18; i++) if (!strcmp(p, names[i])) k |= 1u << i;
    if (!k) { fprintf(stderr, "test script: unknown key %s\n", s); abort(); }
    return k;
}

static void shot(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); abort(); }
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        Px p = t->screen ? t->shown[i] : 0;
        fputc(p >> 16 & 255, f); fputc(p >> 8 & 255, f); fputc(p & 255, f);
    }
    fclose(f);
}

void plat_keys_resync(void) { keys_held = 0; }

unsigned plat_poll(void)
{
    unsigned before = keys_held;
    t->us += 16667;
    while (t->left <= 0) {
        char line[256], cmd[32] = "", arg[200] = "";
        int n = 0, used = 0;
        if (sscanf(script + t->pos, "%255[^\n]%n", line, &used) != 1 && script[t->pos] == 0) strcpy(line, "end");
        else if (!used) { t->pos++; continue; }
        else t->pos += used;
        sscanf(line, "%31s %199s %d", cmd, arg, &n);
        t->hold = 0;
        t->keep = !strcmp(cmd, "keep");
        memset(t->push, 0, sizeof t->push);
        if (!strcmp(cmd, "end")) { fflush(stdout); _exit(t->done ? 0 : (t->done = true, 77)); }
        else if (!strcmp(cmd, "wait")) t->left = atoi(arg);
        else if (!strcmp(cmd, "background")) {
            siginfo_t si;
            if (waitid(P_ALL, 0, &si, WEXITED | WNOHANG | WNOWAIT) == 0) { t->pos -= used; t->left = 1; usleep(500); }
        }
        else if (!strcmp(cmd, "shot")) shot(arg);
        else if (!strcmp(cmd, "stick") || !strcmp(cmd, "cstick")) {
            Stick *s = &t->push[cmd[0] == 'c'];
            sscanf(line, "%*s %d %d %d", &s->x, &s->y, &t->left);
            s->x = s->x * 32767 / 100;
            s->y = s->y * 32767 / 100;
        }
        else if (!strcmp(cmd, "battery")) t->battery = atoi(arg);
        else if (!strcmp(cmd, "charging")) t->charging = atoi(arg);
        else if (!strcmp(cmd, "hold") || t->keep || !strcmp(cmd, "press")) {
            t->hold = parse_keys(arg);
            t->left = cmd[0] == 'p' ? 4 : n;
            break;
        } else if (cmd[0] && cmd[0] != '#') { fprintf(stderr, "test script: %s?\n", cmd); abort(); }
    }
    /* let go for the last two frames, so that two taps in a row are two taps */
    keys_held = t->left > 2 || t->keep ? t->hold : 0;
    memcpy(sticks, t->push, sizeof sticks);
    unsigned stick = stick_keys(sticks[0]);
    keys_stick = stick & ~keys_held;
    keys_held |= stick;
    t->left--;
    return keys_held & ~before;
}
