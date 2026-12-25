/*
 * engine/boot_bw2/main.c -- the Black 2 boot, headless (docs/port-bw2.md,
 * "O executável do Black 2").
 *
 * engine/boot/ runs Black's boot with the mods, the launcher and the
 * window; this is the Black 2 boot's first runner: the emulated machine at
 * power-on, the overlays installed, the link-time constants, the frame loop
 * as the OS layer's halt hook, and the game's own main loop (pokebw2's
 * game_main.c `main`, compiled as NitroMain: cmake/bw2.cmake).
 *
 *     eidos_bw2_boot <data root> [frames]
 *
 * The data root holds the player's extract (extract/, tools/extract or the
 * installer's).  The run stops after `frames` frames (0, the default with a
 * window: never; 600 without), or earlier at a panic (sdk/panic.c), which
 * names the stub or the check that stopped it: how far the boot gets.
 *
 * With SDL3 (EIDOS_BW2_WINDOW) the two screens show in a window, one above
 * the other, and the keyboard and the pointer drive the buttons and the
 * touch panel: arrows, Z = A, X = B, A = Y, S = X, Q = L, W = R, Enter =
 * START, right Shift = SELECT; a click on the lower screen is the stylus.
 * A portrait window (a phone) has buttons under the screens (pad.h), and a
 * finger on the lower screen is the stylus.
 *
 * With no data root, or with the phone's options (host/main.c), the run
 * plays the player's own extraction, made on the first run from the ROM
 * they choose (bw2_install).
 */

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "dsmem.h"
#include "os.h"
#include "vfs.h"
#include "armdata.h"
#include "overlay_image.h"
#include "frame.h"
#include "hw3d.h"
#include "input.h"
#include "g2d.h"
#include "arm7/arm7.h"
#include "save.h"
#include "texpack.h"
#include "texpack_full.h"
#include "arm7/snd.h"
#include "plat_crash.h"

#if defined(EIDOS_BW2_WINDOW)
#include <SDL3/SDL.h>
#include "install.h"
#include "picker.h"
#include "pad.h"
#include "plat_gl.h"
#ifdef EIDOS_BW2_UI
void bw2_ui_poslog(u32 frame);
void bw2_backdrop_frame(void);
#endif
#ifdef EIDOS_BW2_UI
#include "ui.h"
#endif

#if !defined(EIDOS_BW2_BUILD)
#define EIDOS_BW2_BUILD 0
#endif
#define BW2_STR2(x) #x
#define BW2_STR(x) BW2_STR2(x)
#endif

#if defined(EIDOS_BW2_IS_WHITE2)
#define BW2_TITLE "White 2"
#else
#define BW2_TITLE "Black 2"
#endif

void NitroMain(void);
void bw_boot_link_init(void);
extern const BwOvlImageSet bw_ovl_set_bw2;

static EidosFrameLoop g_loop;
static u8 g_top[256 * 192 * 4];
static u8 g_bottom[256 * 192 * 4];
#if defined(EIDOS_BW2_WINDOW)
static u64 g_limit = 0;
static SDL_Window *g_window;
static SDL_Renderer *g_renderer;
/* the GPU presenter (engine/platform/plat_gl.h) when the window has OpenGL:
 * then every picture below is a GL texture and the 3D is drawn by the GPU
 * at the window's size; NULL: SDL's renderer draws, the 3D the CPU's */
static EidosGl *g_gl;
/* A picture the window shows: an SDL texture or a GL one. */
typedef struct Bw2Img {
    SDL_Texture *t;
    unsigned gl;
    int w, h, linear;
} Bw2Img;
static Bw2Img g_img_top, g_img_low;     /* the two screens as composed */
static u8 g_screens[256 * 384 * 4];
/* a phone's window: the buttons (pad.h), one picture under the screens in
 * portrait, one either side of them in landscape (the eidos app turns
 * phones landscape) */
typedef struct Bw2PadPic {
    int part, h;                        /* pad.h's part, its height (0: none) */
    SDL_FRect rect;                     /* where it shows */
    Bw2Img img;
    u32 drawn;                          /* the buttons lit in the picture */
    int drawn_h, drawn_gen, drawn_one;
    u8 px[BW2_PAD_PX];
} Bw2PadPic;
static Bw2PadPic g_pads[2];
static int g_npads;
static u32 g_lit;                       /* the buttons held this frame */
/* The debug menu (the LOG button): open, the lit row, and whether the log
 * takes the state every second (and a screenshot every 10). */
static int g_menu, g_menu_sel, g_rec;
static int g_menu_release;      /* closed: the game waits for every release */
static Bw2Img g_menu_img;
static u8 g_menu_px[256 * 192 * 4];
static int g_menu_drawn = -1;
#define BW2_MENU_ITEMS 6
static u32 g_unsupported[2];            /* what the 2D renderer left out */
/* the debug log of a phone run (bw2_debug_open): its folder, "" when the
 * run writes to its own output */
static char g_debug_dir[1100];
static char g_status_left[24] = "B" BW2_STR(EIDOS_BW2_BUILD), g_status_right[16];   /* frames, fps */
static int g_status_gen;
static SDL_FRect g_screen_rect;
/*
 * The one-screen layout (docs/one-screen-ui.md, the idea of Black's
 * engine/ui): in a landscape window the world fills the window, its 3D
 * widened to the window's shape (the DS's vertical view kept, more shown to
 * the sides, g3d_hw_set_view_scale) and the screen's 2D layers at the DS's
 * shape in the middle; the lower screen comes up as a panel when the
 * player asks for it (the button at the top right), where the stylus
 * touches it.  A portrait window keeps the two screens above each other.
 */
/* the player's choice (the home screen's Telas card: EIDOS_BW2_LAYOUT, and
 * the LOG menu): the screens above each other, side by side, or one */
enum { BW2_LAYOUT_STACK, BW2_LAYOUT_SIDE, BW2_LAYOUT_ONE, BW2_LAYOUTS };
static int g_layout = -1;
static int g_one;                       /* the layout in force this frame */
static int g_panel;                     /* the lower screen shown as a panel */
static int g_world_ds;                  /* the world in the DS's own frame (a room) */
static int g_wide_px = 256;             /* the widened view's width in DS pixels */
static SDL_FRect g_world_rect, g_ds_rect, g_panel_rect, g_toggle_rect;
static int g_side;                      /* this frame: the two screens side by side */
/*
 * The one-screen layout's own controls, the controller hidden as Black's
 * eidos plays: a stick that comes up where a finger lands on the left, A and
 * B at the bottom right, the other buttons in a bar along the top, and
 * CONTROLE, TELA 2 and the menu at the bottom left.  CONTROLE brings the full
 * controller (pad.h) back, and hides it again.
 */
#define BW2_HUD_PANEL 0x40000000u       /* the lower screen's panel */
#define BW2_HUD_PADS  0x20000000u       /* the full controller */
enum { H_CTRL, H_PANEL, H_LOG, H_L, H_Y, H_SELECT, H_START, H_X, H_R, H_A, H_B, H_N };
typedef struct Bw2Hud {
    u32 key;
    const char *label;
    int shape;
    SDL_FRect r;
    int shown;
    Bw2Img img;
    int drawn_on, drawn_w, drawn_h;
} Bw2Hud;
static Bw2Hud g_hud[H_N] = {
    { BW2_HUD_PADS, "CONTROLE", BW2_HUD_CHIP }, { BW2_HUD_PANEL, "TELA 2", BW2_HUD_CHIP },
    { 0x80000000u /* BW2_PAD_LOG */, "=", BW2_HUD_DISC },
    { BW_KEY_L, "L", BW2_HUD_CHIP }, { BW_KEY_Y, "Y ITEM", BW2_HUD_CHIP },
    { BW_KEY_SELECT, "SELECT", BW2_HUD_CHIP }, { BW_KEY_START, "START", BW2_HUD_CHIP },
    { BW_KEY_X, "X MENU", BW2_HUD_CHIP }, { BW_KEY_R, "R", BW2_HUD_CHIP },
    { BW_KEY_A, "A", BW2_HUD_DISC }, { BW_KEY_B, "B", BW2_HUD_DISC },
};
static int g_pads_on = -1;              /* the full controller in the one-screen layout */
/* the menu button over the eidos interface (one screen): its top right corner */
static SDL_FRect g_ui_menu_r;
static Bw2Img g_ui_menu_img;
static int g_ui_menu_on = -1, g_ui_menu_w, g_ui_menu_h;
static int g_hud_on;                    /* this frame: the one-screen controls */
/* the floating stick: the pointer that holds it (a finger slot, or
 * BW2_FINGERS the mouse), where it landed and where it is */
static struct { int on, slot; float ox, oy, x, y; } g_stick;
static float g_stick_r;
static SDL_FRect g_stick_zone;
static Bw2Img g_img_ring, g_img_knob;
static SDL_FRect g_side_top, g_side_low;
static Bw2Img g_img3d, g_img2d, g_img_toggle, g_img_behind;
static unsigned g_gl3d;                 /* the GPU's 3D frame, kept as a texture */
static u8 g_f1[256 * 192 * 4];          /* the 3D frame at DS size */
static u8 g_sent[256 * 192 * 4], g_over[256 * 192 * 4];
static u8 g_sentinel[256 * 192 * 4];    /* a 3D layer of one colour no art uses */
static u8 g_white[256 * 192 * 4];       /* the GPU's 3D stand-in: opaque white */
static u8 g_zero[256 * 192 * 4];        /* the main screen over a black 3D layer */
static u8 g_behind[256 * 192 * 4];      /* the main screen with its 3D layer off */
/* the fingers down, in window coordinates */
#define BW2_FINGERS 10
static struct { SDL_FingerID id; float x, y; int down; } g_fingers[BW2_FINGERS];
#ifdef EIDOS_BW2_UI
/*
 * The eidos interface (engine/ui) in the one-screen layout, as Black's eidos
 * runs it (engine/boot/render.c, engine/platform/platform.c): each frame it
 * is given the window, the pointer, the keys and the two DS screens; it
 * answers with a view (the world, or the two screens) and a canvas drawn
 * over everything, and the on-screen controller's controls when the player
 * shows it.  A finger on a control holds its keys; any other is the
 * interface's pointer.
 */
#define BW2_TC_MAX 16
static int g_ui_on;                     /* this frame: the interface runs */
static EidosUiView g_uiv;
static const EidosUiCanvas *g_uic;
static u32 g_uic_gen = 0xFFFFFFFFu;
static Bw2Img g_img_ui;
static EidosTouchControl g_tc[BW2_TC_MAX];  /* window pixels */
static int g_tc_n;
static int g_finger_ctl[BW2_FINGERS + 1];   /* the control a finger went down on, -1 none, -2 the pointer */
static u32 g_touch_keys;
static int g_stick_on, g_stick_dx, g_stick_dy;
static EidosUiMouse g_uim;
#endif

