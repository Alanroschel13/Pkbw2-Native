/*
 * tests/test_armint.c -- sdk/armint.c on hand-assembled ARM.
 *
 *   cc -std=c99 -Wall -Wextra -Werror -Isdk tests/test_armint.c sdk/armint.c
 *
 * Every expected value is worked out from the ARM architecture manual's
 * definition of the instruction, not from another emulator.
 */

#include <stdio.h>
#include <string.h>

#include "armint.h"

#define BASE   0x02000000u
#define SIZE   0x10000u
#define FAR    0x0F000000u     /* the address the test bus claims */

static u8  g_mem[SIZE];
static int g_failures;
static int g_calls;

#define CHECK(cond, what) do { \
    if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, what); g_failures++; } \
} while (0)

static u32 bus_read(ArmInt *c, u32 addr, int size)
{
    u32 off = addr - BASE, v = 0;
    int i;
    (void)c;
    if (off >= SIZE) {
        return 0;
    }
    for (i = 0; i < size; i++) {
        v |= (u32)g_mem[off + (u32)i] << (8 * i);
    }
    return v;
}

static void bus_write(ArmInt *c, u32 addr, u32 v, int size)
{
    u32 off = addr - BASE;
    int i;
    (void)c;
    if (off >= SIZE) {
        return;
    }
    for (i = 0; i < size; i++) {
        g_mem[off + (u32)i] = (u8)(v >> (8 * i));
    }
}

/* The far address stands for a host function that doubles r0. */
static int bus_call(ArmInt *c, u32 target)
{
    if (target != FAR) {
        return 0;
    }
    g_calls++;
    c->r[0] *= 2u;
    return 1;
}

static const ArmIntBus k_bus = { bus_read, bus_write, bus_call, NULL, NULL };

static void put(u32 addr, const u32 *words, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        bus_write(NULL, addr + 4u * (u32)i, words[i], 4);
    }
}

static int run(ArmInt *c, u32 entry)
{
    c->bus = &k_bus;
    c->r[13] = BASE + SIZE - 0x100u;
    c->r[14] = ARMINT_RETURN;
    c->max_steps = 100000;
    return armint_run(c, entry);
}

static void test_loop(void)
{
    static const u32 code[] = {
        0xE3A00000u,    /* mov r0, #0          */
        0xE3A0100Au,    /* mov r1, #10         */
        0xE0800001u,    /* add r0, r0, r1      */
        0xE2511001u,    /* subs r1, r1, #1     */
        0x1AFFFFFCu,    /* bne (add)           */
        0xE12FFF1Eu,    /* bx lr               */
    };
    ArmInt c;
    memset(&c, 0, sizeof c);
    put(BASE, code, 6);
    CHECK(run(&c, BASE) == ARMINT_OK, "loop runs");
    CHECK(c.r[0] == 55u, "sum 10..1 is 55");
    CHECK(c.r[1] == 0u && c.z == 1u, "counter ends at zero, Z set");
}

static void test_call_and_stack(void)
{
    static const u32 code[] = {
        0xE92D4010u,    /* 00 stmdb sp!, {r4, lr} */
        0xE3A04007u,    /* 04 mov r4, #7          */
        0xEB000004u,    /* 08 bl 0x20             */
        0xE0800004u,    /* 0C add r0, r0, r4      */
        0xE8BD8010u,    /* 10 ldmia sp!, {r4, pc} */
    };
    static const u32 callee[] = {
        0xE3A00005u,    /* 20 mov r0, #5 */
        0xE12FFF1Eu,    /* 24 bx lr      */
    };
    ArmInt c;
    u32 sp;
    memset(&c, 0, sizeof c);
    put(BASE + 0x100u, code, 5);
    put(BASE + 0x120u, callee, 2);
    c.r[4] = 0x1234u;
    CHECK(run(&c, BASE + 0x100u) == ARMINT_OK, "call runs");
    sp = BASE + SIZE - 0x100u;
    CHECK(c.r[0] == 12u, "5 + 7");
    CHECK(c.r[4] == 0x1234u, "r4 restored by ldm");
    CHECK(c.r[13] == sp, "stack balanced");
}

static void test_call_out(void)
{
    static const u32 code[] = {
        0xE3A0340Fu,    /* mov r3, #0x0F000000 */
        0xE3A00015u,    /* mov r0, #21         */
        0xE92D4000u,    /* stmdb sp!, {lr}     */
        0xE12FFF33u,    /* blx r3              */
        0xE2800001u,    /* add r0, r0, #1      */
        0xE8BD8000u,    /* ldmia sp!, {pc}     */
    };
    ArmInt c;
    memset(&c, 0, sizeof c);
    g_calls = 0;
    put(BASE + 0x200u, code, 6);
    CHECK(run(&c, BASE + 0x200u) == ARMINT_OK, "call-out runs");
    CHECK(g_calls == 1, "the host function ran once");
    CHECK(c.r[0] == 43u, "21 doubled, plus 1");
}

static void test_loads(void)
{
    static const u32 code[] = {
        0xE5910001u,    /* ldr r0, [r1, #1]   */
        0xE1D120B2u,    /* ldrh r2, [r1, #2]  */
        0xE1D130F0u,    /* ldrsh r3, [r1]     */
        0xE1D140D3u,    /* ldrsb r4, [r1, #3] */
        0xE5D15002u,    /* ldrb r5, [r1, #2]  */
        0xE12FFF1Eu,    /* bx lr              */
    };
    ArmInt c;
    memset(&c, 0, sizeof c);
    bus_write(NULL, BASE + 0x400u, 0x91223344u, 4);
    put(BASE + 0x300u, code, 6);
    c.r[1] = BASE + 0x400u;
    CHECK(run(&c, BASE + 0x300u) == ARMINT_OK, "loads run");
    CHECK(c.r[0] == 0x44912233u, "unaligned word load rotates");
    CHECK(c.r[2] == 0x9122u, "halfword");
    CHECK(c.r[3] == 0x3344u, "signed halfword, positive");
    CHECK(c.r[4] == 0xFFFFFF91u, "signed byte, negative");
    CHECK(c.r[5] == 0x22u, "byte");
}

