#include "brand.h"
#include "plat.h"
#include "screens.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- background: rows of stitches, only just visible ---- */
void brand_backdrop(bool night)
{
    enum { SW = 20, SH = 16 };
    static Px made[2][W * H];
    static bool ready[2];
    if (!ready[night]) {
        ui_clear(night ? 0x141d42 : C_SKY1, night ? 0x2a3a73 : C_SKY2);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                float u = x % SW + 0.5f - SW / 2, side = fabsf(u);          /* each stitch is a V of two loops */
                float v = fmodf(y + side * 0.95f, SH) - SH / 2;
                float dx = (side - SW / 4.f) / (SW / 4.f), dy = v / (SH / 2.f);
                float edge = clamp((dx * dx * dx * dx + dy * dy * dy * dy - 0.45f) * 1.6f, 0, 1);
                ui_put(x, y, night ? 0x0c1230 : 0x8fbfdf, (int)(edge * (night ? 60 : 44)));
            }
        memcpy(made[night], fb, sizeof fb);
        ready[night] = true;
    }
    memcpy(fb, made[night], sizeof fb);
}

/* ---- and for grown-ups, suit cloth ---- */
static unsigned fleck(int x, int y)        /* 0..255, always the same for the same place */
{
    unsigned h = x * 374761393u + y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return (h ^ h >> 16) & 255;
}

/* Baby herringbone: threads two pixels wide in columns of eight, every other column leaning the other way */
static const Px *suit(void)
{
    enum { COL = 8 };
    static const Px yarn[2] = { 0x76859a, 0x5d6b81 };
    static Px made[W * H];
    static bool ready;
    if (ready) return made;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int col = x / COL, in = x % COL;
            int d = y + (col & 1 ? in + 2 : COL - 1 - in);                   /* the threads don't meet where the columns do */
            bool dark = d >> 1 & 1;
            int fluff = fleck(x + 977, y);
            float fold = sinf((x * 0.8f + y * 0.55f) * 0.0085f + 0.6f);      /* the way it falls */
            made[y * W + x] = yarn[dark];
            ui_blend(&made[y * W + x], dark ? C_WHITE : 0x1c222b, fleck(col, d >> 1) % 26);      /* no thread is quite even */
            ui_blend(&made[y * W + x], fluff & 1 ? C_WHITE : 0x1c222b, fluff > 236 ? 34 : fluff % 10);
            ui_blend(&made[y * W + x], fold > 0 ? C_WHITE : 0x1c222b, (int)(fabsf(fold) * 16));
        }
    ready = true;
    return made;
}

void brand_suit(void) { memcpy(fb, suit(), sizeof fb); }

/* ---- the mitten ---- */
/* Distances to shapes, below zero inside. The mitten is 1 high, its middle at 0, 0. */
static float capsule(float x, float y, float ax, float ay, float bx, float by, float r)
{
    float px = x - ax, py = y - ay, dx = bx - ax, dy = by - ay;
    float l = dx * dx + dy * dy, t = l > 0 ? clamp((px * dx + py * dy) / l, 0, 1) : 0;
    return hypotf(px - dx * t, py - dy * t) - r;
}

static float box(float x, float y, float cx, float cy, float w, float h, float r)
{
    float dx = fabsf(x - cx) - w + r, dy = fabsf(y - cy) - h + r;
    return hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - r;
}

static float joined(float a, float b, float k)      /* with a soft crease */
{
    float h = clamp(0.5f + 0.5f * (b - a) / k, 0, 1);
    return b + (a - b) * h - k * h * (1 - h);
}

/* Part of a ring around cx, cy: the lower half (up = 1) or the upper one (up = -1) */
static float arc(float x, float y, float cx, float cy, float r, float half, float thick, int up)
{
    float a = clamp(atan2f(x - cx, (y - cy) * up), -half, half);
    return hypotf(x - cx - sinf(a) * r, y - cy - up * cosf(a) * r) - thick;
}

/* Eyes and mouth around 0, 0; the head is about 1 wide. */
static float features(float x, float y, Mood mood)
{
    float side = fabsf(x), d;
    if (mood == ASLEEP) d = fminf(arc(side, y, 0.19f, -0.06f, 0.075f, 1.2f, 0.024f, 1), arc(x, y, 0, 0.10f, 0.05f, 1.2f, 0.022f, 1));
    else d = fminf(capsule(side, y, 0.18f, -0.075f, 0.18f, -0.035f, 0.052f),
                   mood == SAD ? arc(x, y, 0, 0.22f, 0.11f, 1.0f, 0.027f, -1) : arc(x, y, 0, 0.06f, 0.12f, 1.15f, 0.027f, 1));
    return d;
}

