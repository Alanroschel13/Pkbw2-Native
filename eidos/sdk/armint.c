/*
 * sdk/armint.c -- the ARMv5TE interpreter of sdk/armint.h.
 *
 * Behaviour follows the ARM9 (ARM946E-S) where the architecture leaves a
 * choice: an unaligned word load rotates the word by the low address bits,
 * an unaligned store or halfword access ignores them, a load into the PC
 * (LDR, LDM) changes state by bit 0 as BX does, and reading the PC as an
 * operand gives the instruction's address plus 8 (plus 12 for the register
 * operand of a register-specified shift).
 */

#include "armint.h"

#define BIT(x, n)   (((x) >> (n)) & 1u)

static u32 ror32(u32 v, u32 n)
{
    n &= 31u;
    return n ? (v >> n) | (v << (32u - n)) : v;
}

const char *armint_error_text(int error)
{
    switch (error) {
    case ARMINT_OK:            return "ok";
    case ARMINT_ERR_UNDEFINED: return "instrucao ARM nao suportada";
    case ARMINT_ERR_THUMB:     return "codigo Thumb sem ponte";
    case ARMINT_ERR_STEPS:     return "limite de instrucoes";
    case ARMINT_ERR_STOPPED:   return "parado pela ponte";
    default:                   return "erro desconhecido";
    }
}

static int cond_passes(const ArmInt *c, u32 cond)
{
    switch (cond) {
    case 0x0: return c->z;
    case 0x1: return !c->z;
    case 0x2: return c->c;
    case 0x3: return !c->c;
    case 0x4: return c->n;
    case 0x5: return !c->n;
    case 0x6: return c->v;
    case 0x7: return !c->v;
    case 0x8: return c->c && !c->z;
    case 0x9: return !c->c || c->z;
    case 0xA: return c->n == c->v;
    case 0xB: return c->n != c->v;
    case 0xC: return !c->z && c->n == c->v;
    case 0xD: return c->z || c->n != c->v;
    case 0xE: return 1;
    default:  return 0;
    }
}

static u32 cpsr_value(const ArmInt *c)
{
    /* System mode, ARM state, interrupts as the game runs them. */
    return (c->n << 31) | (c->z << 30) | (c->c << 29) | (c->v << 28)
         | (c->q << 27) | 0x1Fu;
}

static void set_nz(ArmInt *c, u32 v)
{
    c->n = v >> 31;
    c->z = v == 0;
}

static void fail(ArmInt *c, int err, u32 pc, u32 insn)
{
    if (c->error == ARMINT_OK) {
        c->error = err;
        c->error_pc = pc;
        c->error_insn = insn;
    }
}

/* The PC after a branch to `target`.  Returns 0 when the run must go on at
 * c->r[15]; the caller's call_out may claim the target. */
static void branch_to(ArmInt *c, u32 target, u32 pc, u32 insn)
{
    if (target != ARMINT_RETURN && c->bus->call_out != NULL
        && c->bus->call_out(c, target)) {
        c->r[15] = c->r[14];
        return;
    }
    if (target == ARMINT_RETURN) {
        c->r[15] = target;
        return;
    }
    if (target & 1u) {
        fail(c, ARMINT_ERR_THUMB, pc, insn);
        return;
    }
    c->r[15] = target & ~3u;
}

static u32 load32(ArmInt *c, u32 addr)
{
    u32 v = c->bus->read(c, addr & ~3u, 4);
    return ror32(v, (addr & 3u) * 8u);
}

/* The shifter operand of a data-processing instruction; *carry gets the
 * shifter's carry out. */
