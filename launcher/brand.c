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

/* Herringbone: narrow columns of slanting threads, every other one leaning the other way */
void brand_tweed(void)
{
    enum { COL = 16, THREAD = 6 };
    static Px made[W * H];
    static bool ready;
    if (!ready) {
        ui_clear(0xe9e2d7, 0xd9d3ca);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int in = x % COL, lean = x / COL % 2 ? in : COL - 1 - in;
                float v = fabsf((y + lean + 0.5f) / THREAD - floorf((y + lean + 0.5f) / THREAD) - 0.5f) * 2;     /* 0: on a thread, 1: between two */
                unsigned h = (x * 374761393u + y * 668265263u);
                h = (h ^ h >> 13) * 1274126177u;
                ui_put(x, y, 0x8f8172, (int)(v * 30) + (in == 0 ? 12 : 0) + (h >> 24) % 10);      /* and a little fluff */
            }
        memcpy(made, fb, sizeof fb);
        ready = true;
    }
    memcpy(fb, made, sizeof fb);
}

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

void brand_mitten(float cx, float cy, float h, float tilt, Mood mood)
{
    float s = sinf(tilt), c = cosf(tilt), reach = h * 0.66f;
    for (int py = cy - reach; py <= cy + reach; py++)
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
