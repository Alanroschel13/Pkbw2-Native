/*
 * sdk/bw2/dsprot_port.h -- the game's checksum of a DS Protect stub, over
 * the stub's bytes.
 *
 * Before the game calls a DS Protect stub it adds up the stub's first 37
 * words and calls it only if they are what it expects
 * (pokebw2's dsprot.h, DSPROT_CHECKED_CALL and DSPROT_CHECKED_RUN, and the
 * same loop written out in game_system.c and event_battle.c).  It reads the
 * words through the function's address.  In the port a function's address
 * is the host function's, so tools/dsaddr.py includes this header after
 * pokebw2's and has the loops read through bw2_dsprot_code, which gives
 * the stub's bytes in its overlay window (sdk/bw2/dsprot_bw2.c).  The two
 * macros below are pokebw2's with that change, the shifts as the ARM does
 * them (below), and the VBlank counter read through the port's DS memory.
 */

#ifndef BW_PORT_DSPROT_PORT_H
#define BW_PORT_DSPROT_PORT_H

#include "bw2/dsprot_bw2.h"

void *bw_ds_ptr(unsigned int addr);

/*
 * The checksum's shifts as the ARM9 does them.  The loop shifts by 37 down
 * to 1, and `32 - 37` is 0xFFFFFFFB.  An ARM register shift reads the
 * count's low byte and gives 0 from 32 up; C leaves a count past 31
 * undefined, and wasm takes it modulo 32, which rotates instead.  On the
 * DS the first words of the stub drop out of the sum, so the port must
 * drop them too or the stub's bytes never add up to DSPROT_CHECKSUM.
 */
static inline u32 bw2_arm_lsr(u32 v, u32 n)
{
    n &= 0xFFu;
    return n >= 32u ? 0u : v >> n;
}

static inline u32 bw2_arm_lsl(u32 v, u32 n)
{
    n &= 0xFFu;
    return n >= 32u ? 0u : v << n;
}

#undef DSPROT_CHECKED_CALL
#define DSPROT_CHECKED_CALL(func, nop, tamper, arg0, arg1)                                   \
    {                                                                                        \
        u32 index = *(u32 *)bw_ds_ptr(HW_VBLANK_COUNT_BUF) & 1;                              \
        u32 tamperIndex;                                                                     \
        u32 i;                                                                               \
        u32 checksum;                                                                        \
        const u32 *code;                                                                     \
        DSProt_NopIndex = index;                                                             \
        tamperIndex = index ^ 1;                                                             \
        DSProt_Callbacks[index] = nop;                                                       \
        DSProt_Callbacks[tamperIndex] = tamper;                                              \
        code = (const u32 *)bw2_dsprot_code(#func);                                          \
        for (i = 0x25, checksum = 0; i != 0; i--) {                                          \
            checksum ^= bw2_arm_lsr(*code, i) | bw2_arm_lsl(*code, 32 - i);                                  \
            code++;                                                                          \
        }                                                                                    \
        if (checksum == DSPROT_CHECKSUM) {                                                   \
            func(arg0, arg1);                                                                \
        } else {                                                                             \
            DSProt_Callbacks[tamperIndex](arg0, arg1);                                       \
        }                                                                                    \
    }

#undef DSPROT_CHECKED_RUN
#define DSPROT_CHECKED_RUN(ret, func, tamper, callback, arg0, arg1)                          \
    {                                                                                        \
        u32 i;                                                                               \
        u32 checksum;                                                                        \
        const u32 *code = (const u32 *)bw2_dsprot_code(#func);                               \
        for (i = 0x25, checksum = 0; i != 0; i--) {                                          \
            checksum ^= bw2_arm_lsr(*code, i) | bw2_arm_lsl(*code, 32 - i);                                  \
            code++;                                                                          \
        }                                                                                    \
        if (checksum == DSPROT_CHECKSUM) {                                                   \
            ret = func(callback, arg0, arg1);                                                \
        } else {                                                                             \
            ret = tamper(NULL, NULL);                                                        \
        }                                                                                    \
    }

#endif /* BW_PORT_DSPROT_PORT_H */
