/*
 * tests/test_bw2_asm.c -- known vectors for sdk/bw2/asm_bw2.c, the C bodies of
 * Black 2's asm: SHA-1, RC4, the CpuClearFast word loop and the NARC reader.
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

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void put32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

int main(void)
{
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
