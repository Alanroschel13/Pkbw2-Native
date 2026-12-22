/*
 * sdk/bw2/asm_bw2.c -- C bodies for the Black 2 asm functions the boot calls.
 *
 * pokebw2 keeps these functions as mwcc asm. tools/gamecut.py cuts them out of
 * their units (and drops a `static`), and tools/bootlink.py would leave a panic
 * stub for each ("asm body"). This file is one of the port's sources for Black 2
 * (tools/bw2_platform.txt), so the names it defines take the stubs' place. Each
 * body does what the asm does, on the DS address space mapped at its own
 * addresses (the wasm32 module).
 *
 * The coprocessor ones have no meaning in the port: the instruction cache
 * holds no stale code, and nothing checks the protection unit's regions.
 * Asm the boot does not reach (the thread context switch, which sdk/os_thread.c
 * replaces, the exception display, TWL's SHA-1 calls, the microphone's busy
 * wait, the alarm handler that sdk/os_alarm.c replaces) keeps its stub, which
 * names it if a run ever gets there.
 */

#include <stdint.h>
#include <stdio.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;

void *bw_ds_ptr(u32 addr);
u8 *bw_vram_bank(int bank, u32 *size_out);

/*
 * A fill of the LCDC window (0x06800000..0x068A3FFF), the banks in A..I
 * order.  GFL_BGSystemInitVRAM maps every bank to the LCDC, clears the
 * window and unmaps them again, all before the frame ends; the port moves
 * a bank's bytes only when it next syncs the registers (sdk/dsmem.c,
 * "VRAM at its own addresses"), so the clear would land on bytes no bank
 * owns and the next screen would show the last one's leftovers (the start
 * menu's garbage layer).  So the fill goes to each bank VRAMCNT puts in
 * the LCDC now, wherever its bytes are kept.  Returns 0 when dest is not
 * in the window.
 */
int bw2_lcdc_fill(u32 value, u32 dest, u32 size);
int bw2_lcdc_fill(u32 value, u32 dest, u32 size)
{
    static const u32 size_of[9] = { 0x20000, 0x20000, 0x20000, 0x20000, 0x10000,
                                    0x4000, 0x4000, 0x8000, 0x4000 };
    static const u32 reg[9] = { 0x04000240u, 0x04000241u, 0x04000242u, 0x04000243u, 0x04000244u,
                                0x04000245u, 0x04000246u, 0x04000248u, 0x04000249u };
    u32 base = 0x06800000u, end, b;

    if (dest < base || dest >= 0x068A4000u || (s32)size <= 0) {
        return 0;
    }
    /* an STM ignores the address's low bits: whole words, from the word
     * dest is in (a fill never runs past a bank's last word) */
    dest &= ~3u;
    end = dest + ((size + 3u) & ~3u);
    for (b = 0; b < 9; b++) {
        u32 lo = base, hi = base + size_of[b];
        u8 cnt = *(volatile u8 *)bw_ds_ptr(reg[b]);
        u32 from = dest > lo ? dest : lo, to = end < hi ? end : hi, a;
        u8 *mem;

        base = hi;
        /* enabled, MST 0: the bank is in the LCDC */
        if (from >= to || (cnt & 0x87u) != 0x80u || (mem = bw_vram_bank((int)b, NULL)) == NULL) {
            continue;
        }
        for (a = from; a < to; a += 4) {
            u8 *p = mem + (a - lo);

            p[0] = (u8)value;
            p[1] = (u8)(value >> 8);
            p[2] = (u8)(value >> 16);
            p[3] = (u8)(value >> 24);
        }
    }
    return 1;
}

/* lib/nitro/src/mi/mi_memory.c: 32 bytes a step while a block fits, then one
 * word a step; the compares are signed on DS addresses, as in the asm. */
void MIi_CpuClearFast(u32 value, void *dest, u32 size)
{
    u32 *d = (u32 *)dest;
    u32 off;

    if ((uintptr_t)dest >= 0x06800000u && (uintptr_t)dest < 0x068A4000u
        && bw2_lcdc_fill(value, (u32)(uintptr_t)dest, size)) {
        return;
    }
    for (off = 0; (s32)off < (s32)size; off += 4) {
        d[off / 4] = value;
    }
}

/* lib/nitro/src/mi/mi_memory.c: the difference of the first unequal bytes. */
int MI_CpuComp8(const void *a, const void *b, u32 size)
{
    const u8 *p = (const u8 *)a;
    const u8 *q = (const u8 *)b;
    u32 i;

    for (i = 0; i < size; i++) {
        if (p[i] != q[i]) {
            return (int)p[i] - (int)q[i];
        }
    }
    return 0;
}

/* lib/nitro/src/os/os_reset_itcm.c: a word at a time below the end. */
void OSi_CpuClear32(u32 value, void *dest, u32 size)
{
    MIi_CpuClearFast(value, dest, size);
}

/* lib/nitro/src/os/os_system.c: `static asm void OS_SpinWait(u32 cycles)`, a
 * loop of four CPU cycles a turn (subs r0, r0, #4; bhs; bx lr).  The host has
 * no timing to honour, so the call returns at once, as Black's
 * OS_SpinWaitCpuCycles does (sdk/asm/func_020879F8.c). */
void OS_SpinWait(u32 cycles);
void OS_SpinWait(u32 cycles)
{
    (void)cycles;
}

/* lib/nitro/src/os/os_cache.c */
void IC_InvalidateAll(void)
{
}

void IC_InvalidateRange(void *start, u32 size)
{
    (void)start;
    (void)size;
}

/* lib/nitro/src/os/os_tcm.c: CP15's DTCM region, Black 2's SDK_AUTOLOAD_DTCM_START. */
u32 OS_GetDTCMAddress(void)
{
    return 0x02FE0000u;
}

