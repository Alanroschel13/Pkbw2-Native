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

/* The drawing is BW2_PAD_K times the picture's size (smooth edges on a
 * phone's screen); BW2_PAD_PX bytes hold the largest. */
#define BW2_PAD_K  3
#define BW2_PAD_PX (BW2_PAD_W * BW2_PAD_K * BW2_PAD_MAX_H * BW2_PAD_K * 4)

/* A picture, RGBA, its part's width x h times BW2_PAD_K in pixels; the
 * buttons in `pressed` lit.
 * `left` and `right` (may be NULL) are short status texts (the full
 * picture: either side of START/SELECT; the left side picture: both, above
 * SELECT): digits, space, ':' and the letters A-I L-P R-V X Y. */
void bw2_pad_draw(int part, u8 *rgba, int h, u32 pressed, const char *left, const char *right);

/* The one-screen layout's touch controls (the controller hidden, as Black's
 * eidos plays): a picture w x h, RGBA, see-through where nothing is drawn.
 * BW2_HUD_CHIP a pill with `label`, BW2_HUD_DISC a round button, BW2_HUD_RING
 * the floating stick's base, BW2_HUD_KNOB its knob; "=" as the label is the
 * menu's three bars.  `on`: pressed. */
enum { BW2_HUD_CHIP = 0, BW2_HUD_DISC, BW2_HUD_RING, BW2_HUD_KNOB };
void bw2_hud_draw(u8 *rgba, int w, int h, const char *label, int shape, int on);

/* The debug menu the LOG button opens: a picture w x h, RGBA, the title
 * in the band above the rows and one row of BW2_MENU_ROW pixels an item
 * from BW2_MENU_TOP, `sel` lit.  The font's letters, digits, space and ':'. */
#define BW2_MENU_TOP 36
#define BW2_MENU_ROW 38
void bw2_menu_draw(u8 *rgba, int w, int h, const char *title, const char *const *items, int n, int sel);

#endif
