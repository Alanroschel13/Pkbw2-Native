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
 * START, right Shift = SELECT; a click or a touch on the lower screen is the
 * stylus.  On Android a touch is the pointer (SDL's touch-mouse events).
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

static int bw2_window_open(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        fprintf(stderr, "eidos_bw2_boot: SDL_Init: %s\n", SDL_GetError());
        return -1;
    }
    g_window = SDL_CreateWindow("eidos - Black 2", 512, 768, SDL_WINDOW_RESIZABLE);
    g_renderer = g_window != NULL ? SDL_CreateRenderer(g_window, NULL) : NULL;
    g_texture = g_renderer != NULL ? SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGBA32,
                                                       SDL_TEXTUREACCESS_STREAMING, 256, 384)
                                   : NULL;
    if (g_texture == NULL) {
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

    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            exit(0);
        }
    }
    keys = SDL_GetKeyboardState(NULL);
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (keys[map[i].sc]) {
            in.buttons |= map[i].key;
        }
    }
    SDL_GetWindowSize(g_window, &w, &h);
    if ((SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) != 0 && w > 0 && h > 0) {
        int x = (int)(mx * 256.0f / (float)w);
        int y = (int)(my * 384.0f / (float)h) - 192;
        if (y >= 0) {
            in.touch = 1;
            in.touch_x = x;
            in.touch_y = y;
        }
    }
    bw_input_set_host(&in);
}

/* The two screens composed from the DS's registers and memory, shown. */
static void bw2_window_present(void)
{
    u32 unsupported[2];
    u64 now;

    g2d_hw_render_dsmem(g3d_hw_frame(), g_screens, g_screens + 256 * 192 * 4, unsupported);
    SDL_UpdateTexture(g_texture, NULL, g_screens, 256 * 4);
    SDL_RenderClear(g_renderer);
    SDL_RenderTexture(g_renderer, g_texture, NULL, NULL);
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

int main(int argc, char **argv)
{
    EidosFrameHooks hooks = { 0 };

    if (argc < 2) {
        fprintf(stderr, "usage: eidos_bw2_boot <data root> [frames]\n");
        return 2;
    }
#if defined(EIDOS_BW2_WINDOW)
    if (bw2_window_open() != 0) {
        return 2;
    }
#endif
    bw_set_data_root(argv[1]);
    if (argc > 2) {
        g_limit = strtoull(argv[2], NULL, 10);
    }
    /* The overlays load through FS_LoadOverlay like the game's own. */
    bw_ovl_install(&bw_ovl_set_bw2, sizeof(void *) > 4 ? BW_DATA_ALLOW_UNRELOCATED : 0);
    bw_port_reset();
    /* the ARM7's sound transport finds the ARM9's command lists in the
     * port's sCommandArray (sdk/bw2/snd_bw2.c) */
    bw_bw2_snd_bind();
    bw_input_reset();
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