static void test_multiply_clz_flags(void)
{
    static const u32 code[] = {
        0xE0810392u,    /* umull r0, r1, r2, r3   */
        0xE16F4F15u,    /* clz r4, r5             */
        0xE1560007u,    /* cmp r6, r7             */
        0x23A08001u,    /* movcs r8, #1           */
        0x33A09001u,    /* movcc r9, #1           */
        0xE1A0A0C6u,    /* mov r10, r6, asr #1    */
        0xE1B0B066u,    /* movs r11, r6, rrx      */
        0xE12FFF1Eu,    /* bx lr                  */
    };
    ArmInt c;
    memset(&c, 0, sizeof c);
    put(BASE + 0x500u, code, 8);
    c.r[2] = 0xFFFFFFFFu;
    c.r[3] = 2u;
    c.r[5] = 0x00010000u;
    c.r[6] = 0x80000001u;
    c.r[7] = 0x80000002u;
    CHECK(run(&c, BASE + 0x500u) == ARMINT_OK, "arith runs");
    CHECK(c.r[0] == 0xFFFFFFFEu && c.r[1] == 1u, "umull 0xFFFFFFFF * 2");
    CHECK(c.r[4] == 15u, "clz of bit 16");
    CHECK(c.r[8] == 0u && c.r[9] == 1u, "cmp of a smaller value clears C");
    CHECK(c.r[10] == 0xC0000000u, "asr keeps the sign");
    /* rrx of 0x80000001 with C clear (the cmp borrowed): 0x40000000, C=1 */
    CHECK(c.r[11] == 0x40000000u && c.c == 1u, "rrx shifts C in, bit 0 out");
}

static void test_pc_reads_and_errors(void)
{
    static const u32 code[] = {
        0xE18FC00Fu,    /* orr ip, pc, pc */
        0xE12FFF1Eu,    /* bx lr          */
    };
    static const u32 udf[] = { 0xE7F000F0u };
    static const u32 thumb[] = { 0xE3A00001u, 0xE2800C02u, 0xE2800402u, 0xE12FFF10u };
    ArmInt c;
    memset(&c, 0, sizeof c);
    put(BASE + 0x600u, code, 2);
    CHECK(run(&c, BASE + 0x600u) == ARMINT_OK, "pc read runs");
    CHECK(c.r[12] == BASE + 0x608u, "pc reads as the address plus 8");

    memset(&c, 0, sizeof c);
    put(BASE + 0x700u, udf, 1);
    CHECK(run(&c, BASE + 0x700u) == ARMINT_ERR_UNDEFINED, "udf is undefined");
    CHECK(c.error_pc == BASE + 0x700u, "the error names the instruction");

    /* r0 = 0x02000201 (Thumb bit set), bx r0: nobody claims it */
    memset(&c, 0, sizeof c);
    put(BASE + 0x800u, thumb, 4);
    CHECK(run(&c, BASE + 0x800u) == ARMINT_ERR_THUMB, "unclaimed Thumb stops the run");
}

static void test_ldm_base_in_list(void)
{
    static const u32 code[] = {
        0xE8B00003u,    /* ldmia r0!, {r0, r1}: base first, written back */
        0xE8B2000Cu,    /* ldmia r2!, {r2, r3}: same with r2             */
        0xE8B40030u,    /* ldmia r4!, {r4, r5}... base first again        */
        0xE8B70081u,    /* ldmia r7!, {r0, r7}: base last, loaded word    */
        0xE12FFF1Eu,
    };
    ArmInt c;
    memset(&c, 0, sizeof c);
    bus_write(NULL, BASE + 0xB00u, 0x11111111u, 4);
    bus_write(NULL, BASE + 0xB04u, 0x22222222u, 4);
    put(BASE + 0xA00u, code, 5);
    c.r[0] = BASE + 0xB00u;
    c.r[2] = BASE + 0xB00u;
    c.r[4] = BASE + 0xB00u;
    c.r[7] = BASE + 0xB00u;
    CHECK(run(&c, BASE + 0xA00u) == ARMINT_OK, "ldm runs");
    CHECK(c.r[2] == BASE + 0xB08u && c.r[3] == 0x22222222u, "base first: written back");
    CHECK(c.r[7] == 0x22222222u && c.r[0] == 0x11111111u, "base last: the loaded word");
}

static void test_step_budget(void)
{
    static const u32 code[] = { 0xEAFFFFFEu };  /* b . */
    ArmInt c;
    memset(&c, 0, sizeof c);
    put(BASE + 0x900u, code, 1);
    CHECK(run(&c, BASE + 0x900u) == ARMINT_ERR_STEPS, "an endless loop hits the budget");
}

int main(void)
{
    test_loop();
    test_call_and_stack();
    test_call_out();
    test_loads();
    test_multiply_clz_flags();
    test_pc_reads_and_errors();
    test_ldm_base_in_list();
    test_step_budget();
    if (g_failures) {
        printf("test_armint: %d failure(s)\n", g_failures);
        return 1;
    }
    printf("test_armint: ok\n");
    return 0;
}
