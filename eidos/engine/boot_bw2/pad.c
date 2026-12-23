/*
 * engine/boot_bw2/pad.c -- the on-screen buttons (pad.h).
 *
 * The full picture (portrait) is BW2_PAD_W x h: L, LOG and R along its top,
 * SELECT and START in the middle of its bottom, the cross on the left and
 * A, B, X, Y on the right, in the DS's own places (X above, B below, Y
 * left, A right).  The side pictures (landscape) are BW2_PAD_SIDE_W x h:
 * the left one L on top, the cross, the status texts and SELECT; the right
 * one R on top, the diamond, LOG and START.  The cross reads diagonals: a
 * finger between two arms presses both.
 */
#include <math.h>
#include <string.h>

#include "input.h"
#include "pad.h"

int bw2_pad_height(int win_w, int win_h)
{
    int room, h;

    if (win_w <= 0 || (long long)win_h * 10 < (long long)win_w * 16) {
        return 0;               /* not a phone's portrait window (a desktop's
                                   512 x 768 has no buttons) */
    }
    /* the room under screens as wide as the window, but at least 36% of
     * the window: a 16:9 phone shrinks the screens for it */
    room = win_h - win_w * 3 / 2;
    if (room < win_h * 36 / 100) {
        room = win_h * 36 / 100;
    }
    h = (int)((long long)room * BW2_PAD_W / win_w);
    if (h < BW2_PAD_MIN_H) {
        return 0;
    }
    return h > BW2_PAD_MAX_H ? BW2_PAD_MAX_H : h;
}

int bw2_pad_side(int win_w, int win_h)
{
    int side;

    if (win_h <= 0 || win_w <= win_h) {
        return 0;               /* not a landscape window */
    }
    side = (win_w - win_h * 2 / 3) / 2;
    /* a side narrower than a fifth of the height has no room for the
     * cross at a size a thumb finds (a 4:3 tablet has a third) */
    return side * 5 >= win_h ? side : 0;
}

int bw2_pad_side_h(int win_w, int win_h)
{
    int side = bw2_pad_side(win_w, win_h);
    long long h;

    if (side <= 0) {
        return 0;
    }
    h = (long long)win_h * BW2_PAD_SIDE_W / side;
    if (h < BW2_PAD_MIN_H) {
        return 0;
    }
    return h > BW2_PAD_MAX_H ? BW2_PAD_MAX_H : (int)h;
}

/* The geometry of a picture. */
typedef struct PadGeom {
    int part, w, h;
    float r, d;                 /* button radius, cross arm and diamond reach */
    float cy;                   /* the cross's and the diamond's centre line */
    float dcx, acx;             /* the cross's and the diamond's centres */
    int top_h, bot_y, bot_h;    /* the shoulder row, the START/SELECT row */
} PadGeom;

static int part_width(int part)
{
    return part == BW2_PAD_FULL ? BW2_PAD_W : BW2_PAD_SIDE_W;
}

static void geom(int part, int h, PadGeom *g)
{
    float half, top, bot, rmax;

    g->part = part;
    g->w = part_width(part);
    g->h = h;
    g->top_h = 24;
    g->bot_h = 20;
    g->bot_y = h - g->bot_h - 4;
    top = (float)g->top_h + 4.0f;
    /* a side picture keeps two rows above its bottom bar: the status
     * texts on the left, LOG on the right */
    bot = (float)g->bot_y - (part == BW2_PAD_FULL ? 0.0f : 28.0f);
    g->cy = (top + bot) / 2.0f;
    half = (bot - top) / 2.0f - 2.0f;
    /* the arm is twice the radius: three radii either side of the centre;
     * the full picture has the cross and the diamond side by side (12
     * radii and the margins), a side picture one of them (6 radii) */
    rmax = part == BW2_PAD_FULL ? 19.0f : ((float)g->w - 8.0f) / 6.0f;
    if (rmax > 22.0f) {
        rmax = 22.0f;
    }
    g->r = half / 3.0f;
    if (g->r > rmax) {
        g->r = rmax;
    }
    if (g->r < 6.0f) {
        g->r = 6.0f;
    }
    g->d = g->r * 2.0f;
    if (part == BW2_PAD_FULL) {
        g->dcx = 4.0f + g->r + g->d;
        g->acx = (float)BW2_PAD_W - 4.0f - g->r - g->d;
    } else {
        g->dcx = g->acx = (float)g->w / 2.0f;
    }
}

