#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "vendor/stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_MAX_DIMENSIONS 4096
#include "vendor/stb_image.h"

Px fb[W * H];
static stbtt_fontinfo font;
static unsigned char *font_data;

static inline Px mix(Px a, Px b, int t)    /* t: 0..255, 255 = all b */
{
    t += t >> 7;
    uint32_t rb = (((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8) & 0xff00ff;
    uint32_t g = (((a & 0x00ff00) * (256 - t) + (b & 0x00ff00) * t) >> 8) & 0x00ff00;
    return rb | g;
}

static inline void put(int x, int y, Px c, int a)
{
    if ((unsigned)x < W && (unsigned)y < H && a > 0)
        fb[y * W + x] = mix(fb[y * W + x], c, a > 255 ? 255 : a);
}

void ui_put(int x, int y, Px c, int a) { put(x, y, c, a); }
void ui_blend(Px *p, Px c, int a) { *p = mix(*p, c, a); }

bool ui_init(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    font_data = n > 0 ? malloc(n) : NULL;
    bool ok = font_data && fread(font_data, 1, n, f) == (size_t)n;
    fclose(f);
    return ok && stbtt_InitFont(&font, font_data, stbtt_GetFontOffsetForIndex(font_data, 0));
}

void ui_clear(Px top, Px bottom)
{
    for (int y = 0; y < H; y++) {
        Px c = mix(top, bottom, y * 255 / (H - 1));
        for (int x = 0; x < W; x++) fb[y * W + x] = c;
    }
}

void ui_dim(int amount)
{
    for (int i = 0; i < W * H; i++) fb[i] = mix(fb[i], 0, amount);
}

/* Coverage (0..255) of a pixel by a rounded box. */
static int cover(int px, int py, int w, int h, int r)
{
    int dx = px < r ? r - px : px >= w - r ? px - (w - r - 1) : 0;
    int dy = py < r ? r - py : py >= h - r ? py - (h - r - 1) : 0;
    if (!dx || !dy) return 255;
    float d = r + 0.5f - sqrtf((dx - 0.5f) * (dx - 0.5f) + (dy - 0.5f) * (dy - 0.5f));
    return d <= 0 ? 0 : d >= 1 ? 255 : (int)(d * 255);
}

static struct { int x, y, w, h, r; } clip;
void ui_clip(int x, int y, int w, int h, int r) { clip.x = x; clip.y = y; clip.w = w; clip.h = h; clip.r = r; }

void ui_box(int x, int y, int w, int h, int r, Px c, int alpha)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int a = cover(i, j, w, h, r) * alpha / 255, u = x + i - clip.x, v = y + j - clip.y;
            if (clip.w) a = u < 0 || v < 0 || u >= clip.w || v >= clip.h ? 0 : a * cover(u, v, clip.w, clip.h, clip.r) / 255;
            put(x + i, y + j, c, a);
        }
}

void ui_circle(int cx, int cy, int r, Px c, int alpha)
{
    ui_box(cx - r, cy - r, r * 2, r * 2, r, c, alpha);
}

void ui_shadow(int x, int y, int w, int h, int r, int soft, Px c, int alpha)
{
    for (int j = -soft; j < h + soft; j++)
        for (int i = -soft; i < w + soft; i++) {
            if (i >= r && i < w - r && j >= r && j < h - r) { i = w - r - 1; continue; }     /* always covered */
            float dx = i < r ? r - i : i >= w - r ? i - (w - r - 1) : 0, dy = j < r ? r - j : j >= h - r ? j - (h - r - 1) : 0;
            float d = (sqrtf(dx * dx + dy * dy) - r) / soft;                /* -1..1 across the soft edge */
            if (d >= 1) continue;
            d = d <= -1 ? 1 : (1 - d) / 2;
            put(x + i, y + j, c, (int)(alpha * d * d * (3 - 2 * d)));
        }
}

/* ---- text ---- */
typedef struct { int cp, size, w, h, xo, yo; float adv; unsigned char *bits; } Glyph;
static Glyph cache[1024];

static const Glyph *glyph(int cp, int size)
{
    Glyph *g = &cache[((unsigned)cp * 31 + size * 131) % 1024];
    if (g->size == size && g->cp == cp) return g;
    if (g->bits) stbtt_FreeBitmap(g->bits, NULL);
    float s = stbtt_ScaleForPixelHeight(&font, size);
    int adv, lsb;
    stbtt_GetCodepointHMetrics(&font, cp, &adv, &lsb);
    g->cp = cp;
    g->size = size;
    g->adv = adv * s;
    g->bits = stbtt_GetCodepointBitmap(&font, s, s, cp, &g->w, &g->h, &g->xo, &g->yo);
    return g;
}

float ui_letter(int cp, int size, int *top, int *h)
{
    const Glyph *g = glyph(cp, size);
    int asc;
    stbtt_GetFontVMetrics(&font, &asc, NULL, NULL);
    *top = (int)(asc * stbtt_ScaleForPixelHeight(&font, size)) + g->yo;
    *h = g->h;
    return g->adv;
}

