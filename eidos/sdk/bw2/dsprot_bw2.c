/*
 * sdk/bw2/dsprot_bw2.c -- Black 2 / White 2's DS Protect, run as the ARM9
 * runs it.
 *
 * What DS Protect is.  Nintendo's anti-copy library, linked into overlay
 * 337 (the four checks the field and the game system call) and overlay 165
 * (the party list's).  Its functions are hand-written ARM that decrypt the
 * check they stand for in place, run it, and encrypt it again; the checks
 * ask the console's MAC address and owner data whether this is an
 * emulator's, and read the cartridge twice, once through its registers and
 * once through the SDK, to see whether it answers as a mask ROM does.  The
 * game reacts to a failed check by calling the second of a pair of its own
 * functions (DSProt_Callbacks) instead of the first.
 *
 * Why it is interpreted.  pokebw2 keeps the library as mwcc asm, which no
 * compiler of the port's builds a function from, and the code is in the
 * overlay encrypted anyway.  Leaving it out stops the game the first time
 * it is called (GameSystem_Init, after the player names the rival).
 * Replacing it with "the check passed" would defeat it.  The port does
 * neither: overlay 337's and 165's bytes are in their window as the player's
 * own cartridge has them (sdk/overlay_image.c), so this file runs them on
 * sdk/armint.c, and answers the hardware the checks ask as the player's
 * console and cartridge do:
 *
 *   - the cartridge's ROM port (ROMCTRL 0x040001A4, the command bytes at
 *     0x040001A8, the data at 0x04100010) and the SDK's CARDi_ReadRom read
 *     the bytes of the player's own dump (header.bin, arm9.bin, ...: the
 *     extract), with a mask ROM's address decoding: an address wraps at
 *     the chip's capacity, and below 0x8000 it reads the page at
 *     0x8000 + (address & 0x1FF), as the card's protocol does once the
 *     secure area is over;
 *   - the chip ID command (0xB8) answers the word at 0x02FFFC00, the
 *     boot's card ID (0 in the port, see below);
 *   - OS_GetMacAddress, OS_GetOwnerInfo and the card lock calls are the
 *     port's own functions (its firmware settings, sdk/firmware.c).
 *
 * The checks then pass or fail on their own, as on hardware: nothing here
 * decides their outcome.
 *
 * Pointers.  The game passes DS Protect host pointers (its locals, its
 * callbacks) that it only hands back to the game's callbacks.  They cross
 * as handles in a range no DS memory uses.  The interpreter's stack is a
 * host buffer at another such range.  The chip ID (command 0xB8) is the
 * word at 0x02FFFC00, which the port's boot leaves 0: the SDK and DS
 * Protect read the same value, and no check seen so far reads it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "armint.h"
#include "dsmem.h"
#include "overlay.h"
#include "port.h"
#include "bw2/dsprot_bw2.h"

/* game_off.c: the storage a caller without a DS binding writes. */
extern u32 DSProt_NopIndex;
extern void *DSProt_Callbacks[2];

/* DS Protect's slots and handles are 32-bit words: the Black 2 port is
 * built for wasm32 (docs/port-bw2.md), and a wider pointer would not fit. */
typedef char bw2_dsprot_needs_32bit_pointers[sizeof(void *) == 4 ? 1 : -1];

#ifndef EIDOS_BW2_DSPROT_CALLBACKS
#error "cmake/bw2.cmake defines DS Protect's data addresses from the version's symbols"
#endif

#define STACK_BASE    0x0F000000u
#define STACK_SIZE    0x4000u
#define HANDLE_BASE   0x0F800000u         /* host data pointers            */
#define CALLBACK_BASE 0x0F900000u         /* host functions                */
#define MAX_HANDLES   16
#define MAX_DEPTH     2
#define MAX_STEPS     200000000u