/* Where the screens and the buttons go in a window of w x h. */
static void bw2_layout(int w, int h)
{
    float sh, sw;
    int full = bw2_pad_height(w, h), side = bw2_pad_side(w, h);

    g_npads = 0;
    sh = (float)h;
    if (full > 0) {
        Bw2PadPic *p = &g_pads[g_npads++];

        p->part = BW2_PAD_FULL;
        p->h = full;
        p->rect.w = (float)w;
        p->rect.h = (float)full * (float)w / (float)BW2_PAD_W;
        p->rect.x = 0.0f;
        p->rect.y = (float)h - p->rect.h;
        sh = p->rect.y;
    } else if (side > 0) {
        int i;

        for (i = 0; i < 2; i++) {
            Bw2PadPic *p = &g_pads[g_npads++];

            p->part = i == 0 ? BW2_PAD_LEFT : BW2_PAD_RIGHT;
            p->h = bw2_pad_side_h(w, h);
            p->rect.w = (float)side;
            p->rect.h = (float)p->h * (float)side / (float)BW2_PAD_SIDE_W;
            p->rect.x = i == 0 ? 0.0f : (float)(w - side);
            p->rect.y = ((float)h - p->rect.h) / 2.0f;
        }
    }
    sw = sh * 2.0f / 3.0f;
    if (sw > (float)w) {
        sw = (float)w;
        sh = sw * 1.5f;
    }
    g_screen_rect.w = sw;
    g_screen_rect.h = sh;
    g_screen_rect.x = ((float)w - sw) / 2.0f;
    g_screen_rect.y = full > 0 ? 0.0f : ((float)h - sh) / 2.0f;
    if (g_layout < 0) {
        const char *e = getenv("EIDOS_BW2_LAYOUT");

        g_layout = e == NULL ? BW2_LAYOUT_STACK
                 : strcmp(e, "side") == 0 ? BW2_LAYOUT_SIDE
                 : strcmp(e, "one") == 0 ? BW2_LAYOUT_ONE : BW2_LAYOUT_STACK;
    }
    g_one = g_layout != BW2_LAYOUT_STACK && w > h;
    if (g_one) {
        float s = (float)h / 192.0f, ww, size;
        int wide = (int)((float)w / s);

        /* no more than 448 DS pixels: past that the game's culling and its
         * maps' edges show */
        wide = wide < 256 ? 256 : wide > 448 ? 448 : wide;
        g_wide_px = wide;
        ww = (float)wide * s;
        g_world_rect.x = ((float)w - ww) / 2.0f;
        g_world_rect.y = 0.0f;
        g_world_rect.w = ww;
        g_world_rect.h = (float)h;
        g_ds_rect.w = 256.0f * s;
        g_ds_rect.h = (float)h;
        g_ds_rect.x = ((float)w - g_ds_rect.w) / 2.0f;
        g_ds_rect.y = 0.0f;
        g_panel_rect.h = (float)h * 0.44f;
        g_panel_rect.w = g_panel_rect.h * 4.0f / 3.0f;
        g_panel_rect.x = ((float)w - g_panel_rect.w) / 2.0f;
        g_panel_rect.y = (float)h - g_panel_rect.h - (float)h * 0.02f;
        {
            /* a scene with no world to widen (the title, the menus, the
             * name entry): the two screens side by side, as Black's
             * interface falls back to them */
            float room = (float)w - 2.0f * ((float)h * 0.30f < (float)h / 4.0f ? (float)h / 4.0f : (float)h * 0.30f);
            float sc;

            /* between the buttons, unless that leaves the screens too small */
            room = room < (float)w * 0.6f ? (float)w : room;
            sc = room / 512.0f < (float)h / 192.0f ? room / 512.0f : (float)h / 192.0f;

            g_side_top.w = g_side_low.w = 256.0f * sc;
            g_side_top.h = g_side_low.h = 192.0f * sc;
            g_side_top.x = ((float)w - 512.0f * sc) / 2.0f;
            g_side_low.x = g_side_top.x + 256.0f * sc;
            g_side_top.y = g_side_low.y = ((float)h - 192.0f * sc) / 2.0f;
        }
        {
            /* the one-screen controls (g_hud) */
            float bar = (float)h * 0.085f, m = (float)h * 0.02f, d = (float)h * 0.19f;
            float one = bar * 1.6f, word = bar * 3.4f, x;
            int k;

            if (g_pads_on < 0) {
                g_pads_on = getenv("EIDOS_BW2_PADS") != NULL;
            }
            g_hud_on = !g_pads_on;
            for (k = 0; k < H_N; k++) {
                g_hud[k].shown = g_hud_on;
            }
            /* the top bar: L, Y, SELECT from the left; R, X, START from the right */
            x = m;
            g_hud[H_L].r = (SDL_FRect){ x, m, one, bar };
            x += one + m;
            g_hud[H_Y].r = (SDL_FRect){ x, m, word, bar };
            x += word + m;
            g_hud[H_SELECT].r = (SDL_FRect){ x, m, word, bar };
            x = (float)w - m - one;
            g_hud[H_R].r = (SDL_FRect){ x, m, one, bar };
            x -= word + m;
            g_hud[H_X].r = (SDL_FRect){ x, m, word, bar };
            x -= word + m;
            g_hud[H_START].r = (SDL_FRect){ x, m, word, bar };
            /* the bottom left: CONTROLE, TELA 2, the menu */
            x = m;
            g_hud[H_CTRL].r = (SDL_FRect){ x, (float)h - m - bar, word * 1.15f, bar };
            x += word * 1.15f + m;
            g_hud[H_PANEL].r = (SDL_FRect){ x, (float)h - m - bar, word, bar };
            x += word + m;
            g_hud[H_LOG].r = (SDL_FRect){ x, (float)h - m - bar, bar, bar };
            /* A and B at the bottom right, as a DS's right hand finds them */
            g_hud[H_A].r = (SDL_FRect){ (float)w - m - d, (float)h - m - d * 1.75f, d, d };
            g_hud[H_B].r = (SDL_FRect){ (float)w - m * 2.0f - d * 1.85f, (float)h - m - d, d, d };
            if (g_ds_rect.x >= word * 1.15f + 2.0f * m) {
                /* room either side of the DS's 4:3 picture: the buttons in
                 * columns there, off the game's text boxes; L, Y, SELECT and
                 * the bottom row on the left, R, X, START on the right */
                float cw = g_ds_rect.x - 2.0f * m, row = bar + m;

                if (cw > word * 1.3f) {
                    cw = word * 1.3f;
                }
                g_hud[H_L].r = (SDL_FRect){ m, m, cw, bar };
                g_hud[H_Y].r = (SDL_FRect){ m, m + row, cw, bar };
                g_hud[H_SELECT].r = (SDL_FRect){ m, m + row * 2.0f, cw, bar };
                g_hud[H_R].r = (SDL_FRect){ (float)w - m - cw, m, cw, bar };
                g_hud[H_X].r = (SDL_FRect){ (float)w - m - cw, m + row, cw, bar };
                g_hud[H_START].r = (SDL_FRect){ (float)w - m - cw, m + row * 2.0f, cw, bar };
                g_hud[H_CTRL].r = (SDL_FRect){ m, (float)h - row * 3.0f, cw, bar };
                g_hud[H_PANEL].r = (SDL_FRect){ m, (float)h - row * 2.0f, cw, bar };
                g_hud[H_LOG].r = (SDL_FRect){ m, (float)h - row, bar, bar };
            }
            g_ui_menu_r = (SDL_FRect){ (float)w - m - bar * 1.15f, m, bar * 1.15f, bar * 1.15f };
            /* the stick: anywhere on the left, between the bars */
            g_stick_r = (float)h * 0.12f;
            g_stick_zone = (SDL_FRect){ 0.0f, m * 2.0f + bar, (float)w * 0.42f,
                                        (float)h - 4.0f * m - 2.0f * bar };
            if (g_ds_rect.x >= word * 1.15f + 2.0f * m) {
                g_stick_zone.y = g_hud[H_SELECT].r.y + bar + m;
                g_stick_zone.h = g_hud[H_CTRL].r.y - m - g_stick_zone.y;
            }
            if (!g_hud_on) {
                /* the full controller: CONTROLE alone, at the top between its sides */
                g_hud[H_CTRL].shown = 1;
                g_hud[H_CTRL].r = (SDL_FRect){ ((float)w - word) / 2.0f, m * 0.5f, word, bar * 0.8f };
            }
        }
        size = (float)h * 0.12f;
        g_toggle_rect.w = size;
        g_toggle_rect.h = size;
        g_toggle_rect.x = (float)w - size - (float)h * 0.03f;
        g_toggle_rect.y = (float)h * 0.03f;
        /* over the world the buttons are smaller: about a third of the
         * height each side, so the middle (the game's text) stays clear */
        {
            int k;
            float side1 = (float)h * 0.30f;

            side1 = side1 < (float)h / 4.0f ? (float)h / 4.0f : side1;
            for (k = 0; k < g_npads; k++) {
                Bw2PadPic *p = &g_pads[k];

                if (p->part == BW2_PAD_FULL || p->rect.w <= side1) {
                    continue;
                }
                p->h = (int)((float)h * (float)BW2_PAD_SIDE_W / side1);
                p->h = p->h > BW2_PAD_MAX_H ? BW2_PAD_MAX_H : p->h;
                p->rect.w = side1;
                p->rect.h = (float)p->h * side1 / (float)BW2_PAD_SIDE_W;
                p->rect.x = p->part == BW2_PAD_LEFT ? 0.0f : (float)w - side1;
                p->rect.y = ((float)h - p->rect.h) / 2.0f;
            }
        }
        if (g_hud_on) {
            g_npads = 0;
        }
    } else {
        int k;

        g_hud_on = 0;
        for (k = 0; k < H_N; k++) {
            g_hud[k].shown = 0;
        }
        g_stick.on = 0;
    }
    {
        static int last_w, last_h;

        if (w != last_w || h != last_h) {
            printf("janela %dx%d: %d imagem(ns) de botoes (retrato %d, lateral %d)\n", w, h, g_npads, full,
                   side);
            last_w = w;
            last_h = h;
        }
    }
}

static void bw2_finger(const SDL_TouchFingerEvent *f, int w, int h, int down)
{
    int i, free_slot = -1;

    for (i = 0; i < BW2_FINGERS; i++) {
        if (g_fingers[i].down && g_fingers[i].id == f->fingerID) {
            break;
        }
        if (!g_fingers[i].down && free_slot < 0) {
            free_slot = i;
        }
    }
    if (i == BW2_FINGERS) {
        if (!down || free_slot < 0) {
            return;
        }
        i = free_slot;
    }
    g_fingers[i].id = f->fingerID;
    g_fingers[i].x = f->x * (float)w;
    g_fingers[i].y = f->y * (float)h;
    g_fingers[i].down = down;
}

/* ------------------------------------------------------------------ */
/* The window's pictures, through the GPU presenter or SDL's renderer   */
/* ------------------------------------------------------------------ */

/* window coordinates to the GL framebuffer's pixels (a high-density
 * screen has more pixels than coordinates) */
static float g_px_k = 1.0f;
static int g_px_w, g_px_h;
/* the LOG menu's capture, taken as the window shows it at the frame's end
 * ("" none); and which renderer draws, for the log */
static char g_shot_path[1200];
static char g_gfx_line[96];

static void bw2_px_rect(const SDL_FRect *r, int *x, int *y, int *w, int *h)
{
    int x0 = (int)(r->x * g_px_k + 0.5f), y0 = (int)(r->y * g_px_k + 0.5f);
    int x1 = (int)((r->x + r->w) * g_px_k + 0.5f), y1 = (int)((r->y + r->h) * g_px_k + 0.5f);

    *x = x0;
    *y = y0;
    *w = x1 - x0;
    *h = y1 - y0;
}

/* Fill a picture with w x h straight RGBA pixels (linear: smoothed when
 * scaled, as the buttons drawn larger than shown; else the DS's pixels
 * sharp). */
static void bw2_img_set(Bw2Img *im, const u8 *rgba, int w, int h, int linear)
{
    if (rgba == NULL || w <= 0 || h <= 0) {
        return;
    }
    if (g_gl != NULL) {
        int same = im->gl != 0 && im->w == w && im->h == h;

        im->gl = eidos_gl_view_upload(g_gl, im->gl, rgba, w, h, same);
        if (!same || im->linear != linear) {
            eidos_gl_view_filter(g_gl, im->gl, linear);
        }
    } else {
        if (im->t != NULL && (im->w != w || im->h != h)) {
            SDL_DestroyTexture(im->t);
            im->t = NULL;
        }
        if (im->t == NULL) {
            im->t = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
            if (im->t != NULL) {
                SDL_SetTextureBlendMode(im->t, SDL_BLENDMODE_BLEND);
            }
        }
        if (im->t != NULL) {
            SDL_SetTextureScaleMode(im->t, linear ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
            SDL_UpdateTexture(im->t, NULL, rgba, w * 4);
        }
    }
    im->w = w;
    im->h = h;
    im->linear = linear;
}

/* Draw a picture over `dst`, blended by its alpha. */
static void bw2_img_draw(const Bw2Img *im, const SDL_FRect *dst)
{
    if (g_gl != NULL) {
        int x, y, w, h;

        if (im->gl != 0) {
            bw2_px_rect(dst, &x, &y, &w, &h);
            eidos_gl_view_draw(g_gl, im->gl, 2, x, y, w, h, 0, NULL);
        }
    } else if (im->t != NULL) {
        SDL_RenderTexture(g_renderer, im->t, NULL, dst);
    }
}

/* A rectangle of one colour, blended by `a`. */
static void bw2_fill(u8 r, u8 g, u8 b, u8 a, const SDL_FRect *dst)
{
    if (g_gl != NULL) {
        /* a one-pixel picture of each colour of the frame */
        static Bw2Img fills[4];
        static u32 colour[4];
        static int next;
        u32 c = ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8) | a;
        int i;

        for (i = 0; i < 4 && !(fills[i].gl != 0 && colour[i] == c); i++) {
        }
        if (i == 4) {
            u8 px[4] = { r, g, b, a };

            i = next;
            next = (next + 1) % 4;
            bw2_img_set(&fills[i], px, 1, 1, 0);
            colour[i] = c;
        }
        bw2_img_draw(&fills[i], dst);
        return;
    }
    SDL_SetRenderDrawBlendMode(g_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_renderer, r, g, b, a);
    SDL_RenderFillRect(g_renderer, dst);
    SDL_SetRenderDrawBlendMode(g_renderer, SDL_BLENDMODE_NONE);
}

static void bw2_draw_begin(void)
{
    if (g_gl != NULL) {
        int w = 1, h = 1;

        SDL_GetWindowSize(g_window, &w, &h);
        if (!SDL_GetWindowSizeInPixels(g_window, &g_px_w, &g_px_h) || g_px_w <= 0 || g_px_h <= 0) {
            g_px_w = w;
            g_px_h = h;
        }
        g_px_k = w > 0 ? (float)g_px_w / (float)w : 1.0f;
        eidos_gl_view_begin(g_gl, g_px_w, g_px_h, 0x000000u);
        return;
    }
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
}

/* EIDOS_BW2_WINSHOT=<file> with EIDOS_BW2_SHOT_EVERY=<n>: the window as
 * shown, every n frames, as <file>.<frame>.bmp */
static void bw2_draw_shot(void)
{
    const char *ws = getenv("EIDOS_BW2_WINSHOT"), *ev = getenv("EIDOS_BW2_SHOT_EVERY");
    u64 fr = eidos_frame_count(&g_loop);
    SDL_Surface *sf = NULL;
    u8 *px = NULL;
    char path[1100];

    if (ws == NULL || ev == NULL || atol(ev) <= 0 || fr % (u64)atol(ev) != 0u) {
        return;
    }
    if (g_gl != NULL) {
        px = (u8 *)malloc((size_t)g_px_w * (size_t)g_px_h * 4u);
        if (px != NULL && eidos_gl_view_read(g_gl, px) == 0) {
            sf = SDL_CreateSurfaceFrom(g_px_w, g_px_h, SDL_PIXELFORMAT_RGBA32, px, g_px_w * 4);
        }
    } else {
        sf = SDL_RenderReadPixels(g_renderer, NULL);
    }
    snprintf(path, sizeof path, "%s.%06llu.bmp", ws, (unsigned long long)fr);
    if (sf != NULL) {
        SDL_SaveBMP(sf, path);
        SDL_DestroySurface(sf);
    }
    free(px);
}

/* The window as shown, at half its size (a phone's window is large), as a
 * BMP for the LOG menu's capture. */
static void bw2_draw_debug_shot(void)
{
    SDL_Surface *sf = NULL;
    u8 *px = NULL, *half = NULL;
    int w = 0, h = 0, x, y;

    if (g_shot_path[0] == '\0') {
        return;
    }
    if (g_gl != NULL) {
        w = g_px_w;
        h = g_px_h;
        px = (u8 *)malloc((size_t)w * (size_t)h * 4u);
        if (px == NULL || eidos_gl_view_read(g_gl, px) != 0) {
            free(px);
            px = NULL;
        }
    } else {
        /* SDL's renderer: the window at its own size */
        sf = SDL_RenderReadPixels(g_renderer, NULL);
    }
    if (px != NULL && w >= 2 && h >= 2) {
        int hw = w / 2, hh = h / 2;

        half = (u8 *)malloc((size_t)hw * (size_t)hh * 4u);
        for (y = 0; half != NULL && y < hh; y++) {
            for (x = 0; x < hw; x++) {
                memcpy(half + ((size_t)y * hw + x) * 4, px + ((size_t)y * 2 * w + (size_t)x * 2) * 4, 4);
                half[((size_t)y * hw + x) * 4 + 3] = 255;
            }
        }
        sf = half != NULL ? SDL_CreateSurfaceFrom(hw, hh, SDL_PIXELFORMAT_RGBA32, half, hw * 4) : NULL;
    }
    if (sf != NULL && SDL_SaveBMP(sf, g_shot_path)) {
        printf("captura: %s\n", g_shot_path);
    } else {
        printf("captura falhou: %s\n", SDL_GetError());
    }
    if (sf != NULL) {
        SDL_DestroySurface(sf);
    }
    free(half);
    free(px);
    g_shot_path[0] = '\0';
}

