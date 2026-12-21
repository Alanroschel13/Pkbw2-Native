/*
 * sdk/bw2/pxi_bw2.c -- Black 2's PXI_SetFifoRecvCallback on the port's table.
 *
 * sdk/pxi.c replaces PXI_InitFifo and PXIi_HandlerRecvFifoNotEmpty, which
 * read the callbacks from its FifoRecvCallbackTable (global in Black, at
 * 0x021513A8). pokebw2's lib/nitro/src/pxi/pxi_fifo.c keeps that table
 * `static` in its unit, so its PXI_SetFifoRecvCallback would fill a table
 * nothing reads: PM_Init's callback would go unseen, the ARM7's answers
 * would come back with the error bit, and PMi_WaitBusy would spin forever.
 * This file is one of the port's sources (tools/bw2_platform.txt), so the
 * unit's own definition is cut (tools/gamecut.py) and this one runs.
 */

#include <stdint.h>

#include "pxi.h"

/* OSSystemWork's pxiHandleChecker[0] (nitro/os.h: HW_MAIN_MEM_SHARED_WORK +
 * 0x388), one bit for each tag the ARM9 has a callback for */
#define BW2_PXI_HANDLE_CHECKER_ARM9 0x02FFFF88u

/* sdk/pxi.c's types for its table and the interrupt calls */
typedef void (*BwPxiArm9Callback)(int tag, u32 data, int err);
extern BwPxiArm9Callback FifoRecvCallbackTable[BW_PXI_TAGS];
extern u32 OS_DisableInterrupts(void);
extern u32 OS_RestoreInterrupts(u32 state);

void PXI_SetFifoRecvCallback(int fifoTag, BwPxiArm9Callback callback)
{
    volatile u32 *checker = (volatile u32 *)(uintptr_t)BW2_PXI_HANDLE_CHECKER_ARM9;
    u32 enabled = OS_DisableInterrupts();

    FifoRecvCallbackTable[fifoTag] = callback;
    if (callback != 0) {
        *checker |= 1u << fifoTag;
    } else {
        *checker &= ~(1u << fifoTag);
    }
    (void)OS_RestoreInterrupts(enabled);
}