static u32 shifter(ArmInt *c, u32 insn, u32 pc, u32 *carry)
{
    u32 type, amount, rm;

    *carry = c->c;
    if (BIT(insn, 25)) {
        u32 rot = ((insn >> 8) & 0xFu) * 2u;
        u32 v = ror32(insn & 0xFFu, rot);
        if (rot) {
            *carry = v >> 31;
        }
        return v;
    }
    type = (insn >> 5) & 3u;
    if (BIT(insn, 4)) {
        u32 rmi = insn & 0xFu;
        rm = rmi == 15u ? pc + 12u : c->r[rmi];
        amount = c->r[(insn >> 8) & 0xFu] & 0xFFu;
        if (((insn >> 8) & 0xFu) == 15u) {
            amount = (pc + 12u) & 0xFFu;
        }
        if (amount == 0) {
            return rm;
        }
        switch (type) {
        case 0:
            if (amount < 32u) { *carry = BIT(rm, 32u - amount); return rm << amount; }
            *carry = amount == 32u ? (rm & 1u) : 0;
            return 0;
        case 1:
            if (amount < 32u) { *carry = BIT(rm, amount - 1u); return rm >> amount; }
            *carry = amount == 32u ? rm >> 31 : 0;
            return 0;
        case 2:
            if (amount < 32u) {
                *carry = BIT(rm, amount - 1u);
                return (u32)((s32)rm >> amount);
            }
            *carry = rm >> 31;
            return (rm >> 31) ? 0xFFFFFFFFu : 0;
        default:
            if ((amount & 31u) == 0) { *carry = rm >> 31; return rm; }
            *carry = BIT(rm, (amount & 31u) - 1u);
            return ror32(rm, amount);
        }
    }
    rm = (insn & 0xFu) == 15u ? pc + 8u : c->r[insn & 0xFu];
    amount = (insn >> 7) & 0x1Fu;
    switch (type) {
    case 0:
        if (amount == 0) {
            return rm;
        }
        *carry = BIT(rm, 32u - amount);
        return rm << amount;
    case 1:
        if (amount == 0) { *carry = rm >> 31; return 0; }
        *carry = BIT(rm, amount - 1u);
        return rm >> amount;
    case 2:
        if (amount == 0) {
            *carry = rm >> 31;
            return (rm >> 31) ? 0xFFFFFFFFu : 0;
        }
        *carry = BIT(rm, amount - 1u);
        return (u32)((s32)rm >> amount);
    default:
        if (amount == 0) {             /* RRX */
            *carry = rm & 1u;
            return (c->c << 31) | (rm >> 1);
        }
        *carry = BIT(rm, amount - 1u);
        return ror32(rm, amount);
    }
}

static u32 reg_read(const ArmInt *c, u32 r, u32 pc)
{
    return r == 15u ? pc + 8u : c->r[r];
}

static void data_processing(ArmInt *c, u32 insn, u32 pc)
{
    u32 op = (insn >> 21) & 0xFu;
    u32 s = BIT(insn, 20);
    u32 rd = (insn >> 12) & 0xFu;
    u32 carry;
    u32 b = shifter(c, insn, pc, &carry);
    u32 a = reg_read(c, (insn >> 16) & 0xFu, pc);
    u32 res = 0;
    u64 wide;
    int write = 1, logical = 0;

    if (!BIT(insn, 25) && BIT(insn, 4) && ((insn >> 16) & 0xFu) == 15u) {
        a = pc + 12u;
    }
    switch (op) {
    case 0x0: res = a & b; logical = 1; break;                  /* AND */
    case 0x1: res = a ^ b; logical = 1; break;                  /* EOR */
    case 0x2: case 0xA:                                         /* SUB, CMP */
        res = a - b;
        if (s) { c->c = a >= b; c->v = ((a ^ b) & (a ^ res)) >> 31; }
        write = op == 0x2;
        break;
    case 0x3:                                                   /* RSB */
        res = b - a;
        if (s) { c->c = b >= a; c->v = ((b ^ a) & (b ^ res)) >> 31; }
        break;
    case 0x4: case 0xB:                                         /* ADD, CMN */
        wide = (u64)a + b;
        res = (u32)wide;
        if (s) { c->c = (u32)(wide >> 32); c->v = (~(a ^ b) & (a ^ res)) >> 31; }
        write = op == 0x4;
        break;
    case 0x5:                                                   /* ADC */
        wide = (u64)a + b + c->c;
        res = (u32)wide;
        if (s) { c->c = (u32)(wide >> 32); c->v = (~(a ^ b) & (a ^ res)) >> 31; }
        break;
    case 0x6:                                                   /* SBC */
        wide = (u64)a - b - (1u - c->c);
        res = (u32)wide;
        if (s) {
            c->c = (u64)a >= (u64)b + (1u - c->c);
            c->v = ((a ^ b) & (a ^ res)) >> 31;
        }
        break;
    case 0x7:                                                   /* RSC */
        wide = (u64)b - a - (1u - c->c);
        res = (u32)wide;
        if (s) {
            c->c = (u64)b >= (u64)a + (1u - c->c);
            c->v = ((b ^ a) & (b ^ res)) >> 31;
        }
        break;
    case 0x8: res = a & b; logical = 1; write = 0; break;       /* TST */
    case 0x9: res = a ^ b; logical = 1; write = 0; break;       /* TEQ */
    case 0xC: res = a | b; logical = 1; break;                  /* ORR */
    case 0xD: res = b; logical = 1; break;                      /* MOV */
    case 0xE: res = a & ~b; logical = 1; break;                 /* BIC */
    default:  res = ~b; logical = 1; break;                     /* MVN */
    }
    if (s) {
        if (rd == 15u && write) {
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);    /* return from exception */
            return;
        }
        set_nz(c, res);
        if (logical) {
            c->c = carry;
        }
    }
    if (write) {
        if (rd == 15u) {
            branch_to(c, res & ~3u, pc, insn);   /* ARMv5: no interworking here */
        } else {
            c->r[rd] = res;
        }
    }
}