static void bw2_draw_end(void)
{
    bw2_draw_shot();
    bw2_draw_debug_shot();
    if (g_gl != NULL) {
        eidos_gl_view_end(g_gl);
    } else {
        SDL_RenderPresent(g_renderer);
    }
}

static int bw2_window_open(void)
{
    int ww = 512, wh = 768;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        fprintf(stderr, "eidos_bw2_boot: SDL_Init: %s\n", SDL_GetError());
        return -1;
    }
    /* a finger is read as a finger (bw2_finger), not as the mouse too */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    {
        /* EIDOS_BW2_WIN=<w>x<h>: the window's size (a run with no one at
         * the keys, in a phone's shape) */
        const char *e = getenv("EIDOS_BW2_WIN");

        if (e != NULL && sscanf(e, "%dx%d", &ww, &wh) != 2) {
            ww = 512;
            wh = 768;
        }
    }
    /* OpenGL first (the GPU presenter, as Black's eidos draws), SDL's
     * renderer when it cannot be had (EIDOS_BW2_NOGL=1: SDL's always) */
    if (getenv("EIDOS_BW2_NOGL") == NULL) {
        g_window = SDL_CreateWindow("eidos - " BW2_TITLE, ww, wh, SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL);
        g_gl = g_window != NULL ? eidos_gl_create(g_window) : NULL;
        if (g_gl == NULL && g_window != NULL) {
            SDL_DestroyWindow(g_window);
            g_window = NULL;
        }
    }
    if (g_gl != NULL) {
        g3d_hw_set_snapshot_edit(texpack_full_edit);    /* (sprites drawn whole: texpack_full.h) */
    }
    if (g_gl != NULL) {
        int has3d = eidos_gl_has3d(g_gl);

        /* VSync paces the frames on a phone; a run with no one at the
         * keys goes as fast as it can */
        eidos_gl_set_vsync(g_gl, getenv("EIDOS_BW2_FAST") == NULL);
        /* the GPU draws the 3D from the frame's snapshot */
        g3d_hw_snapshot_enable(has3d);
        snprintf(g_gfx_line, sizeof g_gfx_line, "graficos: OpenGL, 3D %s",
                 has3d ? "na GPU" : "na CPU (a GPU nao montou o 3D)");
    } else {
        g_window = SDL_CreateWindow("eidos - " BW2_TITLE, ww, wh, SDL_WINDOW_RESIZABLE);
        g_renderer = g_window != NULL ? SDL_CreateRenderer(g_window, NULL) : NULL;
        if (g_renderer == NULL) {
            fprintf(stderr, "eidos_bw2_boot: no window: %s\n", SDL_GetError());
            return -1;
        }
        snprintf(g_gfx_line, sizeof g_gfx_line, "graficos: renderer do SDL, 3D na CPU");
    }
    g_pads[0].drawn_gen = g_pads[1].drawn_gen = -1;
    printf("%s\n", g_gfx_line);
    return 0;
}

static void bw2_debug_snapshot(const char *why);

#ifdef EIDOS_BW2_UI
/* The on-screen controller's control under a point (window pixels), -1 none. */
static int bw2_tc_at(int x, int y)
{
    int i;

    for (i = 0; i < g_tc_n; i++) {
        if (x >= g_tc[i].x && y >= g_tc[i].y && x < g_tc[i].x + g_tc[i].w && y < g_tc[i].y + g_tc[i].h) {
            return i;
        }
    }
    return -1;
}

/* A finger's keys on its control: the stick's direction, eight ways, from
 * its middle (engine/platform/platform.c, touch_dpad_keys), or the button
 * under the finger, which may slide from A onto B. */
static u32 bw2_tc_keys(int c, int x, int y)
{
    if (g_tc[c].dpad) {
        const int dx = x - (g_tc[c].x + g_tc[c].w / 2), dy = y - (g_tc[c].y + g_tc[c].h / 2);
        const int dead = g_tc[c].w / 12, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        u32 k = 0;

        if (ax > dead && ax * 1000 > ay * 577) {
            k |= dx < 0 ? BW_KEY_LEFT : BW_KEY_RIGHT;
        }
        if (ay > dead && ay * 1000 > ax * 577) {
            k |= dy < 0 ? BW_KEY_UP : BW_KEY_DOWN;
        }
        g_stick_on = 1;
        g_stick_dx = dx;
        g_stick_dy = dy;
        return k;
    }
    c = bw2_tc_at(x, y);
    return c >= 0 && !g_tc[c].dpad ? g_tc[c].keys : 0;
}

/* The fingers and the mouse while the interface runs: on the controller's
 * controls, its keys; the first other one is the interface's pointer.  In
 * the two-screen view the pointer on the lower screen is the stylus. */
static void bw2_ui_input(BwInputState *in)
{
    static int was_down;
    u32 keys = 0;
    int i, ptr = -1, px = 0, py = 0;

    g_stick_on = 0;
    for (i = 0; i <= BW2_FINGERS; i++) {
        float fx, fy;
        int down, x, y;

        if (i < BW2_FINGERS) {
            down = g_fingers[i].down;
            fx = g_fingers[i].x;
            fy = g_fingers[i].y;
        } else {
            down = (SDL_GetMouseState(&fx, &fy) & SDL_BUTTON_LMASK) != 0;
        }
        if (!down) {
            g_finger_ctl[i] = -1;
            continue;
        }
        x = (int)(fx * g_px_k);
        y = (int)(fy * g_px_k);
        if (g_finger_ctl[i] == -1) {
            int c = bw2_tc_at(x, y);

            g_finger_ctl[i] = c >= 0 ? c : -2;
        }
        if (g_finger_ctl[i] >= 0 && g_finger_ctl[i] < g_tc_n) {
            keys |= bw2_tc_keys(g_finger_ctl[i], x, y);
        } else if (ptr < 0) {
            ptr = i;
            px = x;
            py = y;
        }
    }
    g_touch_keys = keys;
    in->buttons |= keys;
    g_uim.pressed = ptr >= 0 && !was_down;
    g_uim.released = ptr < 0 && was_down;
    g_uim.down = ptr >= 0;
    g_uim.right_pressed = 0;
    g_uim.wheel = 0;
    if (ptr >= 0) {
        g_uim.x = px;
        g_uim.y = py;
        g_uim.touch = ptr < BW2_FINGERS;
    } else if (g_uim.touch && !g_uim.released) {
        /* a finger that lifted leaves no hover */
        g_uim.x = g_uim.y = -1;
    }
    was_down = ptr >= 0;
    if (ptr >= 0 && g_uiv.mode == EIDOS_VIEW_FALLBACK) {
        float lx = (float)px / g_px_k, ly = (float)py / g_px_k;

        if (lx >= g_side_low.x && lx < g_side_low.x + g_side_low.w && ly >= g_side_low.y
            && ly < g_side_low.y + g_side_low.h) {
            in->touch = 1;
            in->touch_x = (int)((lx - g_side_low.x) * 256.0f / g_side_low.w);
            in->touch_y = (int)((ly - g_side_low.y) * 192.0f / g_side_low.h);
        }
    }
    if (ptr >= 0 && g_uiv.mode == EIDOS_VIEW_WORLD && g_uiv.world_screen == 1) {
        /* the lower screen shown alone (the name entry's keys): the
         * pointer on it is the stylus */
        float lx = (float)px / g_px_k, ly = (float)py / g_px_k;

        if (lx >= g_ds_rect.x && lx < g_ds_rect.x + g_ds_rect.w && ly >= g_ds_rect.y
            && ly < g_ds_rect.y + g_ds_rect.h) {
            in->touch = 1;
            in->touch_x = (int)((lx - g_ds_rect.x) * 256.0f / g_ds_rect.w);
            in->touch_y = (int)((ly - g_ds_rect.y) * 192.0f / g_ds_rect.h);
        }
    }
}
#endif

/* Texture export and HD textures on or off (the LOG menu, the app's menu). */
static void bw2_set_export(int on)
{
    texpack_set_dump(on);
    if (texpack_dump()) {
        const char *d = getenv("EIDOS_TEXDUMP_DIR");

        if (d == NULL || bw_mkdirs_utf8(d) != 0) {
            texpack_set_dump(0);
        }
    }
    printf("--- menu: exportar texturas %s (%s)\n", texpack_dump() ? "ligado" : "desligado",
           getenv("EIDOS_TEXDUMP_DIR") != NULL ? getenv("EIDOS_TEXDUMP_DIR") : "sem pasta");
}

static void bw2_set_hd(int on)
{
    texpack_set_use(on);
    printf("--- menu: texturas HD %s (%s)\n", texpack_use() ? "ligadas" : "desligadas",
           getenv("EIDOS_TEXPACK_DIR") != NULL ? getenv("EIDOS_TEXPACK_DIR") : "sem pasta");
}

/*
 * What the app's menu shows (Android: GameMenu.java reads it as it opens):
 * w2-debug/estado.txt, "key=value" lines, written whenever it changes.
 */
static void bw2_state_write(void)
{
    char path[1200], tmp[1210];
    FILE *f;

    if (g_debug_dir[0] == '\0') {
        return;
    }
    snprintf(path, sizeof path, "%s/estado.txt", g_debug_dir);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (f == NULL) {
        return;
    }
    fprintf(f, "telas=%s\n", g_layout == BW2_LAYOUT_ONE ? "one" : g_layout == BW2_LAYOUT_SIDE ? "side" : "stack");
    fprintf(f, "gravar=%d\n", g_rec ? 1 : 0);
    fprintf(f, "exportar=%d\n", texpack_dump() ? 1 : 0);
    fprintf(f, "hd=%d\n", texpack_use() ? 1 : 0);
    fprintf(f, "hd_em_uso=%u\n", texpack_loaded() + texpack_full_loaded());
    fprintf(f, "exportadas=%u\n", texpack_dumped());
    fprintf(f, "controle=%d\n", g_pads_on > 0 ? 1 : 0);
    fprintf(f, "frame=%llu\n", (unsigned long long)eidos_frame_count(&g_loop));
    fprintf(f, "save=%s\n", bw_save_dir());
    fprintf(f, "pasta_hd=%s\n", getenv("EIDOS_TEXPACK_DIR") != NULL ? getenv("EIDOS_TEXPACK_DIR") : "");
    fprintf(f, "pasta_export=%s\n", getenv("EIDOS_TEXDUMP_DIR") != NULL ? getenv("EIDOS_TEXDUMP_DIR") : "");
    fprintf(f, "build=%s\n", BW2_STR(EIDOS_BW2_BUILD));
    fclose(f);
    (void)remove(path);
    (void)rename(tmp, path);
}

/*
 * The app's menu's choices, sent as keys (Android: GameMenu.java,
 * SDLActivity.onNativeKeyDown): F1 the log and the screen, F2 / F3 the
 * continuous recording on / off, F4 / F5 / F6 one screen / stacked / side by
 * side, F7 / F8 texture export on / off, F9 / F10 HD textures on / off, F11
 * the full controller, F12 the save to its file now and the state.
 */
static void bw2_menu_key(SDL_Scancode sc)
{
    switch (sc) {
    case SDL_SCANCODE_F1:
        bw2_debug_snapshot("menu: salvar log e tela");
        break;
    case SDL_SCANCODE_F2:
    case SDL_SCANCODE_F3:
        g_rec = sc == SDL_SCANCODE_F2;
        printf("--- menu: gravacao continua %s: frame %llu\n", g_rec ? "ligada" : "desligada",
               (unsigned long long)eidos_frame_count(&g_loop));
        break;
    case SDL_SCANCODE_F4:
    case SDL_SCANCODE_F5:
    case SDL_SCANCODE_F6:
        g_layout = sc == SDL_SCANCODE_F4 ? BW2_LAYOUT_ONE : sc == SDL_SCANCODE_F5 ? BW2_LAYOUT_STACK : BW2_LAYOUT_SIDE;
        g_panel = 0;
        printf("--- menu: telas %d\n", g_layout);
        break;
    case SDL_SCANCODE_F7:
    case SDL_SCANCODE_F8:
        bw2_set_export(sc == SDL_SCANCODE_F7);
        break;
    case SDL_SCANCODE_F9:
    case SDL_SCANCODE_F10:
        bw2_set_hd(sc == SDL_SCANCODE_F9);
        break;
    case SDL_SCANCODE_F11:
        g_pads_on = g_pads_on > 0 ? 0 : 1;
        printf("--- menu: controle completo %s\n", g_pads_on ? "ligado" : "desligado");
        break;
    case SDL_SCANCODE_F12:
        (void)bw_arm7_backup_flush();
        break;
    default:
        return;
    }
    g_menu = 0;
    bw2_state_write();
}

