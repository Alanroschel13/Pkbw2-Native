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

#if defined(EIDOS_BW2_WINDOW)
#include <SDL3/SDL.h>
#include "install.h"
#include "picker.h"
#include "pad.h"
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
/* a portrait window (a phone): the buttons under the screens (pad.h) */
static SDL_Texture *g_pad_tex;
static u8 g_pad_px[BW2_PAD_W * BW2_PAD_MAX_H * 4];
static int g_pad_h;                     /* the picture's height, 0: none */
static u32 g_pad_drawn = 0xFFFFFFFFu;   /* the buttons lit in the picture */
static int g_pad_drawn_h;
static u32 g_lit;                       /* the buttons held this frame */
static u32 g_unsupported[2];            /* what the 2D renderer left out */
static SDL_FRect g_screen_rect, g_pad_rect;
/* the fingers down, in window coordinates */
#define BW2_FINGERS 10
static struct { SDL_FingerID id; float x, y; int down; } g_fingers[BW2_FINGERS];

/* Where the screens and the buttons go in a window of w x h. */
static void bw2_layout(int w, int h)
{
    float sh, sw;

    g_pad_h = bw2_pad_height(w, h);
    if (g_pad_h > 0) {
        g_pad_rect.w = (float)w;
        g_pad_rect.h = (float)g_pad_h * (float)w / (float)BW2_PAD_W;
        g_pad_rect.x = 0.0f;
        g_pad_rect.y = (float)h - g_pad_rect.h;
        sh = g_pad_rect.y;
    } else {
        sh = (float)h;
    }
    sw = sh * 2.0f / 3.0f;
    if (sw > (float)w) {
        sw = (float)w;
        sh = sw * 1.5f;
    }
    g_screen_rect.w = sw;
    g_screen_rect.h = sh;
    g_screen_rect.x = ((float)w - sw) / 2.0f;
    g_screen_rect.y = g_pad_h > 0 ? 0.0f : ((float)h - sh) / 2.0f;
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
    g_pad_tex = g_renderer != NULL ? SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGBA32,
                                                       SDL_TEXTUREACCESS_STREAMING, BW2_PAD_W,
                                                       BW2_PAD_MAX_H)
                                   : NULL;
    if (g_texture == NULL || g_pad_tex == NULL) {
        fprintf(stderr, "eidos_bw2_boot: no window: %s\n", SDL_GetError());
        return -1;
    }
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_NEAREST);
    return 0;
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
        if (g_pad_h > 0 && py >= g_pad_rect.y) {
            float s = (float)BW2_PAD_W / g_pad_rect.w;

            in.buttons |= bw2_pad_hit(g_pad_h, (px - g_pad_rect.x) * s, (py - g_pad_rect.y) * s);
        } else if (!in.touch && px >= g_screen_rect.x && px < g_screen_rect.x + g_screen_rect.w) {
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
    if (g_pad_h > 0) {
        u32 lit = g_lit;
        SDL_FRect src = { 0.0f, 0.0f, (float)BW2_PAD_W, (float)g_pad_h };

        if (lit != g_pad_drawn || g_pad_h != g_pad_drawn_h) {
            bw2_pad_draw(g_pad_px, g_pad_h, lit);
            SDL_UpdateTexture(g_pad_tex, NULL, g_pad_px, BW2_PAD_W * 4);
            g_pad_drawn = lit;
            g_pad_drawn_h = g_pad_h;
        }
        SDL_RenderTexture(g_renderer, g_pad_tex, &src, &g_pad_rect);
    }
    SDL_RenderPresent(g_renderer);
    /* about 60 frames a second */
    now = SDL_GetTicks();
    if (g_next_ms > now) {
        SDL_Delay((u32)(g_next_ms - now));
    }
    g_next_ms = (g_next_ms > now ? g_next_ms : now) + 16;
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
        /* through the register file (sdk/dsmem.h), not the DS address:
         * a 64-bit host has no identity map */
        printf("regs: dispcnt %08x/%08x bright %04x/%04x powcnt %04x bg0 %04x vramcnt %08x\n",
               (unsigned)bw_io_read32(0x04000000u), (unsigned)bw_io_read32(0x04001000u),
               (unsigned)bw_io_read16(0x0400006Cu), (unsigned)bw_io_read16(0x0400106Cu),
               (unsigned)bw_io_read16(0x04000304u), (unsigned)bw_io_read16(0x04000008u),
               (unsigned)bw_io_read32(0x04000240u));
        printf("regs: bgcnt %04x %04x %04x %04x bldcnt %04x bldy %04x unsupported %08x/%08x\n",
               (unsigned)bw_io_read16(0x04000008u), (unsigned)bw_io_read16(0x0400000Au),
               (unsigned)bw_io_read16(0x0400000Cu), (unsigned)bw_io_read16(0x0400000Eu),
               (unsigned)bw_io_read16(0x04000050u), (unsigned)bw_io_read16(0x04000054u),
               (unsigned)g_unsupported[0], (unsigned)g_unsupported[1]);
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
#if defined(EIDOS_BW2_WINDOW)
    bw2_window_present();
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

#if defined(EIDOS_BW2_WINDOW)
    if (bw2_window_open() != 0) {
        return 2;
    }
    if (installed) {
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
    bw_port_reset();
    /* the ARM7's sound transport finds the ARM9's command lists in the
     * port's sCommandArray (sdk/bw2/snd_bw2.c) */
    bw_bw2_snd_bind();
    bw_input_reset();
    /* EIDOS_BW2_INPUT: timed presses for a run with no one at the keys,
     * sdk/input.h's script with ';' between the lines
     * ("1500 press START 4;1700 touch 128 96 4") */
    if (getenv("EIDOS_BW2_INPUT") != NULL) {
        char script[2048], err[256];
        char *c;

        snprintf(script, sizeof script, "%s", getenv("EIDOS_BW2_INPUT"));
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
    printf("eidos_bw2_boot: NitroMain\n");
    fflush(stdout);
    NitroMain();
    bw_panic("NitroMain returned", 0, "its loop has no exit");
    return 1;
}