/* Only the rows of the screen from the one to the other */
static void mitten_rows(float cx, float cy, float h, float tilt, Mood mood, int from, int to)
{
    float s = sinf(tilt), c = cosf(tilt), reach = h * 0.66f;
    for (int py = from; py <= to; py++)
        for (int px = cx - reach; px <= cx + reach; px++) {
            float X = (px + 0.5f - cx) / h, Y = (py + 0.5f - cy) / h;
            float x = X * c + Y * s, y = Y * c - X * s;
            #define ON(d) ((int)(clamp(0.5f - (d) * h, 0, 1) * 255))
            float hand = joined(box(x, y, -0.05f, -0.10f, 0.29f, 0.40f, 0.285f), capsule(x, y, 0.16f, 0.12f, 0.36f, -0.09f, 0.105f), 0.05f);
            float cuff = box(x, y, -0.05f, 0.36f, 0.29f, 0.125f, 0.075f);
            if (hand * h > 1 && cuff * h > 1) continue;
            ui_put(px, py, C_MITTEN, ON(hand));
            /* a little darker along the lower right, so that it looks stuffed */
            float lit = joined(box(x, y, -0.075f, -0.125f, 0.27f, 0.385f, 0.265f), capsule(x, y, 0.13f, 0.09f, 0.345f, -0.11f, 0.09f), 0.05f);
            if (hand < 0) ui_put(px, py, 0xb92f3a, (int)(clamp(lit * 14, 0, 1) * 110));
            ui_put(px, py, C_WHITE, ON(cuff));
            if (cuff < 0) {                                              /* ribs */
                float rib = fabsf(fmodf(x + 0.05f + 1.16f, 0.116f) - 0.058f);
                ui_put(px, py, 0xc5d6e8, (int)(clamp(1 - fabsf(rib - 0.058f) * 60, 0, 1) * clamp((0.095f - fabsf(y - 0.36f)) * 40, 0, 1) * 255));
            }
            float fx = (x + 0.05f) / 0.62f, fy = (y + 0.13f) / 0.62f;
            float cheek = hypotf(fabsf(fx) - 0.31f, (fy - 0.07f) * 1.25f) - 0.07f;
            ui_put(px, py, 0xffa39a, ON(cheek * 0.62f) * 3 / 4);
            ui_put(px, py, 0x3b1420, ON(features(fx, fy, mood) * 0.62f));
            #undef ON
        }
}

void brand_mitten(float cx, float cy, float h, float tilt, Mood mood)
{
    mitten_rows(cx, cy, h, tilt, mood, cy - h * 0.66f, cy + h * 0.66f);
}

/* ---- the hand that was in it ---- */
/* On the same scale as the mitten. spread: 0 fingers together, 1 stretched */
static float bare(float x, float y, float spread)
{
    static const float from[4] = { -0.215f, -0.105f, 0, 0.10f }, tip[4] = { -0.24f, -0.36f, -0.375f, -0.29f };
    float d = capsule(x, y, -0.10f, 0.10f, 0.02f, 0.10f, 0.175f);
    for (int i = 0; i < 4; i++) d = joined(capsule(x, y, from[i], 0, from[i] + (i - 1.5f) * 0.055f * spread, tip[i], 0.046f), d, 0.03f);
    return joined(capsule(x, y, 0.06f, 0.16f, 0.15f + 0.17f * spread, -0.09f + 0.04f * spread, 0.05f), d, 0.05f);
}

void brand_hand(float cx, float cy, float h, Px c)
{
    float reach = h * 0.5f;
    for (int y = cy - reach; y <= cy + reach; y++)
        for (int x = cx - reach; x <= cx + reach; x++)
            ui_put(x, y, c, (int)(clamp(0.5f - bare((x + 0.5f - cx) / h, (y + 0.5f - cy) / h, 1) * h, 0, 1) * 255));
}

/* ---- taking the glove off ---- */
/* Working out the shapes takes the handheld too long to do for every frame, so they are drawn once and then moved. */
#define BIG 330                            /* the hand, which the mitten is a little bigger than */
#define SIDE 448
typedef struct { Px px[SIDE * SIDE]; unsigned char a[SIDE * SIDE]; } Sprite;

static float ramp(float t, float from, float to) { return clamp((t - from) / (to - from), 0, 1); }
static float settle(float t) { return 1 - (1 - t) * (1 - t) * (1 - t); }      /* quick off, gently in */