/* The host's buttons and stylus for the next frame. */
static void bw2_window_input(void)
{
    static const struct { SDL_Scancode sc; u32 key; } map[] = {
        { SDL_SCANCODE_UP, BW_KEY_UP }, { SDL_SCANCODE_DOWN, BW_KEY_DOWN },
        { SDL_SCANCODE_LEFT, BW_KEY_LEFT }, { SDL_SCANCODE_RIGHT, BW_KEY_RIGHT },
        { SDL_SCANCODE_Z, BW_KEY_A }, { SDL_SCANCODE_X, BW_KEY_B },
        { SDL_SCANCODE_A, BW_KEY_Y }, { SDL_SCANCODE_S, BW_KEY_X },
        { SDL_SCANCODE_Q, BW_KEY_L }, { SDL_SCANCODE_W, BW_KEY_R },
        { SDL_SCANCODE_RETURN, BW_KEY_START }, { SDL_SCANCODE_RSHIFT, BW_KEY_SELECT },
    };
    BwInputState in = { 0 };
    SDL_Event ev;
    const bool *keys;
    int on_toggle = 0, stick_seen;
    float mx, my;
    int w = 1, h = 1;
    size_t i;

    SDL_GetWindowSize(g_window, &w, &h);
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            exit(0);
        }
        if (ev.type == SDL_EVENT_WILL_ENTER_BACKGROUND || ev.type == SDL_EVENT_DID_ENTER_BACKGROUND
            || ev.type == SDL_EVENT_TERMINATING || ev.type == SDL_EVENT_LOW_MEMORY) {
            /* a phone may end the app once it is in the background, with no
             * exit: what the game saved goes to the file now */
            (void)bw_arm7_backup_flush();
        }
        if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
            bw2_menu_key(ev.key.scancode);
        }
        if (ev.type == SDL_EVENT_FINGER_DOWN || ev.type == SDL_EVENT_FINGER_MOTION) {
            bw2_finger(&ev.tfinger, w, h, 1);
        } else if (ev.type == SDL_EVENT_FINGER_UP || ev.type == SDL_EVENT_FINGER_CANCELED) {
            bw2_finger(&ev.tfinger, w, h, 0);
        }
    }
    if (w <= 0 || h <= 0) {
        bw_input_set_host(&in);
        return;
    }
    bw2_layout(w, h);
    on_toggle = 0;
    stick_seen = 0;
    keys = SDL_GetKeyboardState(NULL);
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (keys[map[i].sc]) {
            in.buttons |= map[i].key;
        }
    }
#ifdef EIDOS_BW2_UI
    if (g_ui_on) {
        int k, held_down[BW2_FINGERS + 1];

        for (k = 0; k <= BW2_FINGERS; k++) {
            float fx, fy;
            int down;

            held_down[k] = 0;
            if (k < BW2_FINGERS) {
                down = g_fingers[k].down;
                fx = g_fingers[k].x;
                fy = g_fingers[k].y;
            } else {
                down = (SDL_GetMouseState(&fx, &fy) & SDL_BUTTON_LMASK) != 0;
            }
            if (down && fx >= g_ui_menu_r.x && fx < g_ui_menu_r.x + g_ui_menu_r.w && fy >= g_ui_menu_r.y
                && fy < g_ui_menu_r.y + g_ui_menu_r.h) {
                in.buttons |= BW2_PAD_LOG;
                if (k < BW2_FINGERS) {
                    held_down[k] = 1;
                    g_fingers[k].down = 0;      /* (the interface does not see it) */
                }
            }
        }
        bw2_ui_input(&in);
        for (k = 0; k < BW2_FINGERS; k++) {
            if (held_down[k]) {
                g_fingers[k].down = 1;
            }
        }
        goto pointers_done;
    }
#endif
    /* the pointer and every finger: on the buttons, or the stylus on the
     * lower screen */
    for (i = 0; i <= BW2_FINGERS; i++) {
        float px, py;

        if (i < BW2_FINGERS) {
            if (!g_fingers[i].down) {
                continue;
            }
            px = g_fingers[i].x;
            py = g_fingers[i].y;
        } else {
            if ((SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) == 0) {
                continue;
            }
            px = mx;
            py = my;
        }
        {
            /* the one-screen controls */
            int k, hit = 0;

            for (k = 0; k < H_N; k++) {
                const SDL_FRect *r = &g_hud[k].r;

                if (g_hud[k].shown && px >= r->x && px < r->x + r->w && py >= r->y && py < r->y + r->h) {
                    in.buttons |= g_hud[k].key;
                    hit = 1;
                }
            }
            if (hit) {
                continue;
            }
            if (g_hud_on && !g_menu) {
                if (g_stick.on && g_stick.slot == (int)i) {
                    g_stick.x = px;
                    g_stick.y = py;
                    stick_seen = 1;
                    continue;
                }
                if (!g_stick.on && px >= g_stick_zone.x && px < g_stick_zone.x + g_stick_zone.w
                    && py >= g_stick_zone.y && py < g_stick_zone.y + g_stick_zone.h) {
                    g_stick.on = 1;
                    g_stick.slot = (int)i;
                    g_stick.ox = g_stick.x = px;
                    g_stick.oy = g_stick.y = py;
                    stick_seen = 1;
                    continue;
                }
            }
        }
        if (g_one && !g_side && !g_hud_on && px >= g_toggle_rect.x && px < g_toggle_rect.x + g_toggle_rect.w
            && py >= g_toggle_rect.y && py < g_toggle_rect.y + g_toggle_rect.h) {
            on_toggle = 1;
            continue;
        }
        {
            int k, on_pad = 0;

            for (k = 0; k < g_npads; k++) {
                const Bw2PadPic *p = &g_pads[k];

                if (px >= p->rect.x && px < p->rect.x + p->rect.w && py >= p->rect.y
                    && py < p->rect.y + p->rect.h) {
                    float sc = (float)(p->part == BW2_PAD_FULL ? BW2_PAD_W : BW2_PAD_SIDE_W) / p->rect.w;

                    in.buttons |= bw2_pad_hit(p->part, p->h, (px - p->rect.x) * sc, (py - p->rect.y) * sc);
                    on_pad = 1;
                }
            }
            if (on_pad) {
                continue;
            }
        }
        if (g_one) {
            /* the stylus on the lower screen's panel, when it is up */
            if (!in.touch && g_side && px >= g_side_low.x && px < g_side_low.x + g_side_low.w
                && py >= g_side_low.y && py < g_side_low.y + g_side_low.h) {
                in.touch = 1;
                in.touch_x = (int)((px - g_side_low.x) * 256.0f / g_side_low.w);
                in.touch_y = (int)((py - g_side_low.y) * 192.0f / g_side_low.h);
            }
            if (!in.touch && !g_side && (g_panel || g_menu) && px >= g_panel_rect.x && px < g_panel_rect.x + g_panel_rect.w
                && py >= g_panel_rect.y && py < g_panel_rect.y + g_panel_rect.h) {
                in.touch = 1;
                in.touch_x = (int)((px - g_panel_rect.x) * 256.0f / g_panel_rect.w);
                in.touch_y = (int)((py - g_panel_rect.y) * 192.0f / g_panel_rect.h);
            }
            continue;
        }
        if (!in.touch && px >= g_screen_rect.x && px < g_screen_rect.x + g_screen_rect.w) {
            int x = (int)((px - g_screen_rect.x) * 256.0f / g_screen_rect.w);
            int y = (int)((py - g_screen_rect.y) * 384.0f / g_screen_rect.h) - 192;

            if (y >= 0 && y < 192) {
                in.touch = 1;
                in.touch_x = x;
                in.touch_y = y;
            }
        }
    }
#ifdef EIDOS_BW2_UI
pointers_done:
#endif
    if (g_stick.on && !stick_seen) {
        g_stick.on = 0;
    }
    if (g_stick.on) {
        /* the stick: eight ways past a small dead zone; dragged further than
         * its ring, the ring follows the finger */
        float dx = g_stick.x - g_stick.ox, dy = g_stick.y - g_stick.oy;
        float len = sqrtf(dx * dx + dy * dy);

        if (len > g_stick_r) {
            g_stick.ox = g_stick.x - dx * g_stick_r / len;
            g_stick.oy = g_stick.y - dy * g_stick_r / len;
        }
        if (len > g_stick_r * 0.25f) {
            if (dx > len * 0.38f) {
                in.buttons |= BW_KEY_RIGHT;
            } else if (dx < -len * 0.38f) {
                in.buttons |= BW_KEY_LEFT;
            }
            if (dy > len * 0.38f) {
                in.buttons |= BW_KEY_DOWN;
            } else if (dy < -len * 0.38f) {
                in.buttons |= BW_KEY_UP;
            }
        }
    }
    g_lit = in.buttons;
    {
        static u32 hud_held;
        u32 hud_edge = in.buttons & ~hud_held & (BW2_HUD_PANEL | BW2_HUD_PADS);

        hud_held = in.buttons;
        if (hud_edge & BW2_HUD_PANEL) {
            g_panel = !g_panel;
        }
        if (hud_edge & BW2_HUD_PADS) {
            g_pads_on = !g_pads_on;
            g_stick.on = 0;
            printf("--- controle %s\n", g_pads_on ? "completo" : "escondido");
        }
    }
    {
        static int toggle_held;

        if (on_toggle && !toggle_held) {
            g_panel = !g_panel;
        }
        toggle_held = on_toggle;
    }
    {
        static u32 held;
        static int touched;
        u32 edge = in.buttons & ~held;

        held = in.buttons;
        {
            /* (a run with no one at the screen: the menu opened at a frame, EIDOS_BW2_MENU_AT) */
            static long menu_at = -2;

            if (menu_at == -2) {
                const char *e = getenv("EIDOS_BW2_MENU_AT");

                menu_at = e != NULL ? atol(e) : -1;
            }
            if (menu_at >= 0 && (long)bw_input_frame_number() >= menu_at) {
                menu_at = -1;
                edge |= BW2_PAD_LOG;
            }
        }
        if ((edge & BW2_PAD_LOG) && !g_menu && getenv("EIDOS_BW2_NATIVE_MENU") != NULL
            && (bw2_state_write(), SDL_SetHint("EIDOS_OPEN_MENU", "1"))) {
            /* the app's own menu (Android: GameMenu.java), over the game,
             * which reads the state just written; its choices come back as
             * keys (bw2_menu_key) */
        } else if (edge & BW2_PAD_LOG) {
            g_menu = !g_menu;
            g_menu_sel = 0;
        } else if (g_menu) {
            int choose = -1;

            if (edge & BW_KEY_UP) {
                g_menu_sel = (g_menu_sel + BW2_MENU_ITEMS - 1) % BW2_MENU_ITEMS;
            }
            if (edge & BW_KEY_DOWN) {
                g_menu_sel = (g_menu_sel + 1) % BW2_MENU_ITEMS;
            }
            if (edge & BW_KEY_A) {
                choose = g_menu_sel;
            }
            if (edge & BW_KEY_B) {
                g_menu = 0;
            }
            /* a tap on a row of the menu, which covers the lower screen */
            if (in.touch && !touched && in.touch_y >= BW2_MENU_TOP) {
                int row = (in.touch_y - BW2_MENU_TOP) / BW2_MENU_ROW;

                if (row < BW2_MENU_ITEMS) {
                    g_menu_sel = row;
                    choose = row;
                }
            }
            switch (choose) {
            case 0:
                bw2_debug_snapshot("menu: salvar log e tela");
                break;
            case 1:
                g_rec = !g_rec;
                printf("--- menu: gravacao continua %s: frame %llu\n", g_rec ? "ligada" : "desligada",
                       (unsigned long long)eidos_frame_count(&g_loop));
                break;
            case 2:
                g_layout = (g_layout + 1) % BW2_LAYOUTS;
                g_panel = 0;
                printf("--- menu: telas %d\n", g_layout);
                break;
            case 3:
                bw2_set_export(!texpack_dump());
                break;
            case 4:
                bw2_set_hd(!texpack_use());
                break;
            case 5:
                g_menu = 0;
                break;
            default:
                break;
            }
        }
        touched = in.touch;
    }
    if (!g_menu && g_menu_release && (in.buttons & ~BW2_PAD_LOG) == 0 && !in.touch) {
        g_menu_release = 0;
    }
    if (g_menu) {
        g_menu_release = 1;
    }
    if (g_menu || g_menu_release) {
        /* the game sees nothing while the menu is open, nor the press that
         * closed it until it is let go */
        in.buttons = 0;
        in.touch = 0;
    }
    in.buttons &= ~(BW2_PAD_LOG | BW2_HUD_PANEL | BW2_HUD_PADS);
    bw_input_set_host(&in);
}

/* The pad's backing colour (pad.c's BACK) made clear: over the world the
 * buttons stand alone. */
/* Over the world the buttons' dark backing goes, and the rest is a little
 * see-through. */
static void bw2_pad_clear_back(u8 *px, int n)
{
    int i;

    for (i = 0; i < n; i++, px += 4) {
        if (px[0] == 0x0B && px[1] == 0x0D && px[2] == 0x11) {
            px[3] = 0;
        } else {
            px[3] = (u8)(px[3] * 200u / 255u);
        }
    }
}

/* The magenta of the 3D layer stand-in, after the 2D side's 6-bit stage. */
static int bw2_is_sentinel(const u8 *p)
{
    return p[0] >= 248 && p[1] <= 6 && p[2] >= 248;
}

/* The main engine's brightness over its 3D: MASTER_BRIGHT, or the 2D
 * brightness effect (BLDCNT brighten or darken, BLDY) on the 3D layer.
 * 0 when none; else *c the colour (255 white, 0 black) and *a its weight. */
static int bw2_bright_3d(u8 *c, u8 *a)
{
    u16 bright = bw_io_read16(0x0400006Cu);
    u32 mode = (bright >> 14) & 3u, k = bright & 0x1Fu;

    if (mode != 1u && mode != 2u) {
        u32 bld = bw_io_read16(0x04000050u), fx = (bld >> 6) & 3u;

        mode = 0u;
        if ((fx == 2u || fx == 3u) && (bld & 1u) != 0u) {
            mode = fx == 2u ? 1u : 2u;
            k = bw_io_read16(0x04000054u) & 0x1Fu;
        }
    }
    k = k > 16u ? 16u : k;
    if (mode == 0u || k == 0u) {
        return 0;
    }
    *c = mode == 1u ? 255 : 0;
    *a = (u8)(k * 255u / 16u);
    return 1;
}

/* The brightness over the part of `world` that `ds` does not cover (the
 * 2D's own pixels already have it). */
static void bw2_bright_around(const SDL_FRect *world, const SDL_FRect *ds)
{
    u8 c, a;

    if (!bw2_bright_3d(&c, &a)) {
        return;
    }
    if (ds == NULL) {
        bw2_fill(c, c, c, a, world);
        return;
    }
    {
        SDL_FRect l = { world->x, world->y, ds->x - world->x, world->h };
        SDL_FRect r = { ds->x + ds->w, world->y, world->x + world->w - (ds->x + ds->w), world->h };
        SDL_FRect t = { ds->x, world->y, ds->w, ds->y - world->y };
        SDL_FRect b = { ds->x, ds->y + ds->h, ds->w, world->y + world->h - (ds->y + ds->h) };

        if (l.w > 0.5f) {
            bw2_fill(c, c, c, a, &l);
        }
        if (r.w > 0.5f) {
            bw2_fill(c, c, c, a, &r);
        }
        if (t.h > 0.5f) {
            bw2_fill(c, c, c, a, &t);
        }
        if (b.h > 0.5f) {
            bw2_fill(c, c, c, a, &b);
        }
    }
}

