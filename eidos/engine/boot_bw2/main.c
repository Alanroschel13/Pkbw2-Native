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
 * installer's).  The run stops after `frames` frames (default 600) with
 * exit status 0, or earlier at a panic (sdk/panic.c), which names the stub
 * or the check that stopped it: how far the boot gets.
 */

#include <stdio.h>
#include <stdlib.h>

#include "port.h"
#include "dsmem.h"
#include "os.h"
#include "vfs.h"
#include "armdata.h"
#include "overlay_image.h"
#include "frame.h"
#include "hw3d.h"

void NitroMain(void);
void bw_boot_link_init(void);
extern const BwOvlImageSet bw_ovl_set_bw2;

static EidosFrameLoop g_loop;
static u8 g_top[256 * 192 * 4];
static u8 g_bottom[256 * 192 * 4];
static u64 g_limit = 600;

/* OS_Halt's hook: one frame passes, and the run ends at its limit. */
static void bw2_frame(void *user)
{
    (void)user;
    eidos_frame_run_one(&g_loop);
    if (eidos_frame_count(&g_loop) >= g_limit) {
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
    bw_set_data_root(argv[1]);
    if (argc > 2) {
        g_limit = strtoull(argv[2], NULL, 10);
    }
    /* The overlays load through FS_LoadOverlay like the game's own. */
    bw_ovl_install(&bw_ovl_set_bw2, sizeof(void *) > 4 ? BW_DATA_ALLOW_UNRELOCATED : 0);
    bw_port_reset();
    g3d_hw_reset();
    bw_boot_link_init();
    eidos_frame_init(&g_loop, &hooks, g_top, g_bottom);
    eidos_frame_set_current(&g_loop);
    bw_os_set_halt_hook(bw2_frame, NULL);
    printf("eidos_bw2_boot: NitroMain\n");
    fflush(stdout);
    NitroMain();
    bw_panic("NitroMain returned", 0, "its loop has no exit");
    return 1;
}