static void sprite_mitten_row(Sprite *s, Mood mood, int v)
{
    const float h = BIG * 1.06f;
    Px keep[W], *row = fb + (v + (H - SIDE) / 2) * W;
    memcpy(keep, row, sizeof keep);
    mitten_rows(W / 2, H / 2, h, 0, mood, v + (H - SIDE) / 2, v + (H - SIDE) / 2);
    for (int u = 0; u < SIDE; u++) {
        float x = (u + 0.5f - SIDE / 2) / h, y = (v + 0.5f - SIDE / 2) / h;
        float hand = joined(box(x, y, -0.05f, -0.10f, 0.29f, 0.40f, 0.285f), capsule(x, y, 0.16f, 0.12f, 0.36f, -0.09f, 0.105f), 0.05f);
        float cuff = box(x, y, -0.05f, 0.36f, 0.29f, 0.125f, 0.075f), d = fminf(hand, cuff);
        int i = v * SIDE + u;
        s->a[i] = (int)(clamp(0.5f - d * h, 0, 1) * 255);
        s->px[i] = s->a[i] == 255 ? row[u + (W - SIDE) / 2] : cuff < hand ? C_WHITE : C_MITTEN;
    }
    memcpy(row, keep, sizeof keep);
}

static void sprite_hand_row(Sprite *s, float spread, int v)
{
    for (int u = 0; u < SIDE; u++) {
        float x = (u + 0.5f - SIDE / 2) / BIG, y = (v + 0.5f - SIDE / 2) / BIG;
        float d = joined(bare(x, y, spread), fmaxf(fabsf(x + 0.04f) - 0.125f, 0.1f - y), 0.06f);
        float shirt = box(x, y, -0.04f, 0.45f, 0.175f, 0.09f, 0.02f);
        if (y > 0.45f) d = 1;
        d = fminf(d, shirt);
        int i = v * SIDE + u;
        s->a[i] = (int)(clamp(0.5f - (d - 0.014f) * BIG, 0, 1) * 255);          /* with an outline */
        s->px[i] = 0x27303d;
        ui_blend(&s->px[i], shirt <= 0 ? C_WHITE : 0xf6e9dc, (int)(clamp(0.5f - d * BIG, 0, 1) * 255));
        ui_blend(&s->px[i], 0x27303d, (int)(clamp(1 - fabsf(shirt - 0.007f) * BIG / 2, 0, 1) * 255));
        ui_blend(&s->px[i], 0x8f5d3f, (int)(clamp(0.5f - (hypotf(x - 0.08f, y - 0.395f) - 0.016f) * BIG, 0, 1) * 255));      /* a cufflink */
    }
}

/* lean: how far each row moves over for each one above the middle. Enough of a turn for a small angle.
 * Nothing is drawn above top. */
static void sprite_draw(const Sprite *s, int cx, int cy, float lean, int top)
{
    for (int v = 0; v < SIDE; v++) {
        int y = cy - SIDE / 2 + v, left = cx - SIDE / 2 + (int)((SIDE / 2 - v) * lean);
        if (y < 0 || y < top || y >= H) continue;
        for (int u = 0; u < SIDE; u++) {
            int a = s->a[v * SIDE + u];
            if (a) ui_put(left + u, y, s->px[v * SIDE + u], a);
        }
    }
}

/* The suit's own cloth, a little darker, so that it shows in front of it */
static void sleeve(int cx, int top)
{
    enum { HALF = 70 };
    const Px *cloth = suit();
    for (int y = top < 0 ? 0 : top; y < H; y++)
        for (int x = cx - HALF; x < cx + HALF; x++) {
            int side = x - cx + HALF < cx + HALF - 1 - x ? x - cx + HALF : cx + HALF - 1 - x;
            Px c = cloth[(y - top) * W + x];
            ui_blend(&c, 0x1c222b, y - top < 2 || side < 2 ? 190 : side < 16 ? 120 - side * 3 : 72);
            fb[y * W + x] = c;
        }
    for (int i = 0; i < 2; i++) {
        ui_circle(cx - HALF + 20, top + 22 + i * 20, 6, 0x27303d, 255);
        ui_circle(cx - HALF + 20, top + 21 + i * 20, 5, 0x8f5d3f, 255);
    }
}

#define POSES 3
static Sprite mitten[2], hand[POSES];