#define REG_ROMCTRL   0x040001A4u
#define REG_ROMCMD    0x040001A8u
#define REG_CARD_DATA 0x04100010u
#define ROMCTRL_RDY   0x00800000u
#define ROMCTRL_START 0x80000000u

#define HW_CARD_ROM_HEADER   0x02FFFA80u
#define HW_ROM_HEADER_BUF    0x02FFFE00u   /* where the firmware leaves it  */
#define HW_ROM_HEADER_SIZE   0x170u        /* the part of it it copies      */
#define HW_BOOT_CARD_ID      0x02FFFC00u

typedef struct DsprotCtx {
    ArmInt cpu;
    u32 win_lo, win_hi;                   /* the overlay being run          */
    void *handles[MAX_HANDLES];
    int handle_count;
    Bw2DsprotCallback callbacks[MAX_HANDLES];
    int callback_count;
    u8 stack[STACK_SIZE];
} DsprotCtx;

static DsprotCtx g_ctx[MAX_DEPTH];
static int g_trace = -1;                  /* EIDOS_DSPROT_TRACE            */
static int g_depth;

/* ------------------------------------------------------------------ */
/* The cartridge                                                        */
/* ------------------------------------------------------------------ */

typedef struct CardImage {
    int loaded;
    u8 *header;  u32 header_size;
    u8 *arm9;    u32 arm9_size;  u32 arm9_rom;
    u8 *arm7;    u32 arm7_size;  u32 arm7_rom;
    u32 capacity;
} CardImage;

static CardImage g_card;

/* The port of the slot: what the last command left to read. */
static struct {
    u8  cmd[8];
    u32 ctrl;
    u32 addr;
    u32 words;
    u32 kind;                             /* the command byte              */
} g_bus;

static int extract_path(char *out, size_t cap, const char *rel)
{
    const char *root = bw_data_root();
    size_t n = strlen(root);

    if (n + strlen(rel) + 2 > cap) {
        return -1;
    }
    memcpy(out, root, n + 1);
    while (n > 0 && (out[n - 1] == '/' || out[n - 1] == '\\')) {
        n--;
    }
    while (n > 0 && out[n - 1] != '/' && out[n - 1] != '\\') {
        n--;
    }
    strcpy(out + n, rel);
    return 0;
}

static u8 *read_file(const char *rel, u32 *size_out)
{
    char path[1100];
    FILE *fp;
    long end;
    u8 *buf;

    *size_out = 0;
    if (extract_path(path, sizeof path, rel) != 0 || (fp = fopen(path, "rb")) == NULL) {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (end = ftell(fp)) <= 0) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);
    buf = (u8 *)malloc((size_t)end);
    if (buf == NULL || fread(buf, 1, (size_t)end, fp) != (size_t)end) {
        free(buf);
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    *size_out = (u32)end;
    return buf;
}

static u32 le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void card_load(void)
{
    if (g_card.loaded) {
        return;
    }
    g_card.loaded = 1;
    g_card.header = read_file("header.bin", &g_card.header_size);
    g_card.arm9 = read_file("arm9.bin", &g_card.arm9_size);
    g_card.arm7 = read_file("arm7.bin", &g_card.arm7_size);
    if (g_card.header != NULL && g_card.header_size >= 0x40) {
        g_card.arm9_rom = le32(g_card.header + 0x20);
        g_card.arm7_rom = le32(g_card.header + 0x30);
        g_card.capacity = 0x20000u << (g_card.header[0x14] & 0x1Fu);
    }
    fprintf(stderr, "dsprot: cartao: cabecalho %lu, arm9 %lu em 0x%X, capacidade 0x%X\n",
            (unsigned long)g_card.header_size, (unsigned long)g_card.arm9_size,
            (unsigned)g_card.arm9_rom, (unsigned)g_card.capacity);
}

