/*
 * engine/boot_bw2/pad.c -- the on-screen buttons (pad.h).
 *
 * The picture is BW2_PAD_W x h: L and R along its top, START and SELECT in
 * the middle of its bottom, the cross on the left and A, B, X, Y on the
 * right, in the DS's own places (X above, B below, Y left, A right).  The
 * cross reads diagonals: a finger between two arms presses both.
 */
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

/* The geometry for a picture h tall. */
typedef struct PadGeom {
    float r, d;                 /* button radius, cross arm and diamond reach */
    float cy;                   /* the cross's and the diamond's centre line */
    float dcx, acx;             /* the cross's and the diamond's centres */
    int top_h, bot_y, bot_h;    /* the shoulder row, the START/SELECT row */
} PadGeom;

static void geom(int h, PadGeom *g)
{
    float half;

    g->top_h = 24;
    g->bot_h = 20;
    g->bot_y = h - g->bot_h - 4;
    g->cy = (float)(g->top_h + g->bot_y) / 2.0f;
    half = (float)(g->bot_y - g->top_h) / 2.0f - 2.0f;
    /* the arm is twice the radius, and the cross and the diamond side by
     * side fit the width: 12 radii and the margins */
    g->r = half / 3.0f;
    if (g->r > 19.0f) {
        g->r = 19.0f;
    }
    if (g->r < 6.0f) {
        g->r = 6.0f;
    }
    g->d = g->r * 2.0f;
    g->dcx = 4.0f + g->r + g->d;
    g->acx = (float)BW2_PAD_W - 4.0f - g->r - g->d;
}

typedef struct PadButton {
    u32 key;
    char label[7];
    int round;                  /* a disc (else a rounded bar) */
} PadButton;

enum { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_X, B_Y, B_L, B_R, B_START, B_SELECT, B_COUNT };

static const PadButton BUTTONS[B_COUNT] = {
    { BW_KEY_UP, "", 1 }, { BW_KEY_DOWN, "", 1 }, { BW_KEY_LEFT, "", 1 }, { BW_KEY_RIGHT, "", 1 },
    { BW_KEY_A, "A", 1 }, { BW_KEY_B, "B", 1 }, { BW_KEY_X, "X", 1 }, { BW_KEY_Y, "Y", 1 },
    { BW_KEY_L, "L", 0 }, { BW_KEY_R, "R", 0 },
    { BW_KEY_START, "START", 0 }, { BW_KEY_SELECT, "SELECT", 0 },
};

/* A button's centre, and for a bar its half width and half height. */
static void place(const PadGeom *g, int b, float *x, float *y, float *hw, float *hh)
{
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
    case B_L:      *x = 40.0f;  *y = 13.0f; *hw = 36.0f; *hh = 10.0f; break;
    case B_R:      *x = 216.0f; *y = 13.0f; *hw = 36.0f; *hh = 10.0f; break;
    case B_SELECT: *x = 100.0f; *y = (float)g->bot_y + (float)g->bot_h / 2.0f; *hw = 24.0f;
                   *hh = (float)g->bot_h / 2.0f; break;
    default:       *x = 156.0f; *y = (float)g->bot_y + (float)g->bot_h / 2.0f; *hw = 24.0f;
                   *hh = (float)g->bot_h / 2.0f; break;
    }
}

u32 bw2_pad_hit(int h, float x, float y)
{
    PadGeom g;
    float dx, dy, reach;
    u32 keys = 0;
    int b;

    if (h < BW2_PAD_MIN_H) {
        return 0;
    }
    geom(h, &g);
    /* the cross: a square around its centre, read by direction */
    dx = x - g.dcx;
    dy = y - g.cy;
    reach = g.d + g.r * 1.1f;   /* short of the START/SELECT row */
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
    /* the other buttons: the nearest disc within 1.35 radii, or the bar
     * the point is on (with a margin of 4 pixels) */
    {
        float best = 0.0f;
        int found = -1;

        for (b = B_A; b < B_COUNT; b++) {
            float bx, by, hw, hh;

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
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } },
};

static void put(u8 *rgba, int h, int x, int y, const u8 c[3])
{
    if (x >= 0 && x < BW2_PAD_W && y >= 0 && y < h) {
        u8 *p = rgba + ((size_t)y * BW2_PAD_W + (size_t)x) * 4;

        p[0] = c[0];
        p[1] = c[1];
        p[2] = c[2];
        p[3] = 255;
    }
}

static void text(u8 *rgba, int h, float cx, float cy, const char *s, int scale, const u8 c[3])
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
                            put(rgba, h, x0 + (i * 6 + col) * scale + sx, y0 + row * scale + sy, c);
                        }
                    }
                }
            }
        }
    }
}

void bw2_pad_draw(u8 *rgba, int h, u32 pressed)
{
    static const u8 BACK[3] = { 0x1C, 0x1C, 0x22 };
    static const u8 COLOR[B_COUNT][3] = {
        { 0x5A, 0x5A, 0x66 }, { 0x5A, 0x5A, 0x66 }, { 0x5A, 0x5A, 0x66 }, { 0x5A, 0x5A, 0x66 },
        { 0xC8, 0x3C, 0x3C }, { 0xD2, 0xB4, 0x32 }, { 0x3C, 0x64, 0xC8 }, { 0x3C, 0xA0, 0x50 },
        { 0x48, 0x48, 0x54 }, { 0x48, 0x48, 0x54 }, { 0x48, 0x48, 0x54 }, { 0x48, 0x48, 0x54 },
    };
    static const u8 INK[3] = { 0xF0, 0xF0, 0xF0 };
    PadGeom g;
    int x, y, b;

    for (y = 0; y < h; y++) {
        for (x = 0; x < BW2_PAD_W; x++) {
            put(rgba, h, x, y, BACK);
        }
    }
    if (h < BW2_PAD_MIN_H) {
        return;
    }
    geom(h, &g);
    for (b = 0; b < B_COUNT; b++) {
        float bx, by, hw, hh;
        u8 c[3];
        int k;

        place(&g, b, &bx, &by, &hw, &hh);
        for (k = 0; k < 3; k++) {
            int v = COLOR[b][k];

            c[k] = (u8)((pressed & BUTTONS[b].key) ? (v + 255) / 2 : v);
        }
        for (y = (int)(by - hh); y <= (int)(by + hh); y++) {
            for (x = (int)(bx - hw); x <= (int)(bx + hw); x++) {
                float dx = (float)x + 0.5f - bx, dy = (float)y + 0.5f - by;
                int in;

                if (BUTTONS[b].round) {
                    in = dx * dx + dy * dy <= hw * hw;
                } else {
                    /* a bar with ends as round as it is tall */
                    float ex = dx < 0 ? -dx : dx;

                    ex -= hw - hh;
                    in = ex <= 0 ? (dy <= hh && dy >= -hh) : ex * ex + dy * dy <= hh * hh;
                }
                if (in) {
                    put(rgba, h, x, y, c);
                }
            }
        }
        if (BUTTONS[b].label[0] != '\0') {
            int scale = (BUTTONS[b].round && g.r >= 14.0f) ? 2 : 1;

            text(rgba, h, bx, by, BUTTONS[b].label, scale, INK);
        }
    }
}