static int next_cp(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    int n = p[0] < 0x80 ? 0 : (p[0] & 0xe0) == 0xc0 ? 1 : (p[0] & 0xf0) == 0xe0 ? 2 : (p[0] & 0xf8) == 0xf0 ? 3 : -1;
    int cp = n == 0 ? p[0] : n < 0 ? '?' : p[0] & (0x3f >> n);
    for (int i = 1; i <= n; i++) {
        if ((p[i] & 0xc0) != 0x80) { *s += i; return '?'; }
        cp = cp << 6 | (p[i] & 0x3f);
    }
    *s += n > 0 ? n + 1 : 1;
    return cp;
}

int ui_text_width(const char *s, int size)
{
    float w = 0;
    while (*s) w += glyph(next_cp(&s), size)->adv;
    return (int)(w + 0.5f);
}

void ui_text(int x, int y, const char *s, int size, Px c, int align, int max_w)
{
    char cut[512];
    if (max_w && ui_text_width(s, size) > max_w) {
        size_t n = strlen(s);
        if (n > sizeof cut - 4) n = sizeof cut - 4;
        do {
            while (n && (s[--n] & 0xc0) == 0x80) {}
            memcpy(cut, s, n);
            strcpy(cut + n, "...");
        } while (n && ui_text_width(cut, size) > max_w);
        s = cut;
    }
    int asc, desc, gap;
    stbtt_GetFontVMetrics(&font, &asc, &desc, &gap);
    int base = y + (int)(asc * stbtt_ScaleForPixelHeight(&font, size));
    float pen = align < 0 ? x : align ? x - ui_text_width(s, size) : x - ui_text_width(s, size) / 2;
    while (*s) {
        const Glyph *g = glyph(next_cp(&s), size);
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++)
                put((int)(pen + 0.5f) + g->xo + i, base + g->yo + j, c, g->bits[j * g->w + i]);
        pen += g->adv;
    }
}

/* How much of it goes on the first line; 0 = all */
static size_t first_line(const char *s, int size, int max_w)
{
    char line[512];
    size_t fits = 0, end = 0;
    if (ui_text_width(s, size) > max_w) {
        for (const char *p = s; *p;) {
            bool gap = *p == ' ', dash = *p == '-';
            if (gap && fits) end = fits;
            next_cp(&p);
            size_t n = p - s;
            if (n >= sizeof line) break;
            memcpy(line, s, n);
            line[n] = 0;
            if (ui_text_width(line, size) > max_w) break;
            fits = n;
            if (dash) end = n;
        }
        if (!end) end = fits;                  /* one very long word */
    }
    return end;
}

void ui_text_wrap(int x, int y, const char *s, int size, Px c, int align, int max_w)
{
    char line[512];
    size_t end;
    const char *rest;
    for (int least = size * 4 / 5;; size--) {
        end = first_line(s, size, max_w);
        for (rest = s + end; *rest == ' '; rest++) {}
        if (!end || size == least || ui_text_width(rest, size) <= max_w) break;
    }
    if (!end) { ui_text(x, y, s, size, c, align, max_w); return; }
    memcpy(line, s, end);
    line[end] = 0;
    ui_text(x, y, line, size, c, align, max_w);
    s = rest;
    ui_text(x, y + size * 15 / 16, s, size, c, align, max_w);
}

/* ---- images ---- */
void ui_image(const Image *im, int x, int y, int w, int h, int r)
{
    int cw = im->w, ch = im->w * h / w;    /* the crop that has the box's shape */
    if (ch > im->h) { ch = im->h; cw = im->h * w / h; }
    if (cw < 1 || ch < 1) return;
    int ox = (im->w - cw) / 2, oy = (im->h - ch) / 2;
    for (int j = 0; j < h; j++) {
        int y0 = oy + j * ch / h, y1 = oy + (j + 1) * ch / h;
        if (y1 <= y0) y1 = y0 + 1;
        for (int i = 0; i < w; i++) {
            if (cw == w && ch == h) { put(x + i, y + j, im->px[y0 * im->w + ox + i], cover(i, j, w, h, r)); continue; }
            int x0 = ox + i * cw / w, x1 = ox + (i + 1) * cw / w;
            if (x1 <= x0) x1 = x0 + 1;
            unsigned R = 0, G = 0, B = 0, n = (x1 - x0) * (y1 - y0);
            for (int v = y0; v < y1; v++)
                for (int u = x0; u < x1; u++) {
                    Px p = im->px[v * im->w + u];
                    R += p >> 16 & 255; G += p >> 8 & 255; B += p & 255;
                }
            put(x + i, y + j, (R / n) << 16 | (G / n) << 8 | B / n, cover(i, j, w, h, r));
        }
    }
}

Image ui_load_image(const char *path)
{
    Image im = {0};
    int n;
    unsigned char *d = stbi_load(path, &im.w, &im.h, &n, 4);
    if (!d) return (Image){0};
    im.px = malloc((size_t)im.w * im.h * sizeof(Px));
    for (int i = 0; im.px && i < im.w * im.h; i++) {
        unsigned char *p = d + i * 4;
        im.px[i] = mix(0xffffff, (Px)p[0] << 16 | p[1] << 8 | p[2], p[3]);
    }
    stbi_image_free(d);
    return im.px ? im : (Image){0};
}

void ui_free_image(Image *im)
{
    free(im->px);
    *im = (Image){0};
}