/*
 * The same port for the game's own SDK (CARD_Init reads the bytes after the
 * program, CARDi_ReadRomIDCore the chip ID).  The SDK polls ROMCTRL and
 * takes one word from the data register each time it shows RDY, so the
 * access hook on ROMCTRL (dsmem.h) hands over the next word at each poll:
 * the data register (0x04100010) lies outside the window the wasm build
 * reports accesses in.  A transfer begins at the first access that finds
 * START set with none running; one found by the store's own report (sync,
 * the wasm build's phase 1) waits for the next poll to give its first word.
 */
static struct {
    int active;
    u32 kind, addr, words;
} g_game_bus;

static u32 card_word(u32 a);

static void game_bus_access(u32 addr, int sync)
{
    u32 ctrl;

    if (addr != REG_ROMCTRL) {
        return;                           /* the sync call, or a byte past it */
    }
    ctrl = bw_io_read32(REG_ROMCTRL);
    if (!g_game_bus.active) {
        const u8 *cmd;
        u32 pc, bytes;

        if (!(ctrl & ROMCTRL_START)) {
            return;
        }
        cmd = (const u8 *)bw_ds_ptr(REG_ROMCMD);
        pc = (ctrl >> 24) & 7u;
        bytes = pc == 0 ? 0 : pc == 7u ? 4u : 0x100u << pc;
        g_game_bus.active = 1;
        g_game_bus.kind = cmd[0];
        g_game_bus.addr = ((u32)cmd[1] << 24) | ((u32)cmd[2] << 16) | ((u32)cmd[3] << 8) | cmd[4];
        g_game_bus.words = bytes / 4u;
        if (sync) {
            bw_io_write32(REG_ROMCTRL, ctrl & ~ROMCTRL_RDY);
            return;
        }
    }
    if (g_game_bus.words == 0) {
        g_game_bus.active = 0;
        bw_io_write32(REG_ROMCTRL, ctrl & ~(ROMCTRL_START | ROMCTRL_RDY));
        return;
    }
    if (sync) {
        return;
    }
    {
        u32 v;

        if (g_game_bus.kind == 0xB7) {
            v = card_word(g_game_bus.addr);
            g_game_bus.addr += 4u;
        } else if (g_game_bus.kind == 0xB8) {
            v = *(const u32 *)bw_ds_ptr(HW_BOOT_CARD_ID);
        } else {
            v = 0;
        }
        g_game_bus.words--;
        memcpy(bw_ds_ptr(REG_CARD_DATA), &v, 4);
        bw_io_write32(REG_ROMCTRL, ctrl | ROMCTRL_RDY);
    }
}

void bw2_card_boot_reset(void)
{
    u8 *dst = (u8 *)bw_ds_ptr(HW_ROM_HEADER_BUF);

    g_card.loaded = 0;
    free(g_card.header);
    free(g_card.arm9);
    free(g_card.arm7);
    memset(&g_card, 0, sizeof g_card);
    memset(&g_bus, 0, sizeof g_bus);
    memset(&g_game_bus, 0, sizeof g_game_bus);
    card_load();
    bw_io_access_hook(REG_ROMCTRL, REG_ROMCTRL + 4u, game_bus_access);
    memset(dst, 0, HW_ROM_HEADER_SIZE);
    if (g_card.header != NULL) {
        memcpy(dst, g_card.header,
               g_card.header_size < HW_ROM_HEADER_SIZE ? g_card.header_size : HW_ROM_HEADER_SIZE);
    }
}

/* The byte at ROM address `a`, as the dump has it; *known is 0 for a part
 * of the ROM the extract does not keep. */
static u8 card_byte(u32 a, int *known)
{
    *known = 1;
    if (g_card.header != NULL && a < g_card.header_size) {
        return g_card.header[a];
    }
    if (g_card.arm9 != NULL && a - g_card.arm9_rom < g_card.arm9_size) {
        return g_card.arm9[a - g_card.arm9_rom];
    }
    if (g_card.arm7 != NULL && a - g_card.arm7_rom < g_card.arm7_size) {
        return g_card.arm7[a - g_card.arm7_rom];
    }
    *known = 0;
    return 0;
}