static void multiply(ArmInt *c, u32 insn)
{
    u32 rd = (insn >> 16) & 0xFu, rn = (insn >> 12) & 0xFu;
    u32 rs = (insn >> 8) & 0xFu, rm = insn & 0xFu;
    u32 res = c->r[rm] * c->r[rs];

    if (BIT(insn, 21)) {
        res += c->r[rn];
    }
    c->r[rd] = res;
    if (BIT(insn, 20)) {
        set_nz(c, res);
    }
}

static void multiply_long(ArmInt *c, u32 insn)
{
    u32 hi = (insn >> 16) & 0xFu, lo = (insn >> 12) & 0xFu;
    u32 rs = (insn >> 8) & 0xFu, rm = insn & 0xFu;
    u64 res;

    if (BIT(insn, 22)) {
        res = (u64)((s64)(s32)c->r[rm] * (s64)(s32)c->r[rs]);
    } else {
        res = (u64)c->r[rm] * (u64)c->r[rs];
    }
    if (BIT(insn, 21)) {
        res += ((u64)c->r[hi] << 32) | c->r[lo];
    }
    c->r[lo] = (u32)res;
    c->r[hi] = (u32)(res >> 32);
    if (BIT(insn, 20)) {
        c->n = (u32)(res >> 63);
        c->z = res == 0;
    }
}

static s32 sat32(ArmInt *c, s64 v)
{
    if (v > 0x7FFFFFFF) { c->q = 1; return 0x7FFFFFFF; }
    if (v < -0x7FFFFFFF - 1) { c->q = 1; return -0x7FFFFFFF - 1; }
    return (s32)v;
}

static void saturating(ArmInt *c, u32 insn)
{
    u32 op = (insn >> 21) & 3u;
    s32 m = (s32)c->r[insn & 0xFu];
    s32 n = (s32)c->r[(insn >> 16) & 0xFu];

    if (op & 2u) {
        n = sat32(c, (s64)n * 2);
    }
    c->r[(insn >> 12) & 0xFu] = (u32)sat32(c, (op & 1u) ? (s64)m - n : (s64)m + n);
}

static void halfword_multiply(ArmInt *c, u32 insn)
{
    u32 op = (insn >> 21) & 3u;
    u32 rd = (insn >> 16) & 0xFu, rn = (insn >> 12) & 0xFu;
    u32 rs = (insn >> 8) & 0xFu, rm = insn & 0xFu;
    s32 a = (s32)(s16)(BIT(insn, 5) ? c->r[rm] >> 16 : c->r[rm]);
    s32 b = (s32)(s16)(BIT(insn, 6) ? c->r[rs] >> 16 : c->r[rs]);
    s64 p;

    switch (op) {
    case 0:                                             /* SMLAxy */
        p = (s64)a * b;
        if ((s64)(s32)(p + (s32)c->r[rn]) != p + (s32)c->r[rn]) {
            c->q = 1;
        }
        c->r[rd] = (u32)(s32)(p + (s32)c->r[rn]);
        break;
    case 1:                                             /* SMLAWy, SMULWy */
        p = ((s64)(s32)c->r[rm] * b) >> 16;
        if (!BIT(insn, 5)) {
            s64 sum = p + (s32)c->r[rn];
            if ((s64)(s32)sum != sum) {
                c->q = 1;
            }
            c->r[rd] = (u32)(s32)sum;
        } else {
            c->r[rd] = (u32)(s32)p;
        }
        break;
    case 2: {                                           /* SMLALxy */
        s64 acc = (s64)(((u64)c->r[rd] << 32) | c->r[rn]);
        acc += (s64)a * b;
        c->r[rn] = (u32)acc;
        c->r[rd] = (u32)((u64)acc >> 32);
        break;
    }
    default:                                            /* SMULxy */
        c->r[rd] = (u32)(a * b);
        break;
    }
}

