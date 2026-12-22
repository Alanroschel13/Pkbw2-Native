/*
 * engine/boot_bw2/pad.h -- the on-screen buttons of the Black 2 / White 2
 * runner on a phone (engine/boot_bw2/main.c).
 *
 * Two layouts.  A portrait window has room under the two screens: one
 * picture BW2_PAD_W wide holds every button (BW2_PAD_FULL).  A landscape
 * window (the eidos app turns phones landscape) has the screens one above
 * the other in its middle and room either side: the cross, L and SELECT in
 * a picture on the left (BW2_PAD_LEFT), A B X Y, R, START and LOG in one on
 * the right (BW2_PAD_RIGHT), each BW2_PAD_SIDE_W wide.  A picture is as
 * tall as its room at the same scale, and a finger on a button presses it.
 * Everything here is arithmetic on the pictures, so the tests run it
 * without a window.
 */
#ifndef EIDOS_BOOT_BW2_PAD_H
#define EIDOS_BOOT_BW2_PAD_H

#include "types.h"

#define BW2_PAD_W      256
#define BW2_PAD_SIDE_W 128
#define BW2_PAD_MIN_H  96
#define BW2_PAD_MAX_H  512

enum { BW2_PAD_FULL = 0, BW2_PAD_LEFT, BW2_PAD_RIGHT };

/* Portrait: the full picture's height for a window of win_w x win_h whose
 * screens take the top, or 0 when the window is not a phone's portrait. */
int bw2_pad_height(int win_w, int win_h);

/* Landscape: the width in window pixels of each side's room, the screens
 * (win_h * 2 / 3 wide) in the middle, or 0 when the window is not a
 * phone's landscape.  The side pictures are BW2_PAD_SIDE_W wide and
 * bw2_pad_side_h tall. */
int bw2_pad_side(int win_w, int win_h);
int bw2_pad_side_h(int win_w, int win_h);

/* The LOG button: not a DS button, the runner's own (a screenshot and the
 * state into the debug log). */
#define BW2_PAD_LOG 0x80000000u

/* The buttons (BW_KEY_* of sdk/input.h, or BW2_PAD_LOG) a point of a
 * picture presses, x and y in its pixels; 0 off every button.  `part` is
 * BW2_PAD_FULL (BW2_PAD_W x h) or a side (BW2_PAD_SIDE_W x h). */
u32 bw2_pad_hit(int part, int h, float x, float y);

/* A picture, RGBA, its part's width x h; the buttons in `pressed` lit.
 * `left` and `right` (may be NULL) are short status texts (the full
 * picture: either side of START/SELECT; the left side picture: both, above
 * SELECT): digits, space and the letters A B C E F G L O P R S T X Y. */
void bw2_pad_draw(int part, u8 *rgba, int h, u32 pressed, const char *left, const char *right);

#endif
