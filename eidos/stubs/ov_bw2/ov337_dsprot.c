/*
 * stubs/ov_bw2/ov337_dsprot.c -- overlay 337's DS Protect entry points, run
 * from the overlay's own bytes.
 *
 * pokebw2 keeps these five as mwcc asm (lib/dsprot/src/dsprot_run_multi.c),
 * which the port cannot compile, and the code they reach is encrypted in the
 * overlay.  Each stand-in hands its call to sdk/bw2/dsprot_bw2.c, which runs
 * the function's ARM at its address in the overlay window: the checks run
 * and decide as on the player's console.  Nothing here gives a result.
 */

#include "bw2/dsprot_bw2.h"

void DSProt_Init(void);
void *DSProt_CallRunChecks1(void *arg0, void *arg1);
void *DSProt_CallRunChecks2(void *arg0, void *arg1);
void *DSProt_CallRunChecks3(void *arg0, void *arg1);
void *DSProt_CallRunChecks4(void *arg0, void *arg1);

void DSProt_Init(void)
{
    (void)bw2_dsprot_run(337u, "DSProt_Init", 0, 0, 0);
}

void *DSProt_CallRunChecks1(void *arg0, void *arg1)
{
    return bw2_dsprot_run(337u, "DSProt_CallRunChecks1", 0, arg0, arg1);
}

void *DSProt_CallRunChecks2(void *arg0, void *arg1)
{
    return bw2_dsprot_run(337u, "DSProt_CallRunChecks2", 0, arg0, arg1);
}

void *DSProt_CallRunChecks3(void *arg0, void *arg1)
{
    return bw2_dsprot_run(337u, "DSProt_CallRunChecks3", 0, arg0, arg1);
}

void *DSProt_CallRunChecks4(void *arg0, void *arg1)
{
    return bw2_dsprot_run(337u, "DSProt_CallRunChecks4", 0, arg0, arg1);
}
