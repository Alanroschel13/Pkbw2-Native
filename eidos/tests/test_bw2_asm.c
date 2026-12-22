/*
 * tests/test_bw2_asm.c -- known vectors for sdk/bw2/asm_bw2.c, the C bodies of
 * Black 2's asm: SHA-1, RC4, the CpuClearFast word loop (and its fill of the
 * LCDC window into the banks VRAMCNT puts there) and the NARC reader.
 *
 *     cc -std=c99 tests/test_bw2_asm.c sdk/bw2/asm_bw2.c -o test_bw2_asm
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef int32_t s32;

void sha1_block(void *context);
void CRYPTO_RC4Encrypt(void *context, const void *in, u32 length, void *out);
void MIi_CpuClearFast(u32 value, void *dest, u32 size);
int bw2_lcdc_fill(u32 value, u32 dest, u32 size);
int MI_CpuComp8(const void *a, const void *b, u32 size);

/* a file in memory for ArchiveMoveImageTop */
typedef struct FSFile { const u8 *data; u32 size, pos; } FSFile;
int FS_SeekFile(FSFile *f, s32 offset, int origin) { (void)origin; f->pos = (u32)offset; return 1; }
s32 FS_ReadFile(FSFile *f, void *dst, s32 len)
{
    memcpy(dst, f->data + f->pos, (size_t)len);
    f->pos += (u32)len;
    return len;
}
u32 ArchiveMoveImageTop(FSFile *file, u32 fileId, u32 offset, u32 size);

/* the DS memory doubles for the LCDC fill: VRAMCNT A..I and the banks' bytes */
static u8 g_vramcnt[16];
static u8 g_bank_a[0x20000], g_bank_b[0x20000];
void *bw_ds_ptr(u32 addr) { return &g_vramcnt[(addr - 0x04000240u) & 15u]; }
u8 *bw_vram_bank(int bank, u32 *size_out)
{
    (void)size_out;
    return bank == 0 ? g_bank_a : bank == 1 ? g_bank_b : NULL;
}

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void put32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

int main(void)
{
    /* a clear of the LCDC window (GFL_BGSystemInitVRAM): bank A in the LCDC
     * is cleared where its bytes are kept, bank B mapped elsewhere is not */
    {
        memset(g_bank_a, 0x5A, sizeof g_bank_a);
        memset(g_bank_b, 0x5A, sizeof g_bank_b);
        g_vramcnt[0] = 0x80;    /* A: LCDC */
        g_vramcnt[1] = 0x81;    /* B: main BG */
        CHECK(bw2_lcdc_fill(0, 0x06800000u, 0x40000) == 1);
        CHECK(g_bank_a[0] == 0 && g_bank_a[0x1FFFF] == 0);
        CHECK(g_bank_b[0] == 0x5A && g_bank_b[0x1FFFF] == 0x5A);
        /* a part of a bank: B in the LCDC now, from its second word */
        g_vramcnt[1] = 0x80;
        CHECK(bw2_lcdc_fill(0x11223344u, 0x06820004u, 8) == 1);
        CHECK(g_bank_b[3] == 0x5A && g_bank_b[4] == 0x44 && g_bank_b[11] == 0x11 && g_bank_b[12] == 0x5A);
        /* an unaligned fill across bank A's end: whole words, none past it */
        g_vramcnt[0] = 0x80;
        memset(g_bank_a, 0x5A, sizeof g_bank_a);
        CHECK(bw2_lcdc_fill(0, 0x0681FFFDu, 8) == 1);
        CHECK(g_bank_a[0x1FFFB] == 0x5A && g_bank_a[0x1FFFC] == 0 && g_bank_a[0x1FFFF] == 0);
        /* outside the window: not a fill */
        CHECK(bw2_lcdc_fill(0, 0x06000000u, 16) == 0);
    }
    /* SHA-1("abc"): one padded block */
    {
        u32 ctx[5 + 16] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
        u8 *block = (u8 *)(ctx + 5);
        memcpy(block, "abc", 3);
        block[3] = 0x80;
        block[63] = 24;
        sha1_block(ctx);
        CHECK(ctx[0] == 0xA9993E36u && ctx[1] == 0x4706816Au && ctx[2] == 0xBA3E2571u &&
              ctx[3] == 0x7850C26Cu && ctx[4] == 0x9CD0D89Du);
    }
    /* RC4, key "Key", plaintext "Plaintext" -> BBF316E8D940AF0AD3 */
    {
        struct { u8 i, j, pad[2], s[256]; } c;
        static const u8 want[9] = { 0xBB, 0xF3, 0x16, 0xE8, 0xD9, 0x40, 0xAF, 0x0A, 0xD3 };
        const char *key = "Key";
        u8 out[9], t;
        int n, j = 0;
        for (n = 0; n < 256; n++) c.s[n] = (u8)n;
        for (n = 0; n < 256; n++) {
            j = (j + c.s[n] + (u8)key[n % 3]) & 0xFF;
            t = c.s[n]; c.s[n] = c.s[j]; c.s[j] = t;
        }
        c.i = c.j = 0;
        CRYPTO_RC4Encrypt(&c, "Plaintext", 9, out);
        CHECK(memcmp(out, want, 9) == 0);
    }
    /* CpuClearFast rounds a size up to whole words, as the asm's stmlt loop */
    {
        u32 buf[4] = { 0, 0, 0, 0 };
        MIi_CpuClearFast(0xAABBCCDDu, buf, 6);
        CHECK(buf[0] == 0xAABBCCDDu && buf[1] == 0xAABBCCDDu && buf[2] == 0);
        CHECK(MI_CpuComp8("abc", "abd", 3) == 'c' - 'd' && MI_CpuComp8("ab", "ab", 2) == 0);
    }
    /* A NARC of two members: the reader lands on member 1 and gives its size */
    {
        u8 narc[0x60];
        FSFile f = { narc, sizeof narc, 0 };
        u32 header = 0x10, fat = 0x1C, fnt = 0x08, image;
        memset(narc, 0, sizeof narc);
        narc[0x0C] = (u8)header;
        put32(narc + header + 4, fat);           /* FAT block size */
        narc[header + 8] = 2;                     /* member count */
        put32(narc + header + 0x0C, 0);  put32(narc + header + 0x10, 4);   /* member 0 */
        put32(narc + header + 0x14, 4);  put32(narc + header + 0x18, 10);  /* member 1 */
        put32(narc + header + fat + 4, fnt);     /* FNT block size */
        image = header + fat + fnt + 8;
        narc[image + 4] = 0x5A;
        CHECK(ArchiveMoveImageTop(&f, 1, 0, 0) == 6);
        CHECK(f.pos == image + 4 && narc[f.pos] == 0x5A);
        CHECK(ArchiveMoveImageTop(&f, 1, 2, 3) == 3 && f.pos == image + 6);
    }
    if (failures == 0)
        printf("test_bw2_asm: OK\n");
    return failures != 0;
}