/* A mask ROM's answer to a read of `a`: wrapped at the capacity, and the
 * area below 0x8000 read as the page at 0x8000. */
static u32 card_word(u32 a)
{
    u32 v = 0;
    int i;

    if (g_card.capacity != 0) {
        a &= g_card.capacity - 1u;
    }
    if (a < 0x8000u) {
        a = 0x8000u + (a & 0x1FFu);
    }
    for (i = 0; i < 4; i++) {
        int known;
        u8 b = card_byte(a + (u32)i, &known);
        if (!known) {
            static int warned;
            if (!warned) {
                warned = 1;
                fprintf(stderr, "dsprot: cartao: 0x%08X nao esta no extract\n", (unsigned)a);
            }
        }
        v |= (u32)b << (8 * i);
    }
    return v;
}

static void bus_start(void)
{
    u32 pc = (g_bus.ctrl >> 24) & 7u;
    u32 bytes = pc == 0 ? 0 : pc == 7u ? 4u : 0x100u << pc;

    g_bus.kind = g_bus.cmd[0];
    g_bus.addr = ((u32)g_bus.cmd[1] << 24) | ((u32)g_bus.cmd[2] << 16)
               | ((u32)g_bus.cmd[3] << 8) | g_bus.cmd[4];
    g_bus.words = bytes / 4u;
    if (g_trace) {
        fprintf(stderr, "dsprot: cartao: comando %02X %02X%02X%02X%02X ctrl 0x%08X (%u palavras)\n",
                g_bus.cmd[0], g_bus.cmd[1], g_bus.cmd[2], g_bus.cmd[3], g_bus.cmd[4],
                (unsigned)g_bus.ctrl, (unsigned)g_bus.words);
    }
    if (g_bus.words != 0) {
        g_bus.ctrl |= ROMCTRL_RDY;
    } else {
        g_bus.ctrl &= ~(ROMCTRL_START | ROMCTRL_RDY);
    }
}

static u32 bus_data(void)
{
    u32 v;

    if (g_bus.words == 0) {
        return 0xFFFFFFFFu;
    }
    switch (g_bus.kind) {
    case 0xB7:
        v = card_word(g_bus.addr);
        g_bus.addr += 4u;
        break;
    case 0xB8:
        v = *(const u32 *)bw_ds_ptr(HW_BOOT_CARD_ID);
        break;
    default:
        v = 0;                            /* status: nothing to refresh    */
        break;
    }
    if (--g_bus.words == 0) {
        g_bus.ctrl &= ~(ROMCTRL_START | ROMCTRL_RDY);
    }
    return v;
}

/* ------------------------------------------------------------------ */
/* Handles                                                              */
/* ------------------------------------------------------------------ */

static u32 handle_of(DsprotCtx *x, void *p)
{
    int i;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < x->handle_count; i++) {
        if (x->handles[i] == p) {
            return HANDLE_BASE + 4u * (u32)i;
        }
    }
    if (x->handle_count == MAX_HANDLES) {
        bw_panic("DS Protect", 0, "dsprot: handles esgotados");
        return 0;
    }
    x->handles[x->handle_count] = p;
    return HANDLE_BASE + 4u * (u32)x->handle_count++;
}

static u32 callback_of(DsprotCtx *x, Bw2DsprotCallback f)
{
    int i;

    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < x->callback_count; i++) {
        if (x->callbacks[i] == f) {
            return CALLBACK_BASE + 4u * (u32)i;
        }
    }
    if (x->callback_count == MAX_HANDLES) {
        bw_panic("DS Protect", 0, "dsprot: callbacks esgotados");
        return 0;
    }
    x->callbacks[x->callback_count] = f;
    return CALLBACK_BASE + 4u * (u32)x->callback_count++;
}