static void halfword_transfer(ArmInt *c, u32 insn, u32 pc)
{
    u32 p = BIT(insn, 24), u = BIT(insn, 23), w = BIT(insn, 21), l = BIT(insn, 20);
    u32 rn = (insn >> 16) & 0xFu, rd = (insn >> 12) & 0xFu;
    u32 sh = (insn >> 5) & 3u;
    u32 off = BIT(insn, 22) ? (((insn >> 4) & 0xF0u) | (insn & 0xFu)) : c->r[insn & 0xFu];
    u32 base = reg_read(c, rn, pc);
    u32 addr = p ? (u ? base + off : base - off) : base;
    u32 next = u ? base + off : base - off;

    if (l) {
        u32 v;
        if (sh == 1u) {
            v = c->bus->read(c, addr & ~1u, 2);
        } else if (sh == 2u) {
            v = (u32)(s32)(s8)c->bus->read(c, addr, 1);
        } else {
            v = (u32)(s32)(s16)c->bus->read(c, addr & ~1u, 2);
        }
        if (!p || w) {
            c->r[rn] = next;
        }
        if (rd == 15u) {
            branch_to(c, v, pc, insn);
        } else {
            c->r[rd] = v;
        }
        return;
    }
    if (sh == 1u) {                                     /* STRH */
        c->bus->write(c, addr & ~1u, reg_read(c, rd, pc) + (rd == 15u ? 4u : 0u), 2);
    } else if (sh == 2u) {                              /* LDRD */
        if (rd & 1u) {
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
            return;
        }
        c->r[rd] = c->bus->read(c, addr & ~3u, 4);
        c->r[rd + 1u] = c->bus->read(c, (addr & ~3u) + 4u, 4);
    } else {                                            /* STRD */
        if (rd & 1u) {
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
            return;
        }
        c->bus->write(c, addr & ~3u, c->r[rd], 4);
        c->bus->write(c, (addr & ~3u) + 4u, c->r[rd + 1u], 4);
    }
    if (!p || w) {
        c->r[rn] = next;
    }
}

static void single_transfer(ArmInt *c, u32 insn, u32 pc)
{
    u32 p = BIT(insn, 24), u = BIT(insn, 23), byte = BIT(insn, 22);
    u32 w = BIT(insn, 21), l = BIT(insn, 20);
    u32 rn = (insn >> 16) & 0xFu, rd = (insn >> 12) & 0xFu;
    u32 off, base, addr, next;

    if (BIT(insn, 25)) {
        u32 carry;
        off = shifter(c, insn & ~(1u << 25) & ~(1u << 4), pc, &carry);
    } else {
        off = insn & 0xFFFu;
    }
    base = reg_read(c, rn, pc);
    addr = p ? (u ? base + off : base - off) : base;
    next = u ? base + off : base - off;
    if (l) {
        u32 v = byte ? c->bus->read(c, addr, 1) : load32(c, addr);
        if (!p || w) {
            c->r[rn] = next;
        }
        if (rd == 15u) {
            branch_to(c, v, pc, insn);
        } else {
            c->r[rd] = v;
        }
        return;
    }
    {
        u32 v = rd == 15u ? pc + 12u : c->r[rd];
        if (byte) {
            c->bus->write(c, addr, v & 0xFFu, 1);
        } else {
            c->bus->write(c, addr & ~3u, v, 4);
        }
    }
    if (!p || w) {
        c->r[rn] = next;
    }
}