/*
 * The main engine's screen with the GPU's 3D (docs/gpu-3d.md, as Black's
 * eidos draws it).  The screen was composed over an opaque white 3D layer
 * (`main`) and, in the same pass, over an opaque black one (g_zero).  Where
 * the two agree no 3D shows; where they differ the difference is how much
 * of the 3D shows through (a 2D pixel blended over it, a fade): the screen
 * is then  zero + k * 3D  with k = (main - zero) / white.  So the window
 * shows the GPU's 3D, drawn at the size it is shown over `r3`, and over it
 * the 2D in `r2` as a picture whose alpha is 1 - k and whose colour is
 * zero / (1 - k).  When the 3D's clear colour is see-through, the screen
 * with its 3D layer off goes under it.
 */
static void bw2_screen_gpu3d(const G3dSnapshot *snap, const u8 *main, int zero_ok, int behind_ok,
                             const SDL_FRect *r3, const SDL_FRect *r2)
{
    int x, y, w, h, i;

    if (behind_ok) {
        bw2_img_set(&g_img_behind, g_behind, 256, 192, 0);
        bw2_img_draw(&g_img_behind, r2);
    }
    bw2_px_rect(r3, &x, &y, &w, &h);
    if (w > 0 && h > 0 && eidos_gl_render3d(g_gl, snap, w, h) == 0) {
        g_gl3d = eidos_gl_view_keep3d(g_gl, g_gl3d, w, h);
        if (g_gl3d != 0) {
            eidos_gl_view_draw(g_gl, g_gl3d, 0, x, y, w, h, 1, NULL);
        }
    }
    bw2_bright_around(r3, r2);
    for (i = 0; i < 256 * 192; i++) {
        const u8 *p = main + i * 4, *z = g_zero + i * 4;
        u8 *o = g_over + i * 4;

        if (zero_ok) {
            int d = (p[0] - z[0]) + (p[1] - z[1]) + (p[2] - z[2]);
            int a = 765 - (d < 0 ? 0 : d > 765 ? 765 : d);

            o[3] = (u8)(a * 255 / 765);
            if (o[3] == 0) {
                o[0] = o[1] = o[2] = 0;
            } else {
                int k;

                for (k = 0; k < 3; k++) {
                    int v = z[k] * 255 / o[3];

                    o[k] = (u8)(v > 255 ? 255 : v);
                }
            }
        } else {
            /* no compose over black: the white stand-in alone shows the 3D */
            memcpy(o, p, 3);
            o[3] = p[0] == 255 && p[1] == 255 && p[2] == 255 ? 0 : 255;
        }
    }
#ifdef EIDOS_BW2_UI
    /* the interface draws the game's 2D itself (its text boxes, its
     * menus): the world shows the 3D alone, as the eidos presenter does */
    if (g_ui_on && g_uiv.mode == EIDOS_VIEW_WORLD && g_uiv.hide_2d) {
        return;
    }
#endif
    bw2_img_set(&g_img2d, g_over, 256, 192, 0);
    bw2_img_draw(&g_img2d, r2);
}

/*
 * The world of the one-screen layout, the 3D the CPU's (SDL's renderer, or
 * a frame the GPU path cannot draw).  The main engine's screen is composed
 * a second time at DS size, over a 3D layer of one colour.  Where that shows
 * the colour, nothing of the 2D covers the 3D, and the window shows the
 * widened 3D there; elsewhere it shows the upper screen as composed (a 2D
 * pixel blended over the 3D keeps its blend).  The 3D is drawn over the
 * whole world rectangle with the master brightness over it, then the 2D in
 * the DS's rectangle at its middle.
 */
static void bw2_world_cpu3d(const u8 *f, u32 n)
{
    int i;

    if (g_sentinel[3] == 0) {
        for (i = 0; i < 256 * 192; i++) {
            g_sentinel[i * 4 + 0] = 252;
            g_sentinel[i * 4 + 1] = 0;
            g_sentinel[i * 4 + 2] = 252;
            g_sentinel[i * 4 + 3] = 255;
        }
    }
    if (g2d_hw_main_graphics_dsmem(g_sentinel, g_sent) != 0) {
        bw2_img_draw(&g_img_top, &g_ds_rect);
        return;
    }
    for (i = 0; i < 256 * 192; i++) {
        memcpy(g_over + i * 4, g_screens + i * 4, 3);   /* the upper screen as composed */
        g_over[i * 4 + 3] = bw2_is_sentinel(g_sent + i * 4) ? 0 : 255;
    }
    /* nearest, as the 2D: the DS's pixels sharp, not smeared; opaque */
    {
        static u8 *opaque;
        static size_t size;
        size_t need = (size_t)256 * n * 192 * n * 4;

        if (need > size) {
            free(opaque);
            opaque = (u8 *)malloc(need);
            size = opaque != NULL ? need : 0;
        }
        if (opaque != NULL) {
            size_t k;

            memcpy(opaque, f, need);
            for (k = 3; k < need; k += 4) {
                opaque[k] = 255;
            }
            bw2_img_set(&g_img3d, opaque, 256 * (int)n, 192 * (int)n, 0);
            bw2_img_draw(&g_img3d, &g_world_rect);
        }
    }
    bw2_bright_around(&g_world_rect, NULL);
    /* the 2D, already through the master brightness */
    bw2_img_set(&g_img2d, g_over, 256, 192, 0);
    bw2_img_draw(&g_img2d, &g_ds_rect);
}

/* The lower screen's panel (when it is up) and the button that brings it. */
static void bw2_present_panel(void)
{
    static u8 icon[32 * 32 * 4];
    static int drawn = -1;

    if (g_side) {
        return;
    }
    if (g_panel && !g_menu) {
        SDL_FRect frame = { g_panel_rect.x - 3.0f, g_panel_rect.y - 3.0f, g_panel_rect.w + 6.0f,
                            g_panel_rect.h + 6.0f };

        bw2_fill(0xF4, 0xF5, 0xF8, 255, &frame);
        bw2_img_draw(&g_img_low, &g_panel_rect);
    }
    if (drawn != g_panel) {
        int x, y;

        /* a round dark button with the two screens on it, the lower one
         * lit while its panel is up */
        for (y = 0; y < 32; y++) {
            for (x = 0; x < 32; x++) {
                u8 *p = icon + (y * 32 + x) * 4;
                float dx = (float)x - 15.5f, dy = (float)y - 15.5f, r = dx * dx + dy * dy;
                int screen1 = x >= 9 && x <= 22 && y >= 6 && y <= 14;
                int screen2 = x >= 9 && x <= 22 && y >= 17 && y <= 25;

                p[0] = p[1] = p[2] = 0x1A;
                p[3] = r <= 15.5f * 15.5f ? 210 : 0;
                if (screen1 || screen2) {
                    int lit = screen2 && g_panel;

                    p[0] = lit ? 0x4F : 0xF4;
                    p[1] = lit ? 0xC3 : 0xF5;
                    p[2] = lit ? 0xF7 : 0xF8;
                    p[3] = 255;
                }
            }
        }
        bw2_img_set(&g_img_toggle, icon, 32, 32, 1);
        drawn = g_panel;
    }
    if (!g_hud_on) {
        bw2_img_draw(&g_img_toggle, &g_toggle_rect);
    }
}

/* A control's picture at the size it shows (twice that, smoothed). */
static void bw2_hud_pic(Bw2Img *im, const SDL_FRect *r, const char *label, int shape, int on, int *drawn_on,
                        int *drawn_w, int *drawn_h)
{
    static u8 *buf;
    static size_t size;
    int w = (int)(r->w * g_px_k * 2.0f), h = (int)(r->h * g_px_k * 2.0f);
    size_t need;

    w = w < 8 ? 8 : w > 1024 ? 1024 : w;
    h = h < 8 ? 8 : h > 1024 ? 1024 : h;
    if (*drawn_on == on && *drawn_w == w && *drawn_h == h) {
        return;
    }
    need = (size_t)w * (size_t)h * 4u;
    if (need > size) {
        free(buf);
        buf = (u8 *)malloc(need);
        size = buf != NULL ? need : 0;
    }
    if (buf == NULL) {
        return;
    }
    bw2_hud_draw(buf, w, h, label, shape, on);
    bw2_img_set(im, buf, w, h, 1);
    *drawn_on = on;
    *drawn_w = w;
    *drawn_h = h;
}

/* The one-screen controls: the bar, A and B, and the stick while a finger
 * holds it. */
static void bw2_present_hud(void)
{
    int k;

    for (k = 0; k < H_N; k++) {
        Bw2Hud *c = &g_hud[k];
        int on = (g_lit & c->key) != 0 || (c->key == BW2_HUD_PANEL && g_panel);

        if (!c->shown) {
            continue;
        }
        if (c->drawn_w == 0) {
            c->drawn_on = -1;
        }
        bw2_hud_pic(&c->img, &c->r, c->label, c->shape, on, &c->drawn_on, &c->drawn_w, &c->drawn_h);
        bw2_img_draw(&c->img, &c->r);
    }
    if (g_stick.on) {
        static int ring_on = -1, ring_w, ring_h, knob_on = -1, knob_w, knob_h;
        float kr = g_stick_r * 0.45f;
        SDL_FRect ring = { g_stick.ox - g_stick_r, g_stick.oy - g_stick_r, g_stick_r * 2.0f, g_stick_r * 2.0f };
        SDL_FRect knob = { g_stick.x - kr, g_stick.y - kr, kr * 2.0f, kr * 2.0f };

        bw2_hud_pic(&g_img_ring, &ring, NULL, BW2_HUD_RING, 0, &ring_on, &ring_w, &ring_h);
        bw2_hud_pic(&g_img_knob, &knob, NULL, BW2_HUD_KNOB, 0, &knob_on, &knob_w, &knob_h);
        bw2_img_draw(&g_img_ring, &ring);
        bw2_img_draw(&g_img_knob, &knob);
    }
}

/* The buttons and the LOG menu over the screens. */
static void bw2_present_over(void)
{
    int k;

    for (k = 0; k < g_npads; k++) {
        Bw2PadPic *p = &g_pads[k];
        int pw = (p->part == BW2_PAD_FULL ? BW2_PAD_W : BW2_PAD_SIDE_W) * BW2_PAD_K;

        if (g_lit != p->drawn || p->h != p->drawn_h || g_status_gen != p->drawn_gen || g_one != p->drawn_one) {
            bw2_pad_draw(p->part, p->px, p->h, g_lit, g_status_left, g_status_right);
            if (g_one) {
                bw2_pad_clear_back(p->px, pw * p->h * BW2_PAD_K);
            }
            /* drawn at BW2_PAD_K times its size: smooth when scaled */
            bw2_img_set(&p->img, p->px, pw, p->h * BW2_PAD_K, 1);
            p->drawn_one = g_one;
            p->drawn = g_lit;
            p->drawn_h = p->h;
            p->drawn_gen = g_status_gen;
        }
        bw2_img_draw(&p->img, &p->rect);
    }
    if (g_one
#ifdef EIDOS_BW2_UI
        && !g_ui_on
#endif
    ) {
        bw2_present_panel();
        bw2_present_hud();
    }
    if (g_menu) {
        static const char *const title = "MENU DE DEPURACAO";
        const char *items[BW2_MENU_ITEMS] = {
            "SALVAR LOG E TELA", NULL, NULL, NULL, NULL, "FECHAR",
        };
        static char dump_line[32], pack_line[32];
        int state = g_menu_sel | (g_rec << 4) | (g_layout << 5) | (texpack_dump() << 8) | (texpack_use() << 9)
                    | (int)((texpack_dumped() + (texpack_loaded() + texpack_full_loaded()) * 7919u) << 10);
        SDL_FRect lower = { g_screen_rect.x, g_screen_rect.y + g_screen_rect.h / 2.0f,
                            g_screen_rect.w, g_screen_rect.h / 2.0f };

        if (g_one) {
            lower = g_side ? g_side_low : g_panel_rect;
        }
        items[1] = g_rec ? "GRAVAR: LIGADO" : "GRAVAR: DESLIGADO";
        items[2] = g_layout == BW2_LAYOUT_ONE ? "TELAS: UNICA"
                 : g_layout == BW2_LAYOUT_SIDE ? "TELAS: LADO A LADO" : "TELAS: EMPILHADAS";
        if (texpack_dump()) {
            snprintf(dump_line, sizeof dump_line, "EXPORTAR: SIM %u", texpack_dumped());
        } else {
            snprintf(dump_line, sizeof dump_line, "EXPORTAR: NAO");
        }
        if (texpack_use()) {
            snprintf(pack_line, sizeof pack_line, "TEXTURAS HD: %u", texpack_loaded() + texpack_full_loaded());
        } else {
            snprintf(pack_line, sizeof pack_line, "TEXTURAS HD: NAO");
        }
        items[3] = dump_line;
        items[4] = pack_line;
        if (state != g_menu_drawn) {
            bw2_menu_draw(g_menu_px, 256, 192, title, items, BW2_MENU_ITEMS, g_menu_sel);
            bw2_img_set(&g_menu_img, g_menu_px, 256, 192, 0);
            g_menu_drawn = state;
        }
        bw2_img_draw(&g_menu_img, &lower);
    }
}

/* The DS's own rate, 59.8261 frames a second, steady (EIDOS_BW2_FAST=1:
 * as fast as it goes, for a long run with no one at the keys).  On a 60 Hz
 * screen with VSync the swap already waited for the screen: nothing more.
 * On a 90, 120 or 144 Hz screen VSync alone would run the game at the
 * screen's rate (twice too fast at 120): the frames are held to the DS's
 * rate on the performance counter, and VSync shows each one whole.  A
 * frame that came late starts the count again rather than rushing the
 * next ones to catch up. */