static void *pointer_of(DsprotCtx *x, u32 v)
{
    if (v - HANDLE_BASE < 4u * (u32)x->handle_count && (v & 3u) == 0) {
        return x->handles[(v - HANDLE_BASE) / 4u];
    }
    return (void *)(uintptr_t)v;
}

/* A host pointer to the bytes at interpreter address `a`, for a host
 * function DS Protect calls with a buffer (its own stack, or DS memory). */
static void *host_buffer(DsprotCtx *x, u32 a)
{
    if (a - STACK_BASE < STACK_SIZE) {
        return &x->stack[a - STACK_BASE];
    }
    if (a - HANDLE_BASE < 4u * (u32)x->handle_count) {
        return pointer_of(x, a);
    }
    return bw_ds_ptr(a);
}

/* ------------------------------------------------------------------ */
/* The interpreter's bus                                                */
/* ------------------------------------------------------------------ */

static u32 mem_read(ArmInt *cpu, u32 addr, int size)
{
    DsprotCtx *x = (DsprotCtx *)cpu->user;
    const u8 *p;
    u32 v = 0;
    int i;

    if (addr - STACK_BASE < STACK_SIZE) {
        p = &x->stack[addr - STACK_BASE];
    } else if (addr >> 24 == 0x04u) {
        if (addr == REG_ROMCTRL && size == 4) {
            return g_bus.ctrl;
        }
        if (addr == REG_CARD_DATA && size == 4) {
            return bus_data();
        }
        if (addr - REG_ROMCMD < 8u) {
            for (i = 0; i < size && addr - REG_ROMCMD + (u32)i < 8u; i++) {
                v |= (u32)g_bus.cmd[addr - REG_ROMCMD + (u32)i] << (8 * i);
            }
            return v;
        }
        p = (const u8 *)bw_ds_try_ptr(addr);
        if (p == NULL) {
            return 0;                     /* a register the DS-mode ARM9 lacks */
        }
    } else {
        p = (const u8 *)bw_ds_try_ptr(addr);
        if (p == NULL) {
            return 0;
        }
    }
    for (i = 0; i < size; i++) {
        v |= (u32)p[i] << (8 * i);
    }
    return v;
}

static void mem_write(ArmInt *cpu, u32 addr, u32 value, int size)
{
    DsprotCtx *x = (DsprotCtx *)cpu->user;
    u8 *p;
    int i;

    if (addr - STACK_BASE < STACK_SIZE) {
        p = &x->stack[addr - STACK_BASE];
    } else if (addr >> 24 == 0x04u) {
        if (addr == REG_ROMCTRL && size == 4) {
            g_bus.ctrl = value;
            if (value & ROMCTRL_START) {
                bus_start();
            }
            return;
        }
        if (addr - REG_ROMCMD < 8u) {
            for (i = 0; i < size && addr - REG_ROMCMD + (u32)i < 8u; i++) {
                g_bus.cmd[addr - REG_ROMCMD + (u32)i] = (u8)(value >> (8 * i));
            }
            return;
        }
        p = (u8 *)bw_ds_try_ptr(addr);
        if (p == NULL) {
            return;
        }
    } else {
        p = (u8 *)bw_ds_try_ptr(addr);
        if (p == NULL) {
            return;
        }
    }
    for (i = 0; i < size; i++) {
        p[i] = (u8)(value >> (8 * i));
    }
}

/* ------------------------------------------------------------------ */
/* Calls out of DS Protect                                              */
/* ------------------------------------------------------------------ */

static u32 stack_arg(ArmInt *cpu, int n)
{
    return mem_read(cpu, cpu->r[13] + 4u * (u32)n, 4);
}

/* The SDK's CARDi_ReadRom(dma, src, dst, len, callback, arg, async): the
 * card's own pages, read as the SDK's CPU path reads them (page commands,
 * so the same address decoding as the port above). */