static void block_transfer(ArmInt *c, u32 insn, u32 pc)
{
    u32 p = BIT(insn, 24), u = BIT(insn, 23), w = BIT(insn, 21), l = BIT(insn, 20);
    u32 rn = (insn >> 16) & 0xFu;
    u32 list = insn & 0xFFFFu;
    u32 count = 0, i, addr, base = c->r[rn], end;
    int load_pc = 0;
    u32 pc_value = 0;

    for (i = 0; i < 16u; i++) {
        count += BIT(list, i);
    }
    if (count == 0) {
        fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
        return;
    }
    if (u) {
        addr = p ? base + 4u : base;
        end = base + 4u * count;
    } else {
        addr = p ? base - 4u * count : base - 4u * count + 4u;
        end = base - 4u * count;
    }
    for (i = 0; i < 16u; i++) {
        if (!BIT(list, i)) {
            continue;
        }
        if (l) {
            u32 v = c->bus->read(c, addr & ~3u, 4);
            if (i == 15u) {
                load_pc = 1;
                pc_value = v;
            } else {
                c->r[i] = v;
            }
        } else {
            u32 v = i == 15u ? pc + 12u : c->r[i];
            c->bus->write(c, addr & ~3u, v, 4);
        }
        addr += 4u;
    }
    /* A load with the base in the list: the ARM946E-S (ARMv5) writes back
     * when the base is the only register or not the last one listed, and
     * keeps the loaded word when it is the last. */
    if (w && (!(l && BIT(list, rn)) || list == (1u << rn) || (list >> rn) > 1u)) {
        c->r[rn] = end;
    }
    if (load_pc) {
        branch_to(c, pc_value, pc, insn);
    }
}