static void bw2_pace(void)
{
    static int fast = -1, vsync60;
    static u64 freq, period, next;
    u64 now;

    if (fast < 0) {
        const SDL_DisplayMode *m = g_window != NULL ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(g_window)) : NULL;
        const float hz = m != NULL ? m->refresh_rate : 0.0f;

        fast = getenv("EIDOS_BW2_FAST") != NULL;
        freq = SDL_GetPerformanceFrequency();
        period = freq * 10000u / 598261u;
        vsync60 = g_gl != NULL && hz >= 58.5f && hz <= 61.5f;
        printf("ritmo: tela %.1f Hz, jogo a 59.8 quadros/s (%s)\n", (double)hz,
               fast ? "sem limite" : vsync60 ? "pelo VSync" : "pelo relogio");
    }
    if (fast || vsync60) {
        return;
    }
    now = SDL_GetPerformanceCounter();
    if (next == 0u || now > next + 3u * period) {
        next = now;
    }
    next += period;
    if (next > now) {
        const u64 ms = (next - now) * 1000u / freq;

        if (ms > 0u) {
            SDL_Delay((u32)ms);
        }
    }
}

#ifdef EIDOS_BW2_UI
/* A screen at the window's height, its edge columns carried out to the
 * sides (the title's flames go on), no black bars. */
static void bw2_draw_edge_fill(const u8 *src)
{
    static Bw2Img wide_img;
    static u8 *wide_px;
    int ww = (int)(192.0f * g_world_rect.w / g_world_rect.h + 0.5f), pad, x, y;

    ww = ww < 256 ? 256 : ww > 640 ? 640 : ww;
    pad = (ww - 256) / 2;
    if (wide_px == NULL) {
        wide_px = (u8 *)malloc((size_t)640 * 192 * 4);
    }
    if (wide_px == NULL) {
        return;
    }
    for (y = 0; y < 192; y++) {
        u8 *row = wide_px + (size_t)y * (size_t)ww * 4;
        const u8 *sr = src + (size_t)y * 256 * 4;

        for (x = 0; x < ww; x++) {
            int sx = x - pad;

            sx = sx < 0 ? 0 : sx > 255 ? 255 : sx;
            memcpy(row + (size_t)x * 4, sr + (size_t)sx * 4, 4);
        }
    }
    bw2_img_set(&wide_img, wide_px, ww, 192, 1);
    bw2_img_draw(&wide_img, &g_world_rect);
}
#endif

/* The two screens composed from the DS's registers and memory, shown. */
static void bw2_window_present(void)
{
    const u8 *f = g3d_hw_frame();
    u32 n = g3d_hw_frame_scale();
    const u8 *f2d = f;
    const G3dSnapshot *snap = NULL;
    u32 dispcnt = bw_io_read32(0x04000000u);
    int main_top = (bw_io_read16(0x04000304u) & 0x8000u) != 0;
    int title_hd = 0;
    int layer3d, gpu3d = 0, zero_ok = 0, behind_ok = 0, wide, held = 0;
    u32 sn[2] = { 1u, 1u };
    SDL_FRect rt, rb;

#ifdef EIDOS_BW2_UI
    /* Black 2's title shows the capture of its 3D (a trail, VRAM D): in the
     * one-screen layout its graphics are composed instead, the 3D drawn by
     * the GPU at the window's size (the interface's title, edge_fill) */
    title_hd = g_ui_on && g_uiv.edge_fill && g_gl != NULL && eidos_gl_has3d(g_gl);
#endif
    g2d_hw_force_main_graphics(title_hd);
    layer3d = (dispcnt & 0x108u) == 0x108u && (((dispcnt >> 16) & 3u) == 1u || title_hd);
    /* the 2D side and the capture take the 3D at DS size */
    if (f != NULL && n > 1u) {
        g2d_hw_box_downsample(f, n, g_f1);
        f2d = g_f1;
    }
    if (g_gl != NULL && eidos_gl_has3d(g_gl)) {
        snap = g3d_hw_snapshot();
        if (snap != NULL && snap->unsupported == 0u) {
            if ((bw_io_read32(0x04000064u) & 0x80000000u) != 0u) {
                /* the display capture reads the 3D layer: the real frame at
                 * DS size, drawn by the GPU (the title: for the capture, the
                 * screen's 3D drawn again at the window's size) */
                if (eidos_gl_read3d_1x(g_gl, snap, g_f1, 0) >= 0) {
                    f2d = g_f1;
                }
                gpu3d = title_hd && layer3d;
            } else if (layer3d) {
                gpu3d = 1;
            }
        }
        /* the next frame: the CPU draws its 3D only when the GPU cannot */
        g3d_hw_skip_raster(snap != NULL && snap->unsupported == 0u);
        g3d_hw_set_scale(1u);
    }
    if (gpu3d) {
        if (g_white[3] == 0) {
            memset(g_white, 255, sizeof g_white);
        }
        f2d = g_white;
        g2d_hw_main_zero_request(g_zero);
    }
    (void)g2d_hw_render_dsmem_adaptive_ex(1u, f2d, g_screens, g_screens + 256 * 192 * 4, g_unsupported, sn,
                                          gpu3d && ((snap->clear_color >> 16) & 0x1Fu) == 0u ? g_behind : NULL,
                                          &behind_ok);
    if (gpu3d) {
        zero_ok = g2d_hw_main_zero_done();
        g2d_hw_main_zero_request(NULL);
    }
    bw2_img_set(&g_img_top, g_screens, 256, 192, 0);
    bw2_img_set(&g_img_low, g_screens + 256 * 192 * 4, 256, 192, 0);
    bw2_draw_begin();
#ifdef EIDOS_BW2_UI
    g_ui_on = g_one && g_layout == BW2_LAYOUT_ONE && getenv("EIDOS_BW2_NOUI") == NULL;
    eidos_ui_set_enabled(g_ui_on);
    if (g_ui_on) {
        EidosUiFrame in;

        memset(&in, 0, sizeof in);
        in.win_w = g_px_w;
        in.win_h = g_px_h;
        in.mouse = g_uim;
        in.buttons = g_lit & BW_KEY_GAME;
        in.frame = bw_input_frame_number();
        in.screen_rgba[0] = g_screens;
        in.screen_rgba[1] = g_screens + 256 * 192 * 4;
        in.touch_keys = g_touch_keys;
        in.touch_stick = g_stick_on;
        in.touch_stick_dx = g_stick_dx;
        in.touch_stick_dy = g_stick_dy;
        {
            /* the OBJ layers a recipe asked for last frame (the X menu's
             * icons are cut from them), as engine/boot/render.c gives them */
            static u8 *objs[2];
            int want = eidos_ui_objs_wanted(), i;

            for (i = 0; i < 2; i++) {
                if ((want & (1 << i)) == 0) {
                    continue;
                }
                if (objs[i] == NULL) {
                    objs[i] = (u8 *)calloc(1, (size_t)256 * 192 * 4);
                }
                if (objs[i] != NULL && g2d_hw_objs_dsmem(i, objs[i]) == 0) {
                    in.objs_rgba[i] = objs[i];
                }
            }
        }
        bw2_ui_poslog(in.frame);
        bw2_backdrop_frame();
        eidos_ui_frame(&in, &g_uiv, &g_uic);
        g_tc_n = eidos_ui_touch_controls(g_tc, BW2_TC_MAX);
    }
#endif

    /* where the two screens go */
    rt = (SDL_FRect){ g_screen_rect.x, g_screen_rect.y, g_screen_rect.w, g_screen_rect.h / 2.0f };
    rb = (SDL_FRect){ g_screen_rect.x, g_screen_rect.y + g_screen_rect.h / 2.0f, g_screen_rect.w,
                      g_screen_rect.h / 2.0f };
    wide = g_one && g_layout == BW2_LAYOUT_ONE && f != NULL && main_top && layer3d;
#ifdef EIDOS_BW2_UI
    if (g_ui_on) {
        /* the interface's view: the world (the 3D's screen, widened) or the
         * two screens side by side */
        wide = g_uiv.mode == EIDOS_VIEW_WORLD && f != NULL && layer3d
            && (g_uiv.follow_3d || (g_uiv.world_screen == 0) == main_top);
        /* an app over the kept field (the summary draws its Pokemon with
         * the 3D engine): neither its screens nor its 3D show, and the kept
         * picture of the field is not replaced */
        held = g_uiv.mode == EIDOS_VIEW_WORLD && g_uiv.hold_world && g_uiv.hide_2d
            && g_gl != NULL && g_gl3d != 0;
        if (held) {
            wide = 0;
        }
    }
#endif
    g_side = g_one && !wide;
    if (g_one) {
        static int panel_env = -1;

        if (panel_env < 0) {
            panel_env = getenv("EIDOS_BW2_PANEL") != NULL;
            g_panel = panel_env;
        }
        rt = g_side_top;
        rb = g_side_low;
    }
    /* the next frame's 3D: wider by the window's shape in the one-screen
     * world, the DS's own view otherwise */
    {
        int ds_frame = 0;

#ifdef EIDOS_BW2_UI
        /* a scene drawn for the DS's own frame (a room): not widened, the
         * DS's rectangle in the middle, black at the sides */
        ds_frame = g_ui_on && g_uiv.ds_only;
#endif
        g_world_ds = wide && ds_frame;
        g3d_hw_set_view_scale(wide && !ds_frame ? (s32)(4096u * 256u / (u32)g_wide_px) : 4096, 4096);
    }
    if (g_gl == NULL || !eidos_gl_has3d(g_gl)) {
        static u32 scale3d;

        if (scale3d == 0u) {
            /* EIDOS_BW2_3D_SCALE: the CPU's 3D finer in the world */
            const char *e = getenv("EIDOS_BW2_3D_SCALE");

            scale3d = e != NULL ? (u32)atoi(e) : 1u;
            scale3d = scale3d < 1u ? 1u : scale3d > 4u ? 4u : scale3d;
        }
        g3d_hw_set_scale(wide ? scale3d : 1u);
    }
    if (held) {
        /* (drawn below, with the interface) */
    } else if (wide) {
        if (gpu3d && g_world_ds) {
            SDL_FRect all = { 0.0f, 0.0f, (float)g_px_w / g_px_k, (float)g_px_h / g_px_k };

            bw2_fill(0, 0, 0, 255, &all);
#ifdef EIDOS_BW2_UI
            if (title_hd && g_world_rect.h > 0.0f) {
                /* the sides: the edge columns of the screen with its 3D
                 * as the DS draws it (read back for the capture), the
                 * middle in full */
                static u8 side[256 * 192 * 4];
                u32 i;

                for (i = 0; i < 256u * 192u; i++) {
                    const u8 *p3 = g_f1 + (size_t)i * 4u;

                    memcpy(side + (size_t)i * 4u, p3[3] != 0u ? p3 : g_screens + (size_t)i * 4u, 4);
                    side[i * 4u + 3u] = 255u;
                }
                bw2_draw_edge_fill(side);
            }
#endif
            bw2_screen_gpu3d(snap, g_screens, zero_ok, behind_ok, &g_ds_rect, &g_ds_rect);
        } else if (gpu3d) {
            bw2_screen_gpu3d(snap, g_screens, zero_ok, behind_ok, &g_world_rect, &g_ds_rect);
        } else {
            bw2_world_cpu3d(f, n);
        }
    } else {
        /* the main engine's screen with the GPU's 3D, the other as composed */
        int main_i = main_top ? 0 : 1;

        if (gpu3d) {
            bw2_screen_gpu3d(snap, g_screens + (size_t)main_i * 256 * 192 * 4, zero_ok, behind_ok,
                             main_i == 0 ? &rt : &rb, main_i == 0 ? &rt : &rb);
            bw2_img_draw(main_i == 0 ? &g_img_low : &g_img_top, main_i == 0 ? &rb : &rt);
        } else {
            bw2_img_draw(&g_img_top, &rt);
            bw2_img_draw(&g_img_low, &rb);
        }
    }
#ifdef EIDOS_BW2_UI
    if (g_ui_on && g_uiv.mode == EIDOS_VIEW_WORLD && !wide) {
        /* a world screen with no 3D to widen: the screen alone, the DS's
         * shape, in the middle */
        SDL_FRect all = { 0.0f, 0.0f, (float)g_px_w / g_px_k, (float)g_px_h / g_px_k };

        bw2_fill(0, 0, 0, 255, &all);
        if (g_uiv.hold_world && g_gl != NULL && g_gl3d != 0) {
            /* an app that replaced the field (the Bag, the party): the
             * last picture of the field's 3D, kept by the GPU path, stands
             * behind it, darkened when the view asks for the blur */
            int x, y, w, h;

            bw2_px_rect(&g_world_rect, &x, &y, &w, &h);
            eidos_gl_view_draw(g_gl, g_gl3d, 0, x, y, w, h, 1, NULL);
            if (g_uiv.blur) {
                bw2_fill(8, 6, 14, 150, &all);
            }
        } else if (g_uiv.edge_fill && g_world_rect.h > 0.0f) {
            bw2_draw_edge_fill(g_uiv.world_screen == 0 ? g_screens : g_screens + 256 * 192 * 4);
        } else {
            bw2_img_draw(g_uiv.world_screen == 0 ? &g_img_top : &g_img_low, &g_ds_rect);
        }
    }
    if (g_ui_on && g_uic != NULL && g_uic->rgba != NULL) {
        SDL_FRect all = { 0.0f, 0.0f, (float)g_px_w / g_px_k, (float)g_px_h / g_px_k };

        if (g_uic->generation != g_uic_gen) {
            bw2_img_set(&g_img_ui, g_uic->rgba, g_uic->w, g_uic->h, 0);
            g_uic_gen = g_uic->generation;
        }
        bw2_img_draw(&g_img_ui, &all);
    }
    if (g_ui_on) {
        int npads = g_npads, toggle = g_hud_on;

        /* the interface has its own controller: the runner's buttons stay
         * hidden, the LOG menu still opens over it */
        g_npads = 0;
        g_hud_on = 0;
        if (!g_menu) {
            if (g_ui_menu_w == 0) {
                g_ui_menu_on = -1;
            }
            bw2_hud_pic(&g_ui_menu_img, &g_ui_menu_r, "=", BW2_HUD_DISC, (g_lit & BW2_PAD_LOG) != 0, &g_ui_menu_on,
                        &g_ui_menu_w, &g_ui_menu_h);
            bw2_img_draw(&g_ui_menu_img, &g_ui_menu_r);
        }
        bw2_present_over();
        g_npads = npads;
        g_hud_on = toggle;
    } else
#endif
    bw2_present_over();
    bw2_draw_end();
    bw2_pace();
}
/* The display registers, read through the register file (sdk/dsmem.h),
 * not the DS address: a 64-bit host has no identity map. */
