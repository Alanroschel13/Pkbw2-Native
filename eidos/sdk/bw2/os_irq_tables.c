/*
 * sdk/bw2/os_irq_tables.c -- Black 2's storage for the interrupt tables.
 *
 * pokebw2's units name the two tables (os_irqTable.c; b2_us has OS_IRQTable
 * at DTCM 0x02FE0020 and OSi_IrqCallbackInfo at 0x0214C178), and its
 * OS_SetIrqFunction and OSi_Enter*Callback, which the boot keeps, write them.
 * This file defines them under those names: the boot's plan reads it as a
 * shim (cmake/bw2.cmake), so the copy of os_irqTable.c declares them extern
 * (tools/bootlink.py, data cut), and sdk/os.h spells the port's g_02FE0020 /
 * g_02150F38 as these names, so sdk/os_interrupt.c dispatches from the same
 * storage the game writes.
 *
 * Black 2 only, and outside sdk/*.c on purpose: Black's generators
 * (tools/armdata.py, tools/bootlink.py) read sdk/*.c with both branches of
 * every #ifdef, and a definition of OSi_IrqCallbackInfo there would stop
 * Black's own units from binding that name to its image address.
 */
#ifndef EIDOS_FAMILY_BW2
#error "sdk/bw2/os_irq_tables.c is for the Black 2 build (EIDOS_FAMILY_BW2)"
#endif

#include "../os.h"

OSIrqFunction     OS_IRQTable[BW_OS_IRQ_TABLE_MAX];
OSIrqCallbackInfo OSi_IrqCallbackInfo[BW_OS_IRQ_CALLBACKS];