/* lib/nitro/src/os/os_protectionUnit.c and os_protectionRegion.c */
void OS_EnableProtectionUnit(void)
{
}

void OS_DisableProtectionUnit(void)
{
}

/* written out, not through a macro: tools/bootlink.py reads the definitions
 * from the source text */
static u32 g_region[8];

void OS_SetProtectionRegion0(u32 param)
{
    g_region[0] = param;
}

void OS_SetProtectionRegion1(u32 param)
{
    g_region[1] = param;
}

void OS_SetProtectionRegion2(u32 param)
{
    g_region[2] = param;
}

void OS_SetProtectionRegion3(u32 param)
{
    g_region[3] = param;
}

void OS_SetProtectionRegion4(u32 param)
{
    g_region[4] = param;
}

void OS_SetProtectionRegion5(u32 param)
{
    g_region[5] = param;
}

void OS_SetProtectionRegion6(u32 param)
{
    g_region[6] = param;
}

void OS_SetProtectionRegion7(u32 param)
{
    g_region[7] = param;
}

u32 OS_GetProtectionRegion0(void)
{
    return g_region[0];
}

u32 OS_GetProtectionRegion1(void)
{
    return g_region[1];
}

u32 OS_GetProtectionRegion2(void)
{
    return g_region[2];
}

u32 OS_GetProtectionRegion3(void)
{
    return g_region[3];
}

u32 OS_GetProtectionRegion4(void)
{
    return g_region[4];
}

u32 OS_GetProtectionRegion5(void)
{
    return g_region[5];
}

u32 OS_GetProtectionRegion6(void)
{
    return g_region[6];
}

u32 OS_GetProtectionRegion7(void)
{
    return g_region[7];
}

/* lib/nitro/src/crypto/rc4.c: RC4's output step over length bytes. */
typedef struct BwRc4 {
    u8 i;
    u8 j;
    u8 padd[2];
    u8 s[256];
} BwRc4;

void CRYPTO_RC4Encrypt(void *context, const void *in, u32 length, void *out)
{
    BwRc4 *c = (BwRc4 *)context;
    const u8 *src = (const u8 *)in;
    u8 *dst = (u8 *)out;
    u8 i = c->i;
    u8 j = c->j;
    u32 n;

    for (n = 0; n < length; n++) {
        u8 si, sj;

        i = (u8)(i + 1);
        si = c->s[i];
        j = (u8)(j + si);
        sj = c->s[j];
        c->s[i] = sj;
        c->s[j] = si;
        dst[n] = (u8)(src[n] ^ c->s[(u8)(si + sj)]);
    }
    c->i = i;
    c->j = j;
}

/*
 * src/gfl/archive/archive_arc_tool.c: places the file at the start of member
 * fileId of the NARC open in `file` (plus `offset`) and gives the member's size
 * (or `size` when not 0). The NARC: its header's size at 0x0C, then the
 * FAT block (its size, then the member count at +8 and the members' start and
 * end offsets from +0x0C, 8 bytes each), then the FNT block (its size), then the
 * image block, whose data starts 8 bytes in.
 */
typedef struct FSFile FSFile;
int FS_SeekFile(FSFile *file, s32 offset, int origin);
s32 FS_ReadFile(FSFile *file, void *dst, s32 len);

u32 ArchiveMoveImageTop(FSFile *file, u32 fileId, u32 offset, u32 size)
{
    u32 header = 0, fat_size = 0, fnt_size = 0, image;
    u16 count = 0;
    u32 range[2] = { 0, 0 };
    u8 fat[6];

    FS_SeekFile(file, 0x0C, 0);
    FS_ReadFile(file, &header, 2);
    FS_SeekFile(file, (s32)(header + 4), 0);
    FS_ReadFile(file, fat, 6);
    fat_size = (u32)fat[0] | (u32)fat[1] << 8 | (u32)fat[2] << 16 | (u32)fat[3] << 24;
    count = (u16)(fat[4] | fat[5] << 8);
    if (count <= fileId) {
        fprintf(stderr, "ArchiveMoveImageTop fileCnt=%d, datID=%d\n", (int)count, (int)fileId);
    }
    FS_SeekFile(file, (s32)(header + fat_size + 4), 0);
    FS_ReadFile(file, &fnt_size, 4);
    image = header + fat_size + fnt_size + 8;
    FS_SeekFile(file, (s32)(header + 0x0C + fileId * 8), 0);
    FS_ReadFile(file, range, 8);
    FS_SeekFile(file, (s32)(image + range[0] + offset), 0);
    if (size == 0) {
        size = range[1] - range[0];
    }
    return size;
}

/*
 * lib/nitro/src/math/sha1_block.c: SHA-1's compression of the context's
 * 64-byte block (big-endian words) into its five state words. The context:
 * state[5], then the block (nitro/math.h's MATHSHA1Context).
 */
static u32 bw2_rol(u32 x, int n)
{
    return (x << n) | (x >> (32 - n));
}

void sha1_block(void *context)
{
    u32 *state = (u32 *)context;
    const u8 *block = (const u8 *)(state + 5);
    u32 w[80];
    u32 a, b, c, d, e, f, k, t;
    int i;

    for (i = 0; i < 16; i++) {
        w[i] = (u32)block[i * 4] << 24 | (u32)block[i * 4 + 1] << 16 |
               (u32)block[i * 4 + 2] << 8 | (u32)block[i * 4 + 3];
    }
    for (i = 16; i < 80; i++) {
        w[i] = bw2_rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    for (i = 0; i < 80; i++) {
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        t = bw2_rol(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = bw2_rol(b, 30);
        b = a;
        a = t;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}