static void bw2_log_regs(FILE *out)
{
    fprintf(out, "regs: dispcnt %08x/%08x bright %04x/%04x powcnt %04x vramcnt %08x\n",
            (unsigned)bw_io_read32(0x04000000u), (unsigned)bw_io_read32(0x04001000u),
            (unsigned)bw_io_read16(0x0400006Cu), (unsigned)bw_io_read16(0x0400106Cu),
            (unsigned)bw_io_read16(0x04000304u), (unsigned)bw_io_read32(0x04000240u));
    fprintf(out, "regs: bgcnt %04x %04x %04x %04x bldcnt %04x bldalpha %04x bldy %04x unsupported %08x/%08x\n",
            (unsigned)bw_io_read16(0x04000008u), (unsigned)bw_io_read16(0x0400000Au),
            (unsigned)bw_io_read16(0x0400000Cu), (unsigned)bw_io_read16(0x0400000Eu),
            (unsigned)bw_io_read16(0x04000050u), (unsigned)bw_io_read16(0x04000052u),
            (unsigned)bw_io_read16(0x04000054u),
            (unsigned)g_unsupported[0], (unsigned)g_unsupported[1]);
    {
        const BwArm7TpState *tp = bw_arm7_tp_state();
        BwInputState in;

        bw_input_current(&in);
        fprintf(out, "tp: auto %d freq %u words %u requests %u samples %u dropped %u"
                " toque %d (%d,%d)\n", tp->auto_on, (unsigned)tp->frequence,
                (unsigned)tp->words, (unsigned)tp->requests, (unsigned)tp->samples,
                (unsigned)tp->dropped, in.touch, in.touch_x, in.touch_y);
        {
            const u8 *c = (const u8 *)bw_ds_ptr(0x02FFFCD8u);
            BwArm7TpCalibration k;

            bw_arm7_tp_calibration(&k);
            fprintf(out, "tp: calibracao RAM %u,%u->%u,%u %u,%u->%u,%u; painel %d,%d->%d,%d\n",
                    (unsigned)(c[0] | c[1] << 8), (unsigned)(c[2] | c[3] << 8), c[4], c[5],
                    (unsigned)(c[6] | c[7] << 8), (unsigned)(c[8] | c[9] << 8), c[10], c[11],
                    (int)k.raw_x1, (int)k.raw_y1, (int)k.dx1, (int)k.dy1);
        }
    }
}

/* ------------------------------------------------------------------ */
/* The debug log of a phone run                                         */
/* ------------------------------------------------------------------ */

/*
 * <EIDOS_USER_DIR>/w2-debug: Documents/eidos/w2-debug when the app has the
 * access to all files it asks for (host/main.c, public_user_dir), so a
 * file manager reaches it; else the app's own folder.  log.txt takes the
 * program's output and errors (a panic says where the game stopped), the
 * last run's kept as log.last.txt; every 5 seconds a line of the frame,
 * the speed and the display; the LOG button adds the state and a
 * screenshot (shot-NNN.bmp).
 */
static void bw2_debug_open(void)
{
    const char *base = getenv("EIDOS_USER_DIR");
    char path[1200], last[1200];

    if (base == NULL || base[0] == '\0') {
        base = getenv("EIDOS_HOME");
    }
    if (base == NULL || base[0] == '\0') {
        return;
    }
    snprintf(g_debug_dir, sizeof g_debug_dir, "%s/w2-debug", base);
    if (bw_mkdirs_utf8(g_debug_dir) != 0) {
        g_debug_dir[0] = '\0';
        return;
    }
    snprintf(path, sizeof path, "%s/log.txt", g_debug_dir);
    snprintf(last, sizeof last, "%s/log.last.txt", g_debug_dir);
    (void)remove(last);
    (void)rename(path, last);
    if (freopen(path, "w", stdout) == NULL) {
        g_debug_dir[0] = '\0';
        return;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    if (freopen(path, "a", stderr) != NULL) {
        setvbuf(stderr, NULL, _IONBF, 0);
    }
    printf("eidos " BW2_TITLE " (" EIDOS_BW2_GAMECODE ", build " BW2_STR(EIDOS_BW2_BUILD)
           "): log de depuracao em %s\n", g_debug_dir);
    printf("%s\n", g_gfx_line);
}

static void bw2_debug_snapshot(const char *why)
{
    static int n;
    printf("--- %s: frame %llu\n", why, (unsigned long long)eidos_frame_count(&g_loop));
    bw2_log_regs(stdout);
    if (g_debug_dir[0] == '\0') {
        return;
    }
    /* the window as the player sees it, at the end of the next frame
     * drawn (bw2_draw_debug_shot) */
    snprintf(g_shot_path, sizeof g_shot_path, "%s/shot-%03d.bmp", g_debug_dir, ++n);
}

/* Once a second: the frame count and the speed under the buttons; every 5
 * seconds a line of the log. */
static void bw2_debug_frame(void)
{
    static u64 last_ms, last_frame;
    static int seconds;
    u64 now = SDL_GetTicks(), frame = eidos_frame_count(&g_loop);

    if (last_ms == 0) {
        last_ms = now;
        last_frame = frame;
        return;
    }
    if (now - last_ms < 1000) {
        return;
    }
    {
        unsigned fps = (unsigned)((frame - last_frame) * 1000u / (now - last_ms));

        snprintf(g_status_left, sizeof g_status_left, "F%llu B%d", (unsigned long long)frame, EIDOS_BW2_BUILD);
        snprintf(g_status_right, sizeof g_status_right, "%uFPS", fps);
        g_status_gen++;
        if (++seconds % 5 == 0) {
            printf("frame %llu  %u fps  teclas %04x  dispcnt %08x/%08x\n", (unsigned long long)frame,
                   fps, (unsigned)g_lit, (unsigned)bw_io_read32(0x04000000u),
                   (unsigned)bw_io_read32(0x04001000u));
        }
        /* the menu's continuous recording: the state every second, a
         * screenshot every 10 */
        if (g_rec) {
            printf("frame %llu  %u fps  teclas %04x\n", (unsigned long long)frame, fps, (unsigned)g_lit);
            bw2_log_regs(stdout);
            if (seconds % 10 == 0) {
                bw2_debug_snapshot("gravacao continua");
            }
        }
    }
    last_ms = now;
    last_frame = frame;
}

/* EIDOS_BW2_SHOT=<file.ppm>: the two screens of the last frame, for a run
 * that ends at its frame limit (a check without looking at the window) */
static void bw2_window_shot(void)
{
    const char *path = getenv("EIDOS_BW2_SHOT");
    FILE *fp;
    int i;

    if (path == NULL || (fp = fopen(path, "wb")) == NULL) {
        return;
    }
    if (getenv("EIDOS_BW2_REGS") != NULL) {
        bw2_log_regs(stdout);
    }
    /* EIDOS_BW2_VRAM=<file>: the nine banks in LCDC order, then the
     * palettes and the OAM (0x05000000, 0x07000000: 2 KiB each) */
    if (getenv("EIDOS_BW2_VRAM") != NULL) {
        FILE *vf = fopen(getenv("EIDOS_BW2_VRAM"), "wb");
        int b;

        for (b = 0; vf != NULL && b < BW_VRAM_BANKS; b++) {
            u32 size = 0;
            u8 *mem = bw_vram_bank(b, &size);

            if (mem != NULL) {
                fwrite(mem, 1, size, vf);
            }
        }
        if (vf != NULL) {
            fwrite(bw_ds_ptr(0x05000000u), 1, 0x800, vf);
            fwrite(bw_ds_ptr(0x07000000u), 1, 0x800, vf);
            fclose(vf);
        }
    }
    fprintf(fp, "P6\n256 384\n255\n");
    for (i = 0; i < 256 * 384; i++) {
        fputc(g_screens[i * 4], fp);
        fputc(g_screens[i * 4 + 1], fp);
        fputc(g_screens[i * 4 + 2], fp);
    }
    fclose(fp);
}

/* EIDOS_BW2_SHOT_EVERY=<n>: also the two screens every n frames, beside
 * EIDOS_BW2_SHOT's file as <file>.<frame>.ppm (a long run with no one at
 * the keys, followed afterwards) */
static void bw2_window_shot_every(u64 frame)
{
    static long every = -1;
    char path[1024];
    FILE *fp;
    int i;

    if (every < 0) {
        const char *e = getenv("EIDOS_BW2_SHOT_EVERY");

        every = e != NULL ? atol(e) : 0;
    }
    if (every <= 0 || frame == 0 || frame % (u64)every != 0 || getenv("EIDOS_BW2_SHOT") == NULL) {
        return;
    }
    snprintf(path, sizeof path, "%s.%06llu.ppm", getenv("EIDOS_BW2_SHOT"), (unsigned long long)frame);
    if ((fp = fopen(path, "wb")) == NULL) {
        return;
    }
    fprintf(fp, "P6\n256 384\n255\n");
    for (i = 0; i < 256 * 384; i++) {
        fputc(g_screens[i * 4], fp);
        fputc(g_screens[i * 4 + 1], fp);
        fputc(g_screens[i * 4 + 2], fp);
    }
    fclose(fp);
}
#else
static u64 g_limit = 600;
#endif

/* OS_Halt's hook: one frame passes, and the run ends at its limit. */
/* DS I/O registers the frame keeps as the hardware does (engine/boot/boot.h
 * has the same for Black): DISPSTAT's vblank flag and request, VCOUNT. */
#define BW2_REG_DISPSTAT       0x04000004u
#define BW2_REG_VCOUNT         0x04000006u
#define BW2_DISPSTAT_VBLANK    0x0001u
#define BW2_DISPSTAT_VBLANK_IRQ 0x0008u
#define BW2_VCOUNT_VBLANK_LINE 192u

static u16 bw2_io16(u32 addr)
{
    u16 v;

    memcpy(&v, (const void *)bw_io(addr), 2);
    return v;
}

static void bw2_io16_set(u32 addr, u16 v)
{
    memcpy((void *)bw_io(addr), &v, 2);
}

/* The hardware's half of vblank, as engine/boot/shots.c's boot_vblank: the
 * ARM7 counts it in its shared word, DISPSTAT's flag goes up, and the
 * interrupt is requested when DISPSTAT asks for it (GX_VBlankIntr).  Without
 * it the game's main loop waited in OS_WaitIrq for good after its first
 * pass, and nothing was ever drawn. */
void bw_bw2_snd_bind(void);

static void bw2_vblank(void *user)
{
    u16 dispstat = bw2_io16(BW2_REG_DISPSTAT);

    (void)user;
    bw_arm7_vblank();
    bw2_io16_set(BW2_REG_DISPSTAT, (u16)(dispstat | BW2_DISPSTAT_VBLANK));
    bw2_io16_set(BW2_REG_VCOUNT, BW2_VCOUNT_VBLANK_LINE);
    bw_io_sync();
    if (dispstat & BW2_DISPSTAT_VBLANK_IRQ) {
        bw_os_raise_irq(OS_IE_V_BLANK);
    }
}

/* ------------------------------------------------------------------ */
/* The sound                                                            */
/* ------------------------------------------------------------------ */

/*
 * The ARM7's sound driver (sdk/arm7/snd_driver.c) only moves when its mix
 * is rendered: its channels end, its sequences tick and its alarms fire in
 * bw_snd_render.  A game that waits on a sound (the title screen waits for
 * Kyurem's cry to end before its menu) waits forever on a driver no one
 * renders.  So every frame renders its share: into the device when there
 * is one, kept about 70 ms ahead (engine/boot/audio.c's boot_audio_push),
 * else dropped, a DS frame's worth (560190 cycles of 33513982 Hz).
 */
#define BW2_AUDIO_RATE     32768u
#define BW2_AUDIO_CHUNK    256u
#define BW2_AUDIO_LATENCY  2304u
#define BW2_FRAME_CYCLES   560190u
#define BW2_BUS_HZ         33513982u

#if defined(EIDOS_BW2_WINDOW)
static SDL_AudioStream *g_audio;

static void bw2_audio_open(void)
{
    SDL_AudioSpec spec;

    if (getenv("EIDOS_NO_AUDIO") != NULL || !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        return;
    }
    spec.format = SDL_AUDIO_S16;
    spec.channels = 2;
    spec.freq = (int)BW2_AUDIO_RATE;
    g_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (g_audio == NULL) {
        printf("som: sem saida de audio (%s)\n", SDL_GetError());
        return;
    }
    SDL_ResumeAudioStreamDevice(g_audio);
    printf("som: saida de audio aberta\n");
}
#endif

static void bw2_audio_frame(void)
{
    static u64 units;
    u32 n;

#if defined(EIDOS_BW2_WINDOW)
    if (g_audio != NULL) {
        static s16 buf[2u * BW2_AUDIO_CHUNK];
        int bytes = SDL_GetAudioStreamQueued(g_audio);
        /* an error reads as an empty queue: the driver keeps moving */
        u32 queued = bytes > 0 ? (u32)bytes / 4u : 0u, done = 0;

        while (queued < BW2_AUDIO_LATENCY && done < 8192u) {
            bw_snd_render(buf, BW2_AUDIO_CHUNK);
            SDL_PutAudioStreamData(g_audio, buf, (int)sizeof buf);
            queued += BW2_AUDIO_CHUNK;
            done += BW2_AUDIO_CHUNK;
        }
        return;
    }
#endif
    units += (u64)BW2_FRAME_CYCLES * BW2_AUDIO_RATE;
    n = (u32)(units / BW2_BUS_HZ);
    units -= (u64)n * BW2_BUS_HZ;
    bw_snd_render(NULL, n);
}

/*
 * A call to a DS code address (sdk/plat_crash.h): the function the build
 * compiled for it.  An overlay's data keeps the DS addresses of its own
 * functions when its image is the overlay's file (ov294's
 * INTRO_PROC_FUNCTIONS, which the new game's process manager calls), and
 * overlays share windows (ov293's Demo3D_Init is at IntroProc_Init's
 * address), so the resident overlay's function is the one
 * (bw_ovl_code_entry).  As engine/boot/run.c's boot_resolve_code.
 */
static void *bw2_resolve_code(unsigned int ds_addr, const char **name)
{
    const BwDataImage *img = bw_data_installed();
    BwDataFn fn;
    u32 i;

    if (img != NULL) {
        for (i = 0; i < img->func_count; i++) {
            if (img->funcs[i].addr == ds_addr) {
                *name = img->funcs[i].name;
                return (void *)img->funcs[i].fn;
            }
        }
    }
    fn = bw_ovl_code_entry(ds_addr);
    if (fn != NULL) {
        *name = "overlay code";
        return (void *)fn;
    }
    return NULL;
}

static void bw2_frame(void *user)
{
    (void)user;
    /* line 0 of the next frame: the vblank flag drops */
    bw2_io16_set(BW2_REG_DISPSTAT, (u16)(bw2_io16(BW2_REG_DISPSTAT) & ~BW2_DISPSTAT_VBLANK));
    bw2_io16_set(BW2_REG_VCOUNT, 0);
#if defined(EIDOS_BW2_WINDOW)
    bw2_window_input();
#endif
    bw_input_frame();
    eidos_frame_run_one(&g_loop);
    bw2_audio_frame();
#if defined(EIDOS_BW2_WINDOW)
    bw2_window_present();
    bw2_debug_frame();
    bw2_window_shot_every(eidos_frame_count(&g_loop));
#endif
    if (g_limit != 0 && eidos_frame_count(&g_loop) >= g_limit) {
#if defined(EIDOS_BW2_WINDOW)
        bw2_window_shot();
#endif
        printf("eidos_bw2_boot: %llu frames\n", (unsigned long long)g_limit);
        fflush(stdout);
        exit(0);
    }
}

#if defined(EIDOS_BW2_WINDOW)
/* ------------------------------------------------------------------ */
/* The install on a phone: the ROM chosen, checked and extracted        */
/* ------------------------------------------------------------------ */

#ifndef EIDOS_BW2_GAMECODE
#define EIDOS_BW2_GAMECODE "IREO"
#endif

/* The screens in one colour, a bar `frac` long on the lower one. */
static void bw2_status(u8 r, u8 g, u8 b, float frac)
{
    int x, y;

    for (y = 0; y < 384; y++) {
        for (x = 0; x < 256; x++) {
            u8 *p = g_screens + ((size_t)y * 256 + (size_t)x) * 4;
            int bar = frac >= 0.0f && y >= 282 && y < 294 && x >= 16 && x < 240;
            int lit = bar && (float)(x - 16) < frac * 224.0f;

            p[0] = lit ? 0xF0 : bar ? 0x50 : r;
            p[1] = lit ? 0xF0 : bar ? 0x50 : g;
            p[2] = lit ? 0xF0 : bar ? 0x50 : b;
            p[3] = 255;
        }
    }
    {
        int w = 0, h = 0;
        SDL_Event ev;

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                exit(0);
            }
        }
        SDL_GetWindowSize(g_window, &w, &h);
        if (w > 0 && h > 0) {
            bw2_layout(w, h);
        }
    }
    bw2_img_set(&g_img_top, g_screens, 256, 192, 0);
    bw2_img_set(&g_img_low, g_screens + 256 * 192 * 4, 256, 192, 0);
    bw2_draw_begin();
    bw2_img_draw(&g_img_top, &(SDL_FRect){ g_screen_rect.x, g_screen_rect.y, g_screen_rect.w, g_screen_rect.h / 2.0f });
    bw2_img_draw(&g_img_low, &(SDL_FRect){ g_screen_rect.x, g_screen_rect.y + g_screen_rect.h / 2.0f,
                                            g_screen_rect.w, g_screen_rect.h / 2.0f });
    bw2_draw_end();
}

