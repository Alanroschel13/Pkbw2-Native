/*
 * sdk/bw2/game_off.c -- what the Black 2 link names and nothing else
 * defines (docs/port-bw2.md, "O executável do Black 2").
 *
 *   the BIOS calls       SVC_CpuSet, SVC_GetCRC16, SVC_WaitByLoop: the BIOS's
 *                        behaviour, as sdk/asm does for Black
 *   the ARM runtime      _u32_div_f (quotient low, remainder high, the two
 *                        registers it returns in), __memcpy,
 *                        MATH_CountLeadingZerosFunc, OsCountZeroBits
 *   TWL-only libraries   camera, DSP, the new wireless, photo signatures,
 *                        SNDEX, the TWL autoload: Black 2 calls them only
 *                        when OS_IsRunOnTwl is true, which the port never is.
 *                        Each one panics with its name if reached.
 *   GameSpy's RSA/hash   the units the link excludes (pokebw2's asm):
 *                        panics, the online play is not ported
 *   DS Protect's data    DSProt_NopIndex and DSProt_Callbacks, the storage
 *                        the game's DSPROT_CHECKED_CALL writes
 *   a guarded divide     ScrollBar_GetPosition (system/ui/ui_scroll_bar.c)
 *                        with the DS's result for a list with nothing to
 *                        scroll, where the host's divide traps
 *   two ARM9 slots       tools/ovlink.py renames two overlay calls to
 *                        declared ARM9 slots the boot link does not emit:
 *                        forwarders to the functions themselves
 */

#include <stdint.h>
#include <string.h>

#include "port.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

/* ---- the BIOS ---- */

void SVC_CpuSet(const void *srcp, void *destp, u32 dmaCntData)
{
    const u8 *src = (const u8 *)srcp;
    u8 *dst = (u8 *)destp;
    u32 count = dmaCntData & 0x001FFFFFu;
    size_t unit = (dmaCntData & (1u << 26)) != 0 ? 4u : 2u;
    u32 i;

    if ((dmaCntData & (1u << 24)) != 0) {
        u8 fill[4];

        memcpy(fill, src, unit);
        for (i = 0; i < count; i++) {
            memcpy(dst, fill, unit);
            dst += unit;
        }
    } else {
        for (i = 0; i < count; i++) {
            memmove(dst, src, unit);
            src += unit;
            dst += unit;
        }
    }
}

/* The BIOS's CRC-16, its own loop (GBATEK, "BIOS GetCRC16"): over the
 * bytes, the length in halfwords. */
u16 SVC_GetCRC16(u32 start, const void *data, u32 length)
{
    static const u16 val[8] = {
        0xC0C1, 0xC181, 0xC301, 0xC601, 0xCC01, 0xD801, 0xF001, 0xA001,
    };
    const u8 *p = (const u8 *)data;
    u32 crc = start & 0xFFFFu;
    u32 i, j;

    for (i = 0; i < (length & ~1u); i++) {
        crc ^= p[i];
        for (j = 0; j < 8; j++) {
            u32 carry = crc & 1u;
            crc >>= 1;
            if (carry) {
                crc ^= (u32)val[j] << (7 - j);
            }
        }
    }
    return (u16)crc;
}

void SVC_WaitByLoop(u32 cycles)
{
    (void)cycles;            /* the host's time passes at the halt hook */
}

/* ---- the ARM runtime ---- */

u64 _u32_div_f(u32 dividend, u32 divisor)
{
    if (divisor == 0) {
        /* the DS runtime's _div_by_zero_check: the dividend, remainder 0
         * (sdk/asm/s32_div_f.c) */
        return (u64)dividend;
    }
    return (u64)(dividend / divisor) | ((u64)(dividend % divisor) << 32);
}

void *__memcpy(void *dst, const void *src, size_t n)
{
    return memcpy(dst, src, n);
}

u32 MATH_CountLeadingZerosFunc(u32 x)
{
    return x == 0 ? 32u : (u32)__builtin_clz(x);
}

/* OSi_CountLeadingZeros under Black 2's own name (the CLZ instruction,
 * os_vramExclusive.c's lock): the start menu's VRAM banks reach it. */
u32 OsCountZeroBits(u32 x)
{
    return x == 0 ? 32u : (u32)__builtin_clz(x);
}

/* ---- what only a TWL (DSi) runs, and what the port does not ---- */

