#ifndef UI_H
#define UI_H
#include <stdint.h>
#include <stdbool.h>
#define W 640
#define H 480
typedef uint32_t Px;                       /* 0x00RRGGBB */
extern Px fb[W * H];                       /* everything is drawn here first */

typedef struct { int w, h; Px *px; } Image;

bool ui_init(const char *font_path);
void ui_clear(Px top, Px bottom);
void ui_dim(int amount);                   /* 0..255 towards black */
void ui_box(int x, int y, int w, int h, int r, Px c, int alpha);
/* Keep boxes and circles inside this one. Width 0: no longer. */
void ui_clip(int x, int y, int w, int h, int r);
void ui_circle(int cx, int cy, int r, Px c, int alpha);
/* A blurred edge, soft pixels to either side. The middle is left out: draw the thing itself on top. */
void ui_shadow(int x, int y, int w, int h, int r, int soft, Px c, int alpha);
void ui_put(int x, int y, Px c, int alpha);
void ui_blend(Px *p, Px c, int alpha);     /* the same, anywhere */
/* How far below the top of the text a letter starts, and how tall it is. Returns the way to the next one. */
float ui_letter(int cp, int size, int *top, int *h);
int  ui_text_width(const char *s, int size);
/* align: -1 left, 0 centre, 1 right. Shortened with "..." past max_w (0 = no limit). */
void ui_text(int x, int y, const char *s, int size, Px c, int align, int max_w);
/* The same, but going on in a second line if need be, then up to a fifth smaller, before anything is cut off. */
void ui_text_wrap(int x, int y, const char *s, int size, Px c, int align, int max_w);
/* Fill the box, cropping the edges, with rounded corners. */
void ui_image(const Image *im, int x, int y, int w, int h, int r);
Image ui_load_image(const char *path);
void ui_free_image(Image *im);
#endif