static int bw2_progress(void *ctx, u32 done, u32 total, const char *what)
{
    static u64 last;
    u64 now = SDL_GetTicks();

    (void)ctx;
    (void)what;
    if (now - last >= 50 || done >= total) {
        last = now;
        bw2_status(0x10, 0x20, 0x40, total != 0 ? (float)done / (float)total : 0.0f);
    }
    return 0;
}

/*
 * The data root of the player's extraction, <EIDOS_HOME>/extract-bw2-<game code>/data
 * (EIDOS_HOME is the app's own folder on a phone: host/main.c).  The
 * first run asks for the ROM with the system's file dialog, checks it is
 * the game this build is for and extracts it (install/install.h: atomic,
 * so a run killed halfway starts again).  A wrong file shows red for two
 * seconds and the dialog comes back; a cancelled dialog ends the program.
 */
static int bw2_install(char *data, size_t n)
{
    const char *home = getenv("EIDOS_HOME");
    char root[1024], manifest[1100], rom[2048], err[1024], msg[512];

    if (home == NULL || home[0] == '\0') {
        home = ".";
    }
    /* one folder per cartridge: a Black 2 build never runs on White 2's
     * extraction, nor the other way round */
    snprintf(root, sizeof root, "%s/extract-bw2-" EIDOS_BW2_GAMECODE, home);
    snprintf(data, n, "%s/data", root);
    snprintf(manifest, sizeof manifest, "%s/eidos_manifest.json", root);
    if (bw_path_kind_utf8(manifest) == BW_PATH_FILE) {
        return 0;
    }
    for (;;) {
        BwRomInfo info;
        BwExtractOptions opt;
        BwExtractResult res;
        int rc;

        bw2_status(0x10, 0x20, 0x40, -1.0f);
        rc = bw_pick_rom(NULL, "Pokemon " BW2_TITLE " (.nds)", rom, sizeof rom);
        if (rc == BW_PICK_CANCELLED) {
            return -1;
        }
        if (rc != BW_PICK_OK) {
            fprintf(stderr, "eidos_bw2_boot: no ROM dialog: %s\n", rom);
            return -1;
        }
        if (bw_rom_identify(rom, &info, bw2_progress, NULL, err, sizeof err) != 0) {
            fprintf(stderr, "eidos_bw2_boot: %s\n", err);
        } else if (strcmp(info.gamecode, EIDOS_BW2_GAMECODE) != 0) {
            fprintf(stderr, "eidos_bw2_boot: this build plays Pokemon " BW2_TITLE " (game code "
                    EIDOS_BW2_GAMECODE "), not %s (%s)\n", info.title, info.gamecode);
        } else if (!bw_rom_verdict_playable(bw_rom_verdict(&info, msg, sizeof msg))) {
            fprintf(stderr, "eidos_bw2_boot: %s\n", msg);
        } else {
            memset(&opt, 0, sizeof opt);
            opt.require_gamecode = EIDOS_BW2_GAMECODE;
            opt.rom_sha1_hex = (info.trimmed && info.verified) ? info.padded_sha1_hex : info.sha1_hex;
            opt.replace = 1;
            if (bw_rom_extract(rom, root, &opt, &res, bw2_progress, NULL, err, sizeof err) == 0) {
                printf("eidos_bw2_boot: extracted into %s\n", root);
                return 0;
            }
            fprintf(stderr, "eidos_bw2_boot: %s\n", err);
        }
        bw2_status(0x60, 0x10, 0x10, -1.0f);
        SDL_Delay(2000);
    }
}
#endif

/*
 * The save's folder on a phone: <EIDOS_USER_DIR>/profiles/bw2-<game code>
 * (Documents/eidos when the app may write there, so a reinstall keeps it;
 * else the app's own folder).  A phone has no default folder for it
 * (sdk/plat_save.c), and without one the game's save stays in memory and
 * is gone when the app closes.  The PC runs name theirs (BW_SAVE_DIR).
 */
static void bw2_save_dir_open(void)
{
    const char *base = getenv("EIDOS_USER_DIR");
    char dir[1200];

    if (bw_save_dir()[0] != '\0') {
        printf("save: %s/pokeblack.sav\n", bw_save_dir());
        return;
    }
    if (base == NULL || base[0] == '\0') {
        base = getenv("EIDOS_HOME");
    }
    if (base == NULL || base[0] == '\0') {
        printf("save: nenhuma pasta; o save fica so na memoria\n");
        return;
    }
    snprintf(dir, sizeof dir, "%s/profiles/bw2-" EIDOS_BW2_GAMECODE, base);
    if (bw_mkdirs_utf8(dir) != 0) {
        printf("save: nao consegui criar %s\n", dir);
        return;
    }
    bw_set_save_dir(dir);
    printf("save: %s/pokeblack.sav\n", dir);
}

/* The HD texture pack's folder and the export's (engine/platform/texpack.h):
 * <EIDOS_USER_DIR>/textures/bw2-<game code> and .../bw2-<game code>-export.
 * The pack's folder is made at once, so the player sees where the images
 * go; the export's when the export is switched on (the LOG menu). */
static void bw2_texpack_dirs(void)
{
    const char *base = getenv("EIDOS_USER_DIR");
    char dir[1200];

    if (base == NULL || base[0] == '\0') {
        base = getenv("EIDOS_HOME");
    }
    if (base == NULL || base[0] == '\0') {
        return;
    }
    if (getenv("EIDOS_TEXPACK_DIR") == NULL) {
        snprintf(dir, sizeof dir, "%s/textures/bw2-" EIDOS_BW2_GAMECODE, base);
        (void)bw_mkdirs_utf8(dir);
        setenv("EIDOS_TEXPACK_DIR", dir, 1);
    }
    if (getenv("EIDOS_TEXDUMP_DIR") == NULL) {
        snprintf(dir, sizeof dir, "%s/textures/bw2-" EIDOS_BW2_GAMECODE "-export", base);
        setenv("EIDOS_TEXDUMP_DIR", dir, 1);
    }
    printf("texturas HD: %s\n", getenv("EIDOS_TEXPACK_DIR"));
    if (texpack_dump()) {
        bw2_set_export(1);      /* (export chosen for this start: its folder made now) */
    }
    bw2_state_write();
}

int main(int argc, char **argv)
{
    EidosFrameHooks hooks = { 0 };
#if defined(EIDOS_BW2_WINDOW)
    static char data[1100];
    /* no data root, or the phone's options (host/main.c mobile_args): the
     * player's own extraction, installed on the first run */
    int installed = argc < 2 || argv[1][0] == '-';
#endif

    /* The game's own pictures as they are: no smoothed "HD" sprites
     * (plat_g3d.c, EIDOS_SPRITE_SMOOTH) and no texture pack (texpack.c),
     * unless a run asks for them */
    setenv("EIDOS_SPRITE_SMOOTH", "0", 0);
    setenv("EIDOS_TEXPACK", "0", 0);
    /* a sprite's depth 8 units nearer than its place (plat_g3d.c
     * bd_sprite_depths): the floor around a Pokemon never covers it, a wall
     * or a tree well in front still does */
    setenv("EIDOS_SPRITE_DEPTH_MARGIN", "8", 0);
    {
        /* The DS address space at its own addresses (docs/boot.md,
         * "Identity mapping"), VRAM included, before anything maps memory:
         * the game writes VRAM through the addresses it computes, and a copy
         * of 48 bytes or less (GXi_DmaCopy32's CPU path) is a plain store
         * there.  Without the window the banks lived elsewhere and such a
         * store was lost: the field's message layer kept tile 0 from the
         * screen a door captured, and the room behind the door stayed
         * black. */
        int status = 0;

        if (bw_ds_identity_prepare(&status)) {
            return status;
        }
    }
#if defined(EIDOS_BW2_WINDOW)
    if (bw2_window_open() != 0) {
        return 2;
    }
    if (installed) {
        bw2_debug_open();
        if (bw2_install(data, sizeof data) != 0) {
            return 1;
        }
        bw_set_data_root(data);
        bw2_save_dir_open();
        bw2_texpack_dirs();
    } else {
        bw_set_data_root(argv[1]);
        if (argc > 2) {
            g_limit = strtoull(argv[2], NULL, 10);
        }
    }
#else
    if (argc < 2) {
        fprintf(stderr, "usage: eidos_bw2_boot <data root> [frames]\n");
        return 2;
    }
    bw_set_data_root(argv[1]);
    if (argc > 2) {
        g_limit = strtoull(argv[2], NULL, 10);
    }
#endif
    /* The overlays load through FS_LoadOverlay like the game's own. */
    bw_ovl_install(&bw_ovl_set_bw2, sizeof(void *) > 4 ? BW_DATA_ALLOW_UNRELOCATED : 0);
    bw_plat_crash_code_resolver(bw2_resolve_code);
    bw_port_reset();
    /* the ARM7's sound transport finds the ARM9's command lists in the
     * port's sCommandArray (sdk/bw2/snd_bw2.c) */
    bw_bw2_snd_bind();
    bw_input_reset();
    /* EIDOS_BW2_INPUT: timed presses for a run with no one at the keys,
     * sdk/input.h's script with ';' between the lines
     * ("1500 press START 4;1700 touch 128 96 4"), or "@<file>" for a
     * longer one read from a file */
    if (getenv("EIDOS_BW2_INPUT") != NULL) {
        static char script[65536];
        char err[256];
        char *c;
        const char *in = getenv("EIDOS_BW2_INPUT");

        if (in[0] == '@') {
            FILE *f = fopen(in + 1, "rb");
            size_t n = f != NULL ? fread(script, 1, sizeof script - 1, f) : 0;

            script[n] = '\0';
            if (f != NULL) {
                fclose(f);
            } else {
                fprintf(stderr, "eidos_bw2_boot: EIDOS_BW2_INPUT: no file %s\n", in + 1);
            }
        } else {
            snprintf(script, sizeof script, "%s", in);
        }
        for (c = script; *c != '\0'; c++) {
            if (*c == ';') {
                *c = '\n';
            }
        }
        if (bw_input_script_load(script, err, sizeof err) != 0) {
            fprintf(stderr, "eidos_bw2_boot: EIDOS_BW2_INPUT: %s\n", err);
        }
    }
    g3d_hw_reset();
    bw_boot_link_init();
    hooks.vblank = bw2_vblank;
    eidos_frame_init(&g_loop, &hooks, g_top, g_bottom);
    eidos_frame_set_current(&g_loop);
    bw_os_set_halt_hook(bw2_frame, NULL);
#if defined(EIDOS_BW2_WINDOW)
    bw2_audio_open();
#endif
    printf("eidos_bw2_boot: NitroMain\n");
    fflush(stdout);
    NitroMain();
    bw_panic("NitroMain returned", 0, "its loop has no exit");
    return 1;
}
