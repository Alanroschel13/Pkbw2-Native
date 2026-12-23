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
#include "arm7/snd.h"
#include "plat_crash.h"

#if defined(EIDOS_BW2_WINDOW)
#include <SDL3/SDL.h>
#include "install.h"
#include "picker.h"
#include "pad.h"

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
static SDL_Texture *g_texture;
static u8 g_screens[256 * 384 * 4];
static u64 g_next_ms;
/* a phone's window: the buttons (pad.h), one picture under the screens in
 * portrait, one either side of them in landscape (the eidos app turns
 * phones landscape) */
typedef struct Bw2PadPic {
    int part, h;                        /* pad.h's part, its height (0: none) */
    SDL_FRect rect;                     /* where it shows */
    SDL_Texture *tex;
    u32 drawn;                          /* the buttons lit in the picture */
    int drawn_h, drawn_gen;
    u8 px[BW2_PAD_PX];
} Bw2PadPic;
static Bw2PadPic g_pads[2];
static int g_npads;
static u32 g_lit;                       /* the buttons held this frame */
/* The debug menu (the LOG button): open, the lit row, and whether the log
 * takes the state every second (and a screenshot every 10). */
static int g_menu, g_menu_sel, g_rec;
static int g_menu_release;      /* closed: the game waits for every release */
static SDL_Texture *g_menu_tex;
static u8 g_menu_px[256 * 192 * 4];
static int g_menu_drawn = -1;
#define BW2_MENU_ITEMS 3
static u32 g_unsupported[2];            /* what the 2D renderer left out */
/* the debug log of a phone run (bw2_debug_open): its folder, "" when the
 * run writes to its own output */
static char g_debug_dir[1100];
static char g_status_left[24] = "B" BW2_STR(EIDOS_BW2_BUILD), g_status_right[16];   /* frames, fps */
static int g_status_gen;
static SDL_FRect g_screen_rect;
/* the fingers down, in window coordinates */
#define BW2_FINGERS 10
static struct { SDL_FingerID id; float x, y; int down; } g_fingers[BW2_FINGERS];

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

static int bw2_window_open(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        fprintf(stderr, "eidos_bw2_boot: SDL_Init: %s\n", SDL_GetError());
        return -1;
    }
    /* a finger is read as a finger (bw2_finger), not as the mouse too */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    g_window = SDL_CreateWindow("eidos - " BW2_TITLE, 512, 768, SDL_WINDOW_RESIZABLE);
    g_renderer = g_window != NULL ? SDL_CreateRenderer(g_window, NULL) : NULL;
    g_texture = g_renderer != NULL ? SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGBA32,
                                                       SDL_TEXTUREACCESS_STREAMING, 256, 384)
                                   : NULL;
    {
        int i;

        for (i = 0; i < 2 && g_renderer != NULL; i++) {
            /* as wide as the full picture: a side one uses its left part */
            g_pads[i].tex = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGBA32,
                                              SDL_TEXTUREACCESS_STREAMING, BW2_PAD_W * BW2_PAD_K,
                                              BW2_PAD_MAX_H * BW2_PAD_K);
            if (g_pads[i].tex != NULL) {
                /* drawn at BW2_PAD_K times its size: smooth when scaled */
                SDL_SetTextureScaleMode(g_pads[i].tex, SDL_SCALEMODE_LINEAR);
            }
            g_pads[i].drawn_gen = -1;
        }
    }
    if (g_texture == NULL || g_pads[0].tex == NULL || g_pads[1].tex == NULL) {
        fprintf(stderr, "eidos_bw2_boot: no window: %s\n", SDL_GetError());
        return -1;
    }
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_NEAREST);
    return 0;
}

