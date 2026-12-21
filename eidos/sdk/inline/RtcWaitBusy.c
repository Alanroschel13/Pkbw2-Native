/*
 * sdk/inline/RtcWaitBusy.c -- RtcWaitBusy, kept inside pokebw2's
 * lib/nitro/src/rtc/rtc_api.c (tools/gamecut.py, inline_definition).
 *
 * In pokebw2 the function is a `static asm` that spins on the unit's own
 * static rtcWork.lock, so a definition in another unit (sdk/asm/
 * func_02088ED4.c, which Black reaches through the .bss symbol g_02151428)
 * cannot see the word.  The copy of rtc_api.c the port compiles keeps the
 * function with this C body instead: it reads the same field of the same
 * object, wherever the host puts it.
 *
 * The lock is cleared when the ARM7's PXI reply arrives; on the host that
 * clear comes from another thread or from the PXI layer, so the loop reads
 * the word through a volatile lvalue on every pass, as the asm reloads it.
 *
 * Not compiled on its own: sdk/inline/ is outside the build's sdk/*.c glob.
 * The block below is the mwcc body this replaces, word for word.
 */
#if 0
    ldr ip, =rtcWork.lock
@loop:
    ldr r0, [ip]
    cmp r0, #1
    beq @loop
    bx lr
#endif
static void RtcWaitBusy(void) {
    while (*(volatile u32 *)&rtcWork.lock == 1u) {
    }
}