static void step(ArmInt *c)
{
    u32 pc = c->r[15];
    u32 insn = c->bus->read(c, pc, 4);
    u32 cond = insn >> 28;

    c->r[15] = pc + 4u;
    c->steps++;

    if (cond == 0xFu) {
        if ((insn & 0x0E000000u) == 0x0A000000u) {          /* BLX immediate */
            s32 off = (s32)(insn << 8) >> 6;
            u32 target = pc + 8u + (u32)off + (BIT(insn, 24) << 1);
            c->r[14] = pc + 4u;
            branch_to(c, target | 1u, pc, insn);
            return;
        }
        if ((insn & 0x0D70F000u) == 0x0550F000u) {          /* PLD */
            return;
        }
        fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
        return;
    }
    if (!cond_passes(c, cond)) {
        return;
    }
    switch ((insn >> 25) & 7u) {
    case 0:
        if ((insn & 0x0FFFFFF0u) == 0x012FFF10u) {          /* BX */
            branch_to(c, c->r[insn & 0xFu], pc, insn);
            return;
        }
        if ((insn & 0x0FFFFFF0u) == 0x012FFF30u) {          /* BLX register */
            u32 target = c->r[insn & 0xFu];
            c->r[14] = pc + 4u;
            branch_to(c, target, pc, insn);
            return;
        }
        if ((insn & 0x0FFF0FF0u) == 0x016F0F10u) {          /* CLZ */
            u32 v = c->r[insn & 0xFu], n = 0;
            while (n < 32u && !(v & 0x80000000u)) {
                v <<= 1;
                n++;
            }
            c->r[(insn >> 12) & 0xFu] = n;
            return;
        }
        if ((insn & 0x0F900FF0u) == 0x01000050u) {
            saturating(c, insn);
            return;
        }
        if ((insn & 0x0F900090u) == 0x01000080u) {
            halfword_multiply(c, insn);
            return;
        }
        if ((insn & 0x0FC000F0u) == 0x00000090u) {
            multiply(c, insn);
            return;
        }
        if ((insn & 0x0F8000F0u) == 0x00800090u) {
            multiply_long(c, insn);
            return;
        }
        if ((insn & 0x0FB00FF0u) == 0x01000090u) {          /* SWP, SWPB */
            u32 addr = c->r[(insn >> 16) & 0xFu];
            u32 v;
            if (BIT(insn, 22)) {
                v = c->bus->read(c, addr, 1);
                c->bus->write(c, addr, c->r[insn & 0xFu] & 0xFFu, 1);
            } else {
                v = load32(c, addr);
                c->bus->write(c, addr & ~3u, c->r[insn & 0xFu], 4);
            }
            c->r[(insn >> 12) & 0xFu] = v;
            return;
        }
        if ((insn & 0x0E000090u) == 0x00000090u && (insn & 0x60u) != 0) {
            halfword_transfer(c, insn, pc);
            return;
        }
        if ((insn & 0x0FBF0FFFu) == 0x010F0000u) {          /* MRS */
            c->r[(insn >> 12) & 0xFu] = cpsr_value(c);
            return;
        }
        if ((insn & 0x0FB0FFF0u) == 0x0120F000u) {          /* MSR register */
            u32 v = c->r[insn & 0xFu];
            if (BIT(insn, 19) && !BIT(insn, 22)) {
                c->n = v >> 31; c->z = BIT(v, 30); c->c = BIT(v, 29);
                c->v = BIT(v, 28); c->q = BIT(v, 27);
            }
            return;
        }
        if ((insn & 0x01900000u) == 0x01000000u) {          /* misc space */
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
            return;
        }
        data_processing(c, insn, pc);
        return;
    case 1:
        if ((insn & 0x0FB0F000u) == 0x0320F000u) {          /* MSR immediate */
            u32 v = ror32(insn & 0xFFu, ((insn >> 8) & 0xFu) * 2u);
            if (BIT(insn, 19) && !BIT(insn, 22)) {
                c->n = v >> 31; c->z = BIT(v, 30); c->c = BIT(v, 29);
                c->v = BIT(v, 28); c->q = BIT(v, 27);
            }
            return;
        }
        if ((insn & 0x01900000u) == 0x01000000u) {
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
            return;
        }
        data_processing(c, insn, pc);
        return;
    case 2:
        single_transfer(c, insn, pc);
        return;
    case 3:
        if (BIT(insn, 4)) {
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
            return;
        }
        single_transfer(c, insn, pc);
        return;
    case 4:
        if (BIT(insn, 22) && BIT(insn, 15) && BIT(insn, 20)) {
            fail(c, ARMINT_ERR_UNDEFINED, pc, insn);   /* LDM with SPSR copy */
            return;
        }
        block_transfer(c, insn, pc);
        return;
    case 5: {
        s32 off = (s32)(insn << 8) >> 6;
        u32 target = pc + 8u + (u32)off;
        if (BIT(insn, 24)) {
            c->r[14] = pc + 4u;
        }
        branch_to(c, target, pc, insn);
        return;
    }
    case 6:
        fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
        return;
    default:
        if (BIT(insn, 24)) {
            if (c->bus->swi == NULL || !c->bus->swi(c, insn & 0xFFFFFFu)) {
                fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
            }
            return;
        }
        if (BIT(insn, 4) && c->bus->coproc != NULL) {
            u32 rd = (insn >> 12) & 0xFu;
            if (BIT(insn, 20)) {
                u32 v = 0;
                c->bus->coproc(c, insn, 1, &v);
                if (rd == 15u) {
                    c->n = v >> 31; c->z = BIT(v, 30); c->c = BIT(v, 29); c->v = BIT(v, 28);
                } else {
                    c->r[rd] = v;
                }
            } else {
                u32 v = c->r[rd];
                c->bus->coproc(c, insn, 0, &v);
            }
            return;
        }
        fail(c, ARMINT_ERR_UNDEFINED, pc, insn);
        return;
    }
}

int armint_run(ArmInt *cpu, u32 entry)
{
    cpu->error = ARMINT_OK;
    cpu->r[15] = entry & ~3u;
    if (entry & 1u) {
        fail(cpu, ARMINT_ERR_THUMB, entry, 0);
        return cpu->error;
    }
    while (cpu->r[15] != ARMINT_RETURN) {
        if (cpu->max_steps != 0 && cpu->steps >= cpu->max_steps) {
            fail(cpu, ARMINT_ERR_STEPS, cpu->r[15], 0);
        }
        if (cpu->error != ARMINT_OK) {
            break;
        }
        step(cpu);
    }
    return cpu->error;
}