typedef struct PadButton {
    u32 key;
    char label[7];
    int round;                  /* a disc (else a rounded bar) */
    int side;                   /* the landscape picture it is in */
} PadButton;

enum { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_X, B_Y, B_L, B_R, B_START, B_SELECT, B_LOG, B_COUNT };

static const PadButton BUTTONS[B_COUNT] = {
    { BW_KEY_UP, "", 1, BW2_PAD_LEFT }, { BW_KEY_DOWN, "", 1, BW2_PAD_LEFT },
    { BW_KEY_LEFT, "", 1, BW2_PAD_LEFT }, { BW_KEY_RIGHT, "", 1, BW2_PAD_LEFT },
    { BW_KEY_A, "A", 1, BW2_PAD_RIGHT }, { BW_KEY_B, "B", 1, BW2_PAD_RIGHT },
    { BW_KEY_X, "X", 1, BW2_PAD_RIGHT }, { BW_KEY_Y, "Y", 1, BW2_PAD_RIGHT },
    { BW_KEY_L, "L", 0, BW2_PAD_LEFT }, { BW_KEY_R, "R", 0, BW2_PAD_RIGHT },
    { BW_KEY_START, "START", 0, BW2_PAD_RIGHT }, { BW_KEY_SELECT, "SELECT", 0, BW2_PAD_LEFT },
    { BW2_PAD_LOG, "LOG", 0, BW2_PAD_RIGHT },
};

static int in_part(int part, int b)
{
    return part == BW2_PAD_FULL || BUTTONS[b].side == part;
}

/* A button's centre, and for a bar its half width and half height. */
static void place(const PadGeom *g, int b, float *x, float *y, float *hw, float *hh)
{
    float mid = (float)g->w / 2.0f;
    float bar_y = (float)g->bot_y + (float)g->bot_h / 2.0f;
    int full = g->part == BW2_PAD_FULL;

    *hw = *hh = g->r;
    switch (b) {
    case B_UP:     *x = g->dcx;        *y = g->cy - g->d; break;
    case B_DOWN:   *x = g->dcx;        *y = g->cy + g->d; break;
    case B_LEFT:   *x = g->dcx - g->d; *y = g->cy;        break;
    case B_RIGHT:  *x = g->dcx + g->d; *y = g->cy;        break;
    case B_X:      *x = g->acx;        *y = g->cy - g->d; break;
    case B_B:      *x = g->acx;        *y = g->cy + g->d; break;
    case B_Y:      *x = g->acx - g->d; *y = g->cy;        break;
    case B_A:      *x = g->acx + g->d; *y = g->cy;        break;
    case B_L:      *x = full ? 40.0f : mid;  *y = 13.0f; *hw = full ? 36.0f : 44.0f; *hh = 10.0f; break;
    case B_R:      *x = full ? 216.0f : mid; *y = 13.0f; *hw = full ? 36.0f : 44.0f; *hh = 10.0f; break;
    case B_LOG:    *x = full ? 128.0f : mid; *y = full ? 13.0f : (float)g->bot_y - 14.0f;
                   *hw = 20.0f; *hh = full ? 10.0f : 9.0f; break;
    case B_SELECT: *x = full ? 100.0f : mid; *y = bar_y; *hw = full ? 24.0f : 32.0f;
                   *hh = (float)g->bot_h / 2.0f; break;
    default:       *x = full ? 156.0f : mid; *y = bar_y; *hw = full ? 24.0f : 32.0f;
                   *hh = (float)g->bot_h / 2.0f; break;
    }
}

