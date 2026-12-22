/*
 * sdk/bw2/dsprot_bw2.h -- Black 2 / White 2's DS Protect, run from the
 * player's own overlay bytes (sdk/bw2/dsprot_bw2.c).
 */

#ifndef BW_PORT_DSPROT_BW2_H
#define BW_PORT_DSPROT_BW2_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void *(*Bw2DsprotCallback)(void *arg0, void *arg1);

/*
 * Run the DS Protect function `name` of overlay `ov` (it must be loaded) on
 * the ARM interpreter, as the ARM9 would: `callback` is the ARM r0 of the
 * overlay 165 entry (NULL for the others), `a0` and `a1` the arguments
 * after it.  Returns the function's r0.  Pointers cross as opaque handles:
 * DS Protect only hands them back to the game's callbacks.
 */
void *bw2_dsprot_run(unsigned ov, const char *name, Bw2DsprotCallback callback,
                     void *a0, void *a1);

/*
 * The bytes of the loaded DS Protect function `name`, for the game's own
 * checksum of a DS Protect stub before it calls it (game_system.c,
 * event_battle.c, the DSPROT_CHECKED_* macros).  The game reads the code
 * at the function's address; in the port that is the overlay window, not
 * the host function.  A name no loaded overlay has gives zeros.
 */
const void *bw2_dsprot_code(const char *name);

/*
 * Power-on: what the DS's boot code leaves of the cartridge in main RAM.
 * The firmware copies the cartridge's header (its first 0x170 bytes) to
 * 0x02FFFE00 (HW_ROM_HEADER_BUF) before the game starts; the SDK's
 * CARD_Init copies 0x160 of them to 0x02FFFA80 (HW_CARD_ROM_HEADER), which
 * CARD_GetRomHeader returns and DS Protect reads the chip's capacity from.
 * The header is the player's own (header.bin in the extract).  The ROM
 * port answers the game's SDK from the same dump.  Called from
 * bw_port_reset, after bw_ds_reset.
 */
void bw2_card_boot_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* BW_PORT_DSPROT_BW2_H */