static void card_read_rom(DsprotCtx *x, ArmInt *cpu)
{
    u32 src = cpu->r[1], dst = cpu->r[2], len = cpu->r[3];
    u32 i;

    card_load();
    if (g_trace) {
        fprintf(stderr, "dsprot: CARDi_ReadRom 0x%08X -> 0x%08X, %u bytes\n",
                (unsigned)src, (unsigned)dst, (unsigned)len);
    }
    for (i = 0; i < len; i++) {
        u32 a = src + i;
        u32 w = card_word(a & ~3u);
        u8 *d = (u8 *)host_buffer(x, dst + i);
        if (d != NULL) {
            *d = (u8)(w >> (8 * (a & 3u)));
        }
    }
    (void)stack_arg;
}

/* The port's own SDK functions, which DS Protect reaches by their ARM9
 * addresses in this version (cmake/bw2.cmake reads them from pokebw2's
 * symbols). */
s32  OS_GetLockID(void);
void OS_ReleaseLockID(u16 lockId);
void OS_GetMacAddress(u8 *mac);
void OS_GetOwnerInfo(void *info);
void CARD_LockRom(u16 lockId);
void CARD_UnlockRom(u16 lockId);

static int call_out(ArmInt *cpu, u32 target)
{
    DsprotCtx *x = (DsprotCtx *)cpu->user;
    u32 at = target & ~1u;

    if (target - x->win_lo < x->win_hi - x->win_lo) {
        return 0;                         /* DS Protect's own code         */
    }
    if (g_trace) {
        fprintf(stderr, "dsprot: salto para 0x%08X de 0x%08X (lr 0x%08X, r0 0x%08X r1 0x%08X)\n",
                (unsigned)target, (unsigned)cpu->r[15], (unsigned)cpu->r[14],
                (unsigned)cpu->r[0], (unsigned)cpu->r[1]);
    }
    if (target - CALLBACK_BASE < 4u * (u32)x->callback_count) {
        Bw2DsprotCallback f = x->callbacks[(target - CALLBACK_BASE) / 4u];
        if (g_trace) {
            fprintf(stderr, "dsprot: callback %u do jogo (NopIndex %u)\n",
                    (unsigned)((target - CALLBACK_BASE) / 4u),
                    (unsigned)*(const u32 *)bw_ds_ptr(EIDOS_BW2_DSPROT_CALLBACKS - 4u));
        }
        void *r = f(pointer_of(x, cpu->r[0]), pointer_of(x, cpu->r[1]));
        cpu->r[0] = handle_of(x, r);
        return 1;
    }
    if (at == EIDOS_BW2_ADDR_OS_GetMacAddress) {
        OS_GetMacAddress((u8 *)host_buffer(x, cpu->r[0]));
    } else if (at == EIDOS_BW2_ADDR_OS_GetOwnerInfo) {
        OS_GetOwnerInfo(host_buffer(x, cpu->r[0]));
    } else if (at == EIDOS_BW2_ADDR_OS_GetLockID) {
        cpu->r[0] = (u32)OS_GetLockID();
    } else if (at == EIDOS_BW2_ADDR_OS_ReleaseLockID) {
        OS_ReleaseLockID((u16)cpu->r[0]);
    } else if (at == EIDOS_BW2_ADDR_CARD_LockRom) {
        CARD_LockRom((u16)cpu->r[0]);
    } else if (at == EIDOS_BW2_ADDR_CARD_UnlockRom) {
        CARD_UnlockRom((u16)cpu->r[0]);
    } else if (at == EIDOS_BW2_ADDR_CARD_GetRomHeader) {
        cpu->r[0] = HW_CARD_ROM_HEADER;
        if (g_trace) {
            const u8 *h = (const u8 *)bw_ds_ptr(HW_CARD_ROM_HEADER);
            fprintf(stderr, "dsprot: cabecalho em DS: %.12s %02X%02X%02X%02X ... arm9 0x%08X\n",
                    (const char *)h, h[12], h[13], h[14], h[15], (unsigned)le32(h + 0x20));
        }
    } else if (at == EIDOS_BW2_ADDR_CARDi_ReadRom) {
        card_read_rom(x, cpu);
    } else {
        char why[160];
        snprintf(why, sizeof why, "dsprot: chamada sem ponte a 0x%08X (de 0x%08X)",
                 (unsigned)target, (unsigned)cpu->r[14]);
        cpu->error = ARMINT_ERR_STOPPED;
        cpu->error_pc = target;
        bw_panic("DS Protect", target, why);
    }
    return 1;
}