bool brand_glove_prepare(int ms)
{
    static int done, row;
    for (long long end = plat_ms() + ms; done < 2 + POSES;) {
        if (done < 2) sprite_mitten_row(&mitten[done], done ? SAD : HAPPY, row);
        else sprite_hand_row(&hand[done - 2], (done - 2) / (POSES - 1.f), row);
        if (++row == SIDE) { row = 0; done++; }
        if (plat_ms() >= end) break;
    }
    return done < 2 + POSES;
}

void brand_glove_off(const Px *before, const Px *after)
{
    enum { MS = 900 };
    while (brand_glove_prepare(1000)) {}
    int frames = 0;
    long long start = plat_ms();
    for (;;) {                             /* by the clock: a slow moment costs frames, not time */
        float t = (plat_ms() - start) / (float)MS;
        if (t >= 1) break;
        float up = settle(ramp(t, 0, 0.26f)), tug = sinf(ramp(t, 0.26f, 0.42f) * 6.2832f);
        float off = ramp(t, 0.40f, 0.78f), down = ramp(t, 0.84f, 1), stretch = settle(ramp(t, 0.68f, 0.80f));
        int x = W / 2 + 12, y = H + 220 - (int)((H - 35) * up - 430 * down * down);
        int my = y - (int)(520 * off * off) - (int)(fabsf(tug) * 8);
        int edge = off >= 1 ? 0 : off > 0 ? my + (int)(BIG * 0.49f) : H;             /* the cuff takes the old screen along */
        if (edge < 0) edge = 0;
        if (edge > H) edge = H;
        memcpy(fb, before, edge * W * sizeof(Px));
        memcpy(fb + edge * W, after + edge * W, (H - edge) * W * sizeof(Px));
        sprite_draw(&hand[(int)(stretch * (POSES - 1) + 0.5f)], x, y, 0, off < 1 ? my + (int)(BIG * 0.45f) : 0);      /* still in there */
        sleeve(x - 13, y + (int)(BIG * 0.44f));
        if (off < 1) sprite_draw(&mitten[off > 0.05f], x, my, tug * 0.07f, 0);
        plat_present(true);
        frames++;
        if (plat_poll()) break;            /* seen it */
        plat_sleep(2);
    }
    printf("glove off: %d frames in %lld ms\n", frames, plat_ms() - start);
}

/* ---- the name ---- */
static const char NAME[] = "kidglOveS";

void brand_name(int x, int y, int size, int align, bool night)
{
    float air = size * 0.03f, all = ui_text_width(NAME, size) + air * 2;    /* air: around the O */
    float pen = align < 0 ? x : align ? x - all : x - all / 2;
    for (int i = 0; NAME[i]; i++) {
        char one[2] = { NAME[i], 0 };
        int top, h, wide = ui_text_width(one, size);
        if (NAME[i] == 'O') pen += air;
        if (NAME[i] != 'O')
            ui_text((int)(pen + 0.5f), y, one, size, NAME[i] == 'S' ? night ? 0xff7a75 : C_MITTEN : night ? C_WHITE : C_INK, -1, 0);
        else {                                                           /* the O looks at you */
            ui_letter('O', size, &top, &h);
            float r = h / 2.f, cx = pen + wide / 2.f, cy = y + top + r;
            for (int py = cy - r - 1; py <= cy + r + 1; py++)
                for (int px = cx - r - 1; px <= cx + r + 1; px++) {
                    float dx = px + 0.5f - cx, dy = py + 0.5f - cy;
                    ui_put(px, py, C_MITTEN, (int)(clamp(r + 0.5f - hypotf(dx, dy), 0, 1) * 255));
                    ui_put(px, py, C_WHITE, (int)(clamp(0.5f - features(dx / h * 0.95f, dy / h * 0.95f, HAPPY) * h, 0, 1) * 255));
                }
        }
        pen += ui_letter(NAME[i], size, &top, &h) + (NAME[i] == 'O' ? air : 0);
    }
}

void brand_hello(const char *until)
{
    enum { LONGEST = 120000 };             /* a first start formats the card */
    static Px still[W * H];
    long long start = plat_ms();
    for (bool first = true; access(until, F_OK) && plat_ms() - start < LONGEST; first = false) {
        if (first) {
            brand_backdrop(false);
            brand_name(W / 2, 306, 92, 0, false);
            memcpy(still, fb, sizeof fb);
        } else memcpy(fb, still, sizeof fb);
        brand_mitten(W / 2 + 6, 180, 210, sinf((plat_ms() - start) * 0.009f) * 0.17f, HAPPY);
        plat_present(true);
        if (first) printf("hello after %lld ms\n", plat_ms());
        plat_poll();
        plat_sleep(4);
    }
}
