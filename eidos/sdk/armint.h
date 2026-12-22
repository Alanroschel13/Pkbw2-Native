/*
 * sdk/armint.h -- a small ARMv5TE interpreter (ARM state only).
 *
 * Why the port has one.  A few pieces of the game are hand-written ARM that
 * cannot be compiled: they decrypt and re-encrypt their own code in RAM,
 * checksum it, and branch through literals they rewrite (Black 2's DS
 * Protect, overlay 337 and overlay 165).  Their bytes are in the overlay
 * window like the rest of the overlay (sdk/overlay_image.c copies the
 * player's own file there), so the port runs those bytes as the ARM9 would,
 * one instruction at a time.  sdk/bw2/dsprot_bw2.c is the user.
 *
 * The interpreter knows nothing of the DS.  Every load and store goes
 * through the caller's `read` and `write`, and every branch to an address
 * the caller claims (`call_out` returns nonzero) is a call the caller
 * carries out itself: a host function standing for game code, with the
 * arguments in r0-r3 and on the stack as the AAPCS puts them, its result
 * written back to r0 (and r1).  Execution ends when the PC reaches
 * ARMINT_RETURN, the value the caller puts in LR before the first
 * instruction.
 *
 * What it covers: every ARM data-processing, multiply (MUL, MLA, the long
 * forms, the v5TE halfword forms), CLZ, the saturating adds, every load
 * and store form (word, byte, halfword, signed, doubleword, LDM/STM in the
 * four modes, SWP), B, BL, BX, BLX (immediate and register), MRS/MSR of the
 * flags, MRC/MCR (handed to `coproc`), SWI (handed to `swi`).  Thumb state
 * and the banked modes are not: a switch to Thumb that the caller does not
 * claim, or an undefined instruction, stops the run with an error the
 * caller reports.
 */

#ifndef BW_PORT_ARMINT_H
#define BW_PORT_ARMINT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ARMINT_RETURN 0xFFFFFFF0u   /* LR value that ends the run          */

enum {
    ARMINT_OK = 0,
    ARMINT_ERR_UNDEFINED,           /* an instruction it does not run       */
    ARMINT_ERR_THUMB,               /* Thumb code nobody claimed            */
    ARMINT_ERR_STEPS,               /* the step budget ran out              */
    ARMINT_ERR_STOPPED              /* a callback asked to stop             */
};

typedef struct ArmInt ArmInt;

typedef struct ArmIntBus {
    /* size is 1, 2 or 4; addresses are not aligned by the interpreter
     * beyond what the ARM9 does (word loads rotate, see armint.c). */
    u32 (*read)(ArmInt *cpu, u32 addr, int size);
    void (*write)(ArmInt *cpu, u32 addr, u32 value, int size);
    /* A branch with link (BL, BLX) or a plain branch (B, BX, a load into
     * the PC) to `target`, the Thumb bit included.  Nonzero: the callee
     * ran on the host, r0/r1 hold its result, and the interpreter returns
     * to LR (for a branch with link, the instruction after it; for a
     * tail branch, the LR the code had).  Zero: the interpreter goes on
     * at target. */
    int (*call_out)(ArmInt *cpu, u32 target);
    /* MRC (load = 1, *value written) and MCR (load = 0); may be NULL. */
    void (*coproc)(ArmInt *cpu, u32 insn, int load, u32 *value);
    /* SWI with its comment field; may be NULL (then: undefined). */
    int (*swi)(ArmInt *cpu, u32 comment);
} ArmIntBus;

struct ArmInt {
    u32 r[16];
    u32 n, z, c, v, q;              /* flags, each 0 or 1                   */
    const ArmIntBus *bus;
    void *user;
    u64 steps;                      /* instructions run                     */
    u64 max_steps;                  /* 0: no limit                          */
    int error;
    u32 error_pc;
    u32 error_insn;
};

/* Run from `entry` (ARM state) until the PC reaches ARMINT_RETURN.  The
 * caller set r0-r3, SP and LR = ARMINT_RETURN.  Returns ARMINT_OK or an
 * error, with error_pc / error_insn naming the instruction. */
int armint_run(ArmInt *cpu, u32 entry);

/* The text of an error code, in Portuguese, for the debug log. */
const char *armint_error_text(int error);

#ifdef __cplusplus
}
#endif

#endif /* BW_PORT_ARMINT_H */
