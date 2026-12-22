/*
 * engine/boot_bw2/pad.h -- the on-screen buttons of the Black 2 / White 2
 * runner on a phone (engine/boot_bw2/main.c).
 *
 * A portrait window has room under the two screens: the buttons are drawn
 * there, in a picture 256 pixels wide (BW2_PAD_W) and as tall as that room
 * at the same scale, and a finger on one presses it.  Everything here is
 * arithmetic on that picture, so the tests run it without a window.
 */
#ifndef EIDOS_BOOT_BW2_PAD_H
#define EIDOS_BOOT_BW2_PAD_H

#include "types.h"

#define BW2_PAD_W     256
#define BW2_PAD_MIN_H 96
#define BW2_PAD_MAX_H 512

/* The picture's height for a window of win_w x win_h whose screens take
 * win_w x win_w * 3 / 2 at the top, or 0 when the room left is too small
 * (a landscape window, a desktop one): no buttons then. */
int bw2_pad_height(int win_w, int win_h);

/* The buttons (BW_KEY_* of sdk/input.h) a point of the picture presses,
 * x and y in its pixels; 0 off every button. */
u32 bw2_pad_hit(int h, float x, float y);

/* The picture, RGBA, BW2_PAD_W x h; the buttons in `pressed` lit. */
void bw2_pad_draw(u8 *rgba, int h, u32 pressed);

#endif
