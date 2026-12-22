/*
 * sdk/bw2/snd_bw2.c -- Black 2's sound command pool, for the ARM7's sound
 * transport (sdk/arm7/snd.c).
 *
 * The ARM9 sends each command list to the ARM7 as the low 26 bits of the
 * address of its first SNDCommand, an element of snd_command.c's
 * sCommandArray; the transport finds the list by matching those bits in a
 * pool (bw_arm7_snd_bind_pool).  Black's default pool is the array's DS
 * address, which a data definition registers there.  pokebw2's array is a
 * C static, compiled wherever the link puts it, so neither Black's address
 * nor Black 2's own (0x0214C980 in b2_us) holds it: every list went
 * unresolved, the SHARED_WORK command never ran, finishCommandTag never
 * moved, and SND_WaitForCommandProc waited for good (the logo demo's BGM
 * stop).  The array is defined here instead (a platform file: gamecut cuts
 * the unit's static and the unit declares it extern), and the pool is bound
 * to it.  The layout is the SDK's SNDCommand, which BwSndCommandWire
 * mirrors: next, id, arg[4], 24 bytes on the 32-bit module.
 */

#include "../arm7/snd.h"

#define BW2_SND_COMMAND_NUM 256u       /* snd_command.c's SND_COMMAND_NUM */

BwSndCommandWire sCommandArray[BW2_SND_COMMAND_NUM] __attribute__((aligned(32)));

void bw_bw2_snd_bind(void);
void bw_bw2_snd_bind(void)
{
    bw_arm7_snd_bind_pool(sCommandArray, BW2_SND_COMMAND_NUM, sizeof(sCommandArray[0]));
}