u32 bw2_pad_hit(int part, int h, float x, float y)
{
    PadGeom g;
    float dx, dy, reach;
    u32 keys = 0;
    int b;

    if (h < BW2_PAD_MIN_H) {
        return 0;
    }
    geom(part, h, &g);
    /* the cross: a square around its centre, read by direction */
    if (part != BW2_PAD_RIGHT) {
        dx = x - g.dcx;
        dy = y - g.cy;
        reach = g.d + g.r * 1.1f;   /* short of the rows above and below */
        if (dx > -reach && dx < reach && dy > -reach && dy < reach) {
            float dead = g.d * 0.4f;

            if (dx > dead) {
                keys |= BW_KEY_RIGHT;
            } else if (dx < -dead) {
                keys |= BW_KEY_LEFT;
            }
            if (dy > dead) {
                keys |= BW_KEY_DOWN;
            } else if (dy < -dead) {
                keys |= BW_KEY_UP;
            }
            return keys;
        }
    }
    /* the other buttons: the nearest disc within 1.35 radii, or the bar
     * the point is on (with a margin of 4 pixels) */
    {
        float best = 0.0f;
        int found = -1;

        for (b = B_A; b < B_COUNT; b++) {
            float bx, by, hw, hh;

            if (!in_part(part, b)) {
                continue;
            }
            place(&g, b, &bx, &by, &hw, &hh);
            dx = x - bx;
            dy = y - by;
            if (BUTTONS[b].round) {
                float d2 = dx * dx + dy * dy;
                float lim = hw * 1.35f;

                if (d2 <= lim * lim && (found < 0 || d2 < best)) {
                    best = d2;
                    found = b;
                }
            } else if (dx > -hw - 4.0f && dx < hw + 4.0f && dy > -hh - 4.0f && dy < hh + 4.0f) {
                return BUTTONS[b].key;
            }
        }
        return found >= 0 ? BUTTONS[found].key : 0;
    }
}

/* The letters the labels use, 5 x 7, a row a byte (bit 4 the left). */
static const struct { char c; u8 rows[7]; } FONT[] = {
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
    { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
    { 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } },   /* the menu's "W2" mark */
    { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } },
};

static void put(const PadGeom *g, u8 *rgba, int x, int y, const u8 c[3])
{
    if (x >= 0 && x < g->w && y >= 0 && y < g->h) {
        u8 *p = rgba + ((size_t)y * (size_t)g->w + (size_t)x) * 4;

        p[0] = c[0];
        p[1] = c[1];
        p[2] = c[2];
        p[3] = 255;
    }
}

static void text(const PadGeom *g, u8 *rgba, float cx, float cy, const char *s, int scale, const u8 c[3])
{
    int n = (int)strlen(s), i, row, col, sx, sy;
    int x0 = (int)(cx - (float)(n * 6 - 1) * (float)scale / 2.0f);
    int y0 = (int)(cy - 7.0f * (float)scale / 2.0f);

    for (i = 0; i < n; i++) {
        const u8 *rows = NULL;
        size_t f;

        for (f = 0; f < sizeof FONT / sizeof FONT[0]; f++) {
            if (FONT[f].c == s[i]) {
                rows = FONT[f].rows;
            }
        }
        if (rows == NULL) {
            continue;
        }
        for (row = 0; row < 7; row++) {
            for (col = 0; col < 5; col++) {
                if ((rows[row] >> (4 - col)) & 1) {
                    for (sy = 0; sy < scale; sy++) {
                        for (sx = 0; sx < scale; sx++) {
                            put(g, rgba, x0 + (i * 6 + col) * scale + sx, y0 + row * scale + sy, c);
                        }
                    }
                }
            }
        }
    }
}

/* ---- the buttons' look: the player's other ports' touch controls ----
 *
 * After the Galar X6 Native app's (touch_ui.c bubble, menu_icon): frosted
 * bubbles, each a soft shadow, a dark rim, a grey body, a small gloss spot
 * and a light ring, the label in white; a press shrinks the bubble a little
 * and brightens it.  The cross's arms carry a white dot towards their
 * direction, LOG is the settings bubble (three bars).  Drawn at
 * BW2_PAD_K times the picture's size with smooth edges; the hit areas stay
 * in the picture's units. */

#define K ((float)BW2_PAD_K)

/* 1 while bw2_hud_draw draws: a colour goes over the picture's own alpha
 * (straight), the picture see-through where nothing is drawn */