static void coproc(ArmInt *cpu, u32 insn, int load, u32 *value)
{
    (void)cpu;
    if (load) {
        /* c0, c0, 0: the ARM946E-S's main ID; everything else reads 0 */
        u32 crn = (insn >> 16) & 0xFu, crm = insn & 0xFu, op2 = (insn >> 5) & 7u;
        *value = (crn == 0 && crm == 0 && op2 == 0) ? 0x41059461u : 0;
    }
    /* MCR: cache and write-buffer operations; the host has neither */
}

static const ArmIntBus k_bus = { mem_read, mem_write, call_out, coproc, NULL };

/* ------------------------------------------------------------------ */
/* Entry                                                                */
/* ------------------------------------------------------------------ */

static int find_function(unsigned want_ov, const char *name, u32 *addr, u32 *lo, u32 *hi)
{
    const BwOverlayTable *t = bw_overlay_table();
    u32 i, k;

    for (i = 0; i < t->overlay_count; i++) {
        const BwOverlayDesc *o = &t->overlays[i];

        if ((want_ov != ~0u && o->id != want_ov) || !bw_overlay_is_loaded(o->id)) {
            continue;
        }
        for (k = 0; k < o->func_count; k++) {
            const BwOverlayFunc *f = &t->funcs[o->func_first + k];
            if (f->name != NULL && strcmp(f->name, name) == 0) {
                *addr = f->address;
                *lo = o->ram_address;
                *hi = o->ram_address + o->ram_size + o->bss_size;
                return 1;
            }
        }
    }
    return 0;
}

const void *bw2_dsprot_code(const char *name)
{
    static const u32 zeros[0x40];
    u32 addr, lo, hi;
    const void *p;

    if (!find_function(~0u, name, &addr, &lo, &hi)) {
        return zeros;
    }
    p = bw_ds_try_ptr(addr);
    if (getenv("EIDOS_DSPROT_TRACE") != NULL && p != NULL) {
        const u32 *w = (const u32 *)p;
        u32 i, arm = 0;
        for (i = 0; i < 37; i++) {
            u32 sh = 0x25u - i, l = (32u - sh) & 0xFFu;
            arm ^= (sh >= 32u ? 0u : w[i] >> sh) | (l >= 32u ? 0u : w[i] << l);
        }
        fprintf(stderr, "dsprot: codigo de %s em 0x%08X: soma ARM 0x%08X\n", name,
                (unsigned)addr, (unsigned)arm);
    }
    return p != NULL ? p : zeros;
}