static void bw2_debug_snapshot(const char *why);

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
    float mx, my;
    int w = 1, h = 1;
    size_t i;

    SDL_GetWindowSize(g_window, &w, &h);
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            exit(0);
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
    keys = SDL_GetKeyboardState(NULL);
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (keys[map[i].sc]) {
            in.buttons |= map[i].key;
        }
    }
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
    g_lit = in.buttons;
    {
        static u32 held;
        static int touched;
        u32 edge = in.buttons & ~held;

        held = in.buttons;
        if (edge & BW2_PAD_LOG) {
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
    in.buttons &= ~BW2_PAD_LOG;
    bw_input_set_host(&in);
}

/* The two screens composed from the DS's registers and memory, shown. */
static void bw2_window_present(void)
{
    u64 now;

    g2d_hw_render_dsmem(g3d_hw_frame(), g_screens, g_screens + 256 * 192 * 4, g_unsupported);
    SDL_UpdateTexture(g_texture, NULL, g_screens, 256 * 4);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderTexture(g_renderer, g_texture, NULL, &g_screen_rect);
    {
        int k;

        for (k = 0; k < g_npads; k++) {
            Bw2PadPic *p = &g_pads[k];
            int pw = (p->part == BW2_PAD_FULL ? BW2_PAD_W : BW2_PAD_SIDE_W) * BW2_PAD_K;
            SDL_Rect area = { 0, 0, pw, p->h * BW2_PAD_K };
            SDL_FRect src = { 0.0f, 0.0f, (float)pw, (float)(p->h * BW2_PAD_K) };

            if (g_lit != p->drawn || p->h != p->drawn_h || g_status_gen != p->drawn_gen) {
                bw2_pad_draw(p->part, p->px, p->h, g_lit, g_status_left, g_status_right);
                SDL_UpdateTexture(p->tex, &area, p->px, pw * 4);
                p->drawn = g_lit;
                p->drawn_h = p->h;
                p->drawn_gen = g_status_gen;
            }
            SDL_RenderTexture(g_renderer, p->tex, &src, &p->rect);
        }
    }
    if (g_menu) {
        static const char *const title = "MENU DE DEPURACAO";
        const char *items[BW2_MENU_ITEMS] = {
            "SALVAR LOG E TELA", NULL, "FECHAR",
        };
        int state = g_menu_sel | (g_rec << 4);
        SDL_FRect lower = { g_screen_rect.x, g_screen_rect.y + g_screen_rect.h / 2.0f,
                            g_screen_rect.w, g_screen_rect.h / 2.0f };

        items[1] = g_rec ? "GRAVAR: LIGADO" : "GRAVAR: DESLIGADO";
        if (g_menu_tex == NULL) {
            g_menu_tex = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGBA32,
                                           SDL_TEXTUREACCESS_STREAMING, 256, 192);
            if (g_menu_tex != NULL) {
                SDL_SetTextureScaleMode(g_menu_tex, SDL_SCALEMODE_NEAREST);
            }
            g_menu_drawn = -1;
        }
        if (g_menu_tex != NULL) {
            if (state != g_menu_drawn) {
                bw2_menu_draw(g_menu_px, 256, 192, title, items, BW2_MENU_ITEMS, g_menu_sel);
                SDL_UpdateTexture(g_menu_tex, NULL, g_menu_px, 256 * 4);
                g_menu_drawn = state;
            }
            SDL_RenderTexture(g_renderer, g_menu_tex, NULL, &lower);
        }
    }
    SDL_RenderPresent(g_renderer);
    /* about 60 frames a second */
    now = SDL_GetTicks();
    if (g_next_ms > now) {
        SDL_Delay((u32)(g_next_ms - now));
    }
    g_next_ms = (g_next_ms > now ? g_next_ms : now) + 16;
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
}

static void bw2_debug_snapshot(const char *why)
{
    static int n;
    char path[1200];
    SDL_Surface *shot;

    printf("--- %s: frame %llu\n", why, (unsigned long long)eidos_frame_count(&g_loop));
    bw2_log_regs(stdout);
    if (g_debug_dir[0] == '\0') {
        return;
    }
    snprintf(path, sizeof path, "%s/shot-%03d.bmp", g_debug_dir, ++n);
    shot = SDL_CreateSurfaceFrom(256, 384, SDL_PIXELFORMAT_RGBA32, g_screens, 256 * 4);
    if (shot != NULL && SDL_SaveBMP(shot, path)) {
        printf("captura: %s\n", path);
    } else {
        printf("captura falhou: %s\n", SDL_GetError());
    }
    if (shot != NULL) {
        SDL_DestroySurface(shot);
    }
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
    SDL_UpdateTexture(g_texture, NULL, g_screens, 256 * 4);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderTexture(g_renderer, g_texture, NULL, &g_screen_rect);
    SDL_RenderPresent(g_renderer);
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

int main(int argc, char **argv)
{
    EidosFrameHooks hooks = { 0 };
#if defined(EIDOS_BW2_WINDOW)
    static char data[1100];
    /* no data root, or the phone's options (host/main.c mobile_args): the
     * player's own extraction, installed on the first run */
    int installed = argc < 2 || argv[1][0] == '-';
#endif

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
