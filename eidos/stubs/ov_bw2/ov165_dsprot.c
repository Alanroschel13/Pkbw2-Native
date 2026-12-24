/*
 * stubs/ov_bw2/ov165_dsprot.c -- overlay 165's DS Protect entry points (the
 * party list's), run from the overlay's own bytes.
 *
 * As stubs/ov_bw2/ov337_dsprot.c: pokebw2 keeps them as mwcc asm
 * (lib/dsprot/src/dsprot_run.c), so each stand-in has sdk/bw2/dsprot_bw2.c
 * run the function's ARM at its address in the overlay window.
 */

#include "bw2/dsprot_bw2.h"

void *DSProt_CallRunChecks(Bw2DsprotCallback callback, void *arg0, void *arg1);
void *DSProt_CallCrash(void *arg0, void *arg1);
void DSProt_DecryptRun(void);
void DSProt_DecryptStubCheck(void);
void DSProt_DecryptDispatch(void);
void DSProt_DecryptDetect(void);
void DSProt_DecryptCipher(void);

void *DSProt_CallRunChecks(Bw2DsprotCallback callback, void *arg0, void *arg1)
{
    return bw2_dsprot_run(165u, "DSProt_CallRunChecks", callback, arg0, arg1);
}

void *DSProt_CallCrash(void *arg0, void *arg1)
{
    return bw2_dsprot_run(165u, "DSProt_CallCrash", 0, arg0, arg1);
}

/* The overlay's five static initialisers (its .ctor section): each decrypts
 * a part of the library in place when the overlay is loaded, as
 * FS_StartOverlay runs them on the console. */
void DSProt_DecryptRun(void)
{
    (void)bw2_dsprot_run(165u, "DSProt_DecryptRun", 0, 0, 0);
}

void DSProt_DecryptStubCheck(void)
{
    (void)bw2_dsprot_run(165u, "DSProt_DecryptStubCheck", 0, 0, 0);
}

void DSProt_DecryptDispatch(void)
{
    (void)bw2_dsprot_run(165u, "DSProt_DecryptDispatch", 0, 0, 0);
}

void DSProt_DecryptDetect(void)
{
    (void)bw2_dsprot_run(165u, "DSProt_DecryptDetect", 0, 0, 0);
}

void DSProt_DecryptCipher(void)
{
    (void)bw2_dsprot_run(165u, "DSProt_DecryptCipher", 0, 0, 0);
}