#define BW2_OFF(name, why) \
    void name(void); \
    void name(void) { bw_panic(#name " reached", 0, why); }

#define TWL(name) BW2_OFF(name, "a TWL-only library: the port is never a DSi")
TWL(CAMERA_ClearBufferCore) TWL(CAMERA_EndCore) TWL(CAMERA_GetBytesAtOnceCore)
TWL(CAMERA_GetMaxLinesRoundCore) TWL(CAMERA_I2CActivateCore) TWL(CAMERA_I2CAutoExposureCore)
TWL(CAMERA_I2CAutoWhiteBalanceCore) TWL(CAMERA_I2CEffectExCore) TWL(CAMERA_I2CInitCore)
TWL(CAMERA_I2CSizeExCore) TWL(CAMERA_InitCore) TWL(CAMERA_IsBusyCore)
TWL(CAMERA_SetBufferErrorCallbackCore) TWL(CAMERA_SetOutputFormatCore)
TWL(CAMERA_SetRebootCallbackCore) TWL(CAMERA_SetTransferLinesCore) TWL(CAMERA_SetTrimmingCore)
TWL(CAMERA_SetVsyncCallbackCore) TWL(CAMERA_SizeToHeightCore) TWL(CAMERA_SizeToWidthCore)
TWL(CAMERA_StartCaptureCore) TWL(CAMERA_StopCaptureCore) TWL(CAMERA_StopCore)
TWL(DSPi_IsShutterSoundPlayingCore) TWL(DSPi_LoadG711Core) TWL(DSPi_LoadGraphicsCore)
TWL(DSPi_OpenStaticComponentG711Core) TWL(DSPi_OpenStaticComponentGraphicsCore)
TWL(DSPi_PlayShutterSoundCore) TWL(DSPi_ScalingCore) TWL(DSPi_StopSoundCore)
TWL(DSPi_UnloadG711Core) TWL(DSPi_UnloadGraphicsCore)
TWL(WCMi_NwmifBeginSearchAsync) TWL(WCMi_NwmifCleanupAsync) TWL(WCMi_NwmifConnectAsync)
TWL(WCMi_NwmifDisconnectAsync) TWL(WCMi_NwmifGetAllowedChannel) TWL(WCMi_NwmifSetDCFData)
TWL(WCMi_NwmifStartupAsync) TWL(WCMi_NwmifTerminateAsync)
TWL(PhotoSign_Init) TWL(PhotoSign_Sign) TWL(PhotoSign_Verify)
TWL(SNDEXi_Init) TWL(SNDEXi_SetIirFilter) TWL(AutoloadCallback)

/* The IRQ vector's handler: the port's interrupts dispatch in sdk/os_irq.c,
 * so the game only stores this address. */
BW2_OFF(OS_IrqHandler, "the port dispatches interrupts itself (sdk/os_irq.c)")

#define ONLINE(name) BW2_OFF(name, "GameSpy's asm unit: online play is not ported")
ONLINE(gsCryptRSAEncryptBuffer) ONLINE(NewBucketSet) ONLINE(FreeBucketSet) ONLINE(DumpBucketSet)

/* ---- DS Protect's storage ---- */

u32 DSProt_NopIndex;
void *DSProt_Callbacks[2];

/* ---- the two ARM9 slots the boot link does not emit ---- */

void *SaveControl_GetMemoryLink(void *save);
void BattleSetup_SetTrainerRotation(void *setup, void *gameData, void *status, u32 trainerId,
                                    u32 heapId);

void *bw_slot_arm9_020074D8(void *save)
{
    return SaveControl_GetMemoryLink(save);
}

void bw_slot_arm9_02018328(void *setup, void *gameData, void *status, u32 trainerId, u32 heapId)
{
    BattleSetup_SetTrainerRotation(setup, gameData, status, trainerId, heapId);
}

/* ---- a divide the DS survives ---- */

/*
 * ScrollBar_GetPosition, pokebw2's system/ui/ui_scroll_bar.c: the bar's place
 * for a value.  A list with nothing to scroll (the Pokedex with one Pokemon
 * seen) has max 0; the DS's runtime divide gives the dividend there
 * (_div_by_zero_check), the host's traps.  The same guard Black's
 * SCROLLBAR_GetPosFromValue has (docs/aletheia-pin.md, issue #22).
 */
u32 ScrollBar_GetPosition(u32 max, u32 value, u32 top, u32 bottom, u32 barSize)
{
    u32 range = (bottom - top - barSize) << 8;
    u32 product = range * value;

    value = (max != 0u ? product / max : product) >> 8;
    return top + value + barSize / 2;
}
