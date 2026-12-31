/* The graphics chip, for emulators that draw with OpenGL ES. Everything else does without it, so
 * it is only looked for when such a game starts. They draw where nobody sees it, and the picture is
 * fetched from there: then it is scaled, saved and drawn over like any other game's. */
#ifndef GPU_H
#define GPU_H
#include <stdbool.h>
#include <stdint.h>
#include "vendor/libretro.h"

/* What the emulator wants. False: there is no chip, or it can't do that. */
bool gpu_open(struct retro_hw_render_callback *want);
/* When the game is in: makes room for its picture and tells the emulator to begin. True if gpu_open() was never asked. */
bool gpu_start(unsigned max_w, unsigned max_h);
bool gpu_used(void);
/* The picture from the call before, 0xRRGGBB from the top left, or NULL. Waiting for the new one would
 * leave the processor idle while the chip draws. With w = 0 there is no new one: returns the last. */
const uint32_t *gpu_picture(unsigned w, unsigned h, unsigned *got_w, unsigned *got_h);
#endif