static int g_over_alpha;

static void blend(const PadGeom *g, u8 *rgba, int x, int y, const u8 c[3], float a)
{
    if (x >= 0 && x < g->w && y >= 0 && y < g->h && a > 0.0f) {
        u8 *p = rgba + ((size_t)y * (size_t)g->w + (size_t)x) * 4;
        int k;

        if (a > 1.0f) {
            a = 1.0f;
        }
        if (g_over_alpha) {
            float pa = (float)p[3] / 255.0f, oa = a + pa * (1.0f - a);

            for (k = 0; k < 3; k++) {
                p[k] = (u8)(((float)c[k] * a + (float)p[k] * pa * (1.0f - a)) / oa + 0.5f);
            }
            p[3] = (u8)(oa * 255.0f + 0.5f);
            return;
        }
        for (k = 0; k < 3; k++) {
            p[k] = (u8)((float)p[k] + ((float)c[k] - (float)p[k]) * a + 0.5f);
        }
        p[3] = 255;
    }
}

/* A pill (a disc when hw == hh) centred at x, y, in drawing pixels: filled,
 * or a ring `ring` wide inside its edge (ring > 0). */
static void pill(const PadGeom *g, u8 *rgba, float cx, float cy, float hw, float hh,
                 float ring, const u8 c[3], float a)
{
    int x0 = (int)(cx - hw - 2.0f), x1 = (int)(cx + hw + 2.0f);
    int y0 = (int)(cy - hh - 2.0f), y1 = (int)(cy + hh + 2.0f);
    int x, y;

    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
            float qx, d, cov;

            dx = dx < 0.0f ? -dx : dx;
            dy = dy < 0.0f ? -dy : dy;
            qx = dx - (hw - hh);
            if (qx < 0.0f) {
                qx = 0.0f;
            }
            d = sqrtf(qx * qx + dy * dy) - hh;      /* < 0 inside */
            if (ring > 0.0f) {
                float m = d + ring / 2.0f;

                d = (m < 0.0f ? -m : m) - ring / 2.0f;
            }
            cov = 0.5f - d;
            if (cov > 0.0f) {
                blend(g, rgba, x, y, c, a * (cov > 1.0f ? 1.0f : cov));
            }
        }
    }
}

static void bubble(const PadGeom *g, u8 *rgba, float cx, float cy, float hw, float hh, int on)
{
    static const u8 BLACK[3] = { 0, 0, 0 }, WHITE[3] = { 255, 255, 255 };
    static const u8 RING[3] = { 235, 236, 240 };
    int v = on ? 112 : 52;
    u8 rim[3], body[3];
    float k = on ? 0.95f : 1.0f, r;

    rim[0] = rim[1] = (u8)(v / 2);
    rim[2] = (u8)(v / 2 + 2);
    body[0] = (u8)v;
    body[1] = (u8)(v + 2);
    body[2] = (u8)(v + 6);
    hw *= k;
    hh *= k;
    r = hh;
    pill(g, rgba, cx, cy + r * 0.05f, hw * 1.02f, hh * 1.02f, 0.0f, BLACK, 0.18f);
    pill(g, rgba, cx, cy, hw, hh, 0.0f, rim, 0.40f);
    pill(g, rgba, cx, cy, hw - r * 0.1f, hh * 0.90f, 0.0f, body, on ? 0.70f : 0.45f);
    pill(g, rgba, cx - hw + hh * 0.72f, cy - hh * 0.38f, r * 0.22f, r * 0.22f, 0.0f, WHITE, 0.10f);
    pill(g, rgba, cx, cy, hw - r * 0.1f, hh * 0.90f, r * 0.07f > 1.5f ? r * 0.07f : 1.5f, RING,
         on ? 0.80f : 0.50f);
}