void *bw2_dsprot_run(unsigned ov, const char *name, Bw2DsprotCallback callback,
                     void *a0, void *a1)
{
    static int logged[8];
    DsprotCtx *x;
    u32 addr, lo, hi;
    u32 *slot;
    u32 saved[2] = { 0, 0 };
    int err, i;
    void *result;

    if (!find_function(ov, name, &addr, &lo, &hi)) {
        char why[160];
        snprintf(why, sizeof why, "dsprot: %s do overlay %u nao esta carregado", name, ov);
        bw_panic("DS Protect", 0, why);
        return NULL;
    }
    if (g_depth >= MAX_DEPTH) {
        bw_panic("DS Protect", addr, "dsprot: chamada aninhada demais");
        return NULL;
    }
    card_load();
    if (g_trace < 0) {
        g_trace = getenv("EIDOS_DSPROT_TRACE") != NULL;
    }
    x = &g_ctx[g_depth++];
    memset(&x->cpu, 0, sizeof x->cpu);
    x->handle_count = 0;
    x->callback_count = 0;
    x->win_lo = lo;
    x->win_hi = hi;

    /* The pair of game functions the caller just stored, where overlay
     * 337's code reads them (every caller writes DSProt_Callbacks at its
     * DS address: tools/ovlink.py and the boot link bind it there).  The
     * game's function pointers become handles for the run, and go back
     * after it, for a caller that reads them again. */
    if (ov == 337u) {
        slot = (u32 *)bw_ds_ptr(EIDOS_BW2_DSPROT_CALLBACKS);
        /* A caller whose unit names no DS binding for the two (ov035's
         * event_map_change.c, when the player enters a house) writes them
         * in game_off.c's storage instead: they go to the DS slots, with
         * the index, where overlay 337's code reads them.  The storage is
         * cleared after the run, so a later caller that writes the DS
         * slots is not overridden. */
        if (DSProt_Callbacks[0] != NULL || DSProt_Callbacks[1] != NULL) {
            slot[-1] = DSProt_NopIndex;
            slot[0] = (u32)(uintptr_t)DSProt_Callbacks[0];
            slot[1] = (u32)(uintptr_t)DSProt_Callbacks[1];
            DSProt_Callbacks[0] = NULL;
            DSProt_Callbacks[1] = NULL;
        }
        for (i = 0; i < 2; i++) {
            Bw2DsprotCallback f = (Bw2DsprotCallback)(uintptr_t)slot[i];
            saved[i] = slot[i];
            slot[i] = callback_of(x, f);
        }
    }

    x->cpu.bus = &k_bus;
    x->cpu.user = x;
    x->cpu.max_steps = MAX_STEPS;
    x->cpu.r[13] = STACK_BASE + STACK_SIZE;
    x->cpu.r[14] = ARMINT_RETURN;
    if (callback != NULL) {
        x->cpu.r[0] = callback_of(x, callback);
        x->cpu.r[1] = handle_of(x, a0);
        x->cpu.r[2] = handle_of(x, a1);
    } else {
        x->cpu.r[0] = handle_of(x, a0);
        x->cpu.r[1] = handle_of(x, a1);
    }
    err = armint_run(&x->cpu, addr);
    result = pointer_of(x, x->cpu.r[0]);
    if (ov == 337u) {
        slot = (u32 *)bw_ds_ptr(EIDOS_BW2_DSPROT_CALLBACKS);
        slot[0] = saved[0];
        slot[1] = saved[1];
    }
    g_depth--;
    if (err != ARMINT_OK) {
        char why[200];
        snprintf(why, sizeof why, "dsprot: %s parou: %s em 0x%08X (0x%08X), %llu instrucoes",
                 name, armint_error_text(err), (unsigned)x->cpu.error_pc,
                 (unsigned)x->cpu.error_insn, (unsigned long long)x->cpu.steps);
        for (i = 0; i < 16; i++) {
            fprintf(stderr, "dsprot: r%d = 0x%08X\n", i, (unsigned)x->cpu.r[i]);
        }
        bw_panic("DS Protect", x->cpu.error_pc, why);
        return NULL;
    }
    for (i = 0; i < 8; i++) {
        if (logged[i] == 0 || logged[i] == (int)addr) {
            if (logged[i] == 0) {
                logged[i] = (int)addr;
                fprintf(stderr, "dsprot: %s (overlay %u) rodou: %llu instrucoes\n", name, ov,
                        (unsigned long long)x->cpu.steps);
            }
            break;
        }
    }
    return result;
}