void bw2_pad_draw(int part, u8 *rgba, int h, u32 pressed, const char *left, const char *right)
{
    static const u8 BACK[3] = { 0x0B, 0x0D, 0x11 };
    static const u8 INK[3] = { 0xF4, 0xF5, 0xF8 };
    static const u8 DIM[3] = { 0x8A, 0x93, 0xA3 };
    PadGeom g, d;               /* g: the picture's units, d: the drawing's */
    int x, y, b;

    geom(part, h, &g);
    d = g;
    d.w = g.w * BW2_PAD_K;
    d.h = h * BW2_PAD_K;
    for (y = 0; y < d.h; y++) {
        for (x = 0; x < d.w; x++) {
            put(&d, rgba, x, y, BACK);
        }
    }
    if (h < BW2_PAD_MIN_H) {
        return;
    }
    for (b = 0; b < B_COUNT; b++) {
        float bx, by, hw, hh;
        int on;

        if (!in_part(part, b)) {
            continue;
        }
        place(&g, b, &bx, &by, &hw, &hh);
        on = (pressed & BUTTONS[b].key) != 0;
        bx *= K;
        by *= K;
        hw *= K;
        hh *= K;
        bubble(&d, rgba, bx, by, hw, hh, on);
        if (b <= B_RIGHT) {
            /* a cross arm: a white dot towards its direction */
            static const u8 WHITE[3] = { 255, 255, 255 };
            float ox = b == B_LEFT ? -0.42f : b == B_RIGHT ? 0.42f : 0.0f;
            float oy = b == B_UP ? -0.42f : b == B_DOWN ? 0.42f : 0.0f;

            pill(&d, rgba, bx + ox * hh, by + oy * hh, hh * 0.22f, hh * 0.22f, 0.0f, WHITE, 0.9f);
        } else if (b == B_LOG) {
            /* the settings bubble: three white bars */
            static const u8 WHITE[3] = { 255, 255, 255 };
            float bw = hh * 0.95f, bh = hh * 0.13f;
            int i;

            for (i = -1; i <= 1; i++) {
                pill(&d, rgba, bx, by + (float)i * hh * 0.32f, bw / 2.0f, bh / 2.0f, 0.0f, WHITE,
                     0.95f);
            }
        } else if (BUTTONS[b].label[0] != '\0') {
            int n = (int)strlen(BUTTONS[b].label);
            /* a letter as tall as about half the bubble; a word fits its bar */
            int scale = (int)(hh * (n == 1 ? 1.0f : 0.8f) / 7.0f);
            int fit = (int)(hw * 1.6f / (float)(n * 6));

            if (scale > fit) {
                scale = fit;
            }
            text(&d, rgba, bx, by, BUTTONS[b].label, scale < 1 ? 1 : scale, INK);
        }
    }
    if (part == BW2_PAD_FULL) {
        float y0 = ((float)g.bot_y + (float)g.bot_h / 2.0f) * K;

        if (left != NULL) {
            text(&d, rgba, 38.0f * K, y0, left, BW2_PAD_K, DIM);
        }
        if (right != NULL) {
            text(&d, rgba, 218.0f * K, y0, right, BW2_PAD_K, DIM);
        }
    } else if (part == BW2_PAD_LEFT) {
        if (left != NULL) {
            text(&d, rgba, (float)d.w / 2.0f, ((float)g.bot_y - 20.0f) * K, left, BW2_PAD_K, DIM);
        }
        if (right != NULL) {
            text(&d, rgba, (float)d.w / 2.0f, ((float)g.bot_y - 8.0f) * K, right, BW2_PAD_K, DIM);
        }
    }
}

void bw2_hud_draw(u8 *rgba, int w, int h, const char *label, int shape, int on)
{
    static const u8 WHITE[3] = { 255, 255, 255 }, INK[3] = { 0xF4, 0xF5, 0xF8 };
    static const u8 DARK[3] = { 0x10, 0x12, 0x16 };
    PadGeom g;
    float cx = (float)w / 2.0f, cy = (float)h / 2.0f, hh = (float)h / 2.0f - 2.0f;
    float hw = (float)w / 2.0f - 2.0f;

    memset(&g, 0, sizeof g);
    g.w = w;
    g.h = h;
    memset(rgba, 0, (size_t)w * (size_t)h * 4u);
    g_over_alpha = 1;
    if (shape == BW2_HUD_RING) {
        /* the stick's base: a dark see-through disc with a light ring */
        pill(&g, rgba, cx, cy, hh, hh, 0.0f, DARK, 0.28f);
        pill(&g, rgba, cx, cy, hh, hh, hh * 0.06f > 2.0f ? hh * 0.06f : 2.0f, WHITE, 0.55f);
    } else if (shape == BW2_HUD_KNOB) {
        pill(&g, rgba, cx, cy, hh, hh, 0.0f, WHITE, 0.55f);
        pill(&g, rgba, cx, cy, hh * 0.92f, hh * 0.92f, 0.0f, INK, 0.35f);
    } else {
        int n = label != NULL ? (int)strlen(label) : 0;
        int scale;

        if (shape == BW2_HUD_DISC) {
            hw = hh;
        }
        bubble(&g, rgba, cx, cy, hw, hh, on);
        if (label != NULL && strcmp(label, "=") == 0) {
            /* the menu bubble: three white bars */
            int i;

            for (i = -1; i <= 1; i++) {
                pill(&g, rgba, cx, cy + (float)i * hh * 0.32f, hh * 0.48f, hh * 0.07f, 0.0f, WHITE, 0.95f);
            }
        } else if (n > 0) {
            scale = (int)(hh * (n == 1 ? 1.0f : 0.75f) / 7.0f);
            if (scale > (int)(hw * 1.6f / (float)(n * 6))) {
                scale = (int)(hw * 1.6f / (float)(n * 6));
            }
            text(&g, rgba, cx, cy, label, scale < 1 ? 1 : scale, INK);
        }
    }
    g_over_alpha = 0;
}

#undef K

void bw2_menu_draw(u8 *rgba, int w, int h, const char *title, const char *const *items, int n, int sel)
{
    /* The app's look (HomeActivity.java): a graphite page, cards with a
     * border, the lit row in the cyan accent with dark text, and the "W2"
     * mark beside the title. */
    static const u8 BACK[3] = { 0x0B, 0x0D, 0x11 }, CARD[3] = { 0x14, 0x17, 0x1D };
    static const u8 EDGE[3] = { 0x26, 0x2B, 0x35 }, BRAND[3] = { 0x4F, 0xD1, 0xFF };
    static const u8 INK[3] = { 0xF0, 0xF2, 0xF5 }, ON_BRAND[3] = { 0x0B, 0x0D, 0x11 };
    PadGeom g;
    int x, y, i;

    memset(&g, 0, sizeof g);
    g.w = w;
    g.h = h;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            put(&g, rgba, x, y, BACK);
        }
    }
    /* the mark: a rounded square in the accent */
    for (y = 7; y < 29; y++) {
        for (x = 10; x < 32; x++) {
            int cx = x < 13 ? 13 - x : x > 28 ? x - 28 : 0;
            int cy = y < 10 ? 10 - y : y > 25 ? y - 25 : 0;

            if (cx * cx + cy * cy <= 9) {
                put(&g, rgba, x, y, BRAND);
            }
        }
    }
    text(&g, rgba, 21.0f, 18.0f, "W2", 1, ON_BRAND);
    text(&g, rgba, ((float)w + 40.0f) / 2.0f, 18.0f, title, 1, INK);
    for (x = 8; x < w - 8; x++) {
        put(&g, rgba, x, BW2_MENU_TOP - 2, EDGE);
    }
    for (i = 0; i < n; i++) {
        int y0 = BW2_MENU_TOP + i * BW2_MENU_ROW;
        int top = y0 + 4, bot = y0 + BW2_MENU_ROW - 4;

        for (y = top; y < bot; y++) {
            for (x = 8; x < w - 8; x++) {
                int edge = y == top || y == bot - 1 || x == 8 || x == w - 9;
                int corner = (y == top || y == bot - 1) && (x == 8 || x == w - 9);

                if (corner) {
                    continue;
                }
                put(&g, rgba, x, y, i == sel ? BRAND : edge ? EDGE : CARD);
            }
        }
        text(&g, rgba, (float)w / 2.0f, (float)y0 + (float)BW2_MENU_ROW / 2.0f, items[i], 2,
             i == sel ? ON_BRAND : INK);
    }
}
