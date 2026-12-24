/*
 * engine/platform/texpack.c -- HD texture packs (texpack.h).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "inflate.h"
#include "texpack.h"

#define TP_SLOTS 8192u          /* textures remembered (a power of two)     */
#define TP_MAX_SIDE 4096u       /* the largest pack image read              */

typedef struct {
    u64 hash;                   /* 0: an empty slot                         */
    u8 *img;                    /* the pack's image, NULL: none             */
    u8 *ref;                    /* that image at the texture's size (RGB)   */
    int k;
    float best;                 /* the most contrast seen: its own colours  */
} TpSlot;

/* the pack's image recoloured for a palette other than its own (a fade) */
#define TP_VARIANTS 24
typedef struct {
    u64 texels;                 /* the texture's own name                   */
    u8 *img;
} TpVariant;

static struct {
    int use, dump, use_set, dump_set;
    TpSlot found[TP_SLOTS];     /* looked up in the pack                    */
    u64 dumped[TP_SLOTS];       /* written by the export                    */
    float dumped_score[TP_SLOTS];   /* the contrast of the one written       */
    TpVariant var[TP_VARIANTS];
    unsigned var_next;
    unsigned n_found, n_dumped, n_loaded, n_written, gen;
} g_tp;

unsigned texpack_generation(void)
{
    return g_tp.gen;
}

/* The texels' name: FNV-1a 64 over the size and the texels, the colour of a
 * see-through texel left out (the game leaves anything there). */
static u64 tp_hash(const u8 *rgba, unsigned w, unsigned h)
{
    u64 x = 14695981039346656037ull;
    size_t i, n = (size_t)w * h;
    const u64 prime = 1099511628211ull;

    x = (x ^ w) * prime;
    x = (x ^ h) * prime;
    for (i = 0; i < n; i++) {
        const u8 *p = rgba + i * 4u;
        u32 v = p[3] == 0 ? 0u : (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;

        x = (x ^ v) * prime;
    }
    return x != 0 ? x : 1;
}

/* The drawing's name: the same for every palette the texels are shown in
 * (the game fades a sprite by its palette: a battle's start, a flash, a
 * silhouette).  Each texel counts as the order in which its colour first
 * comes, see-through as none.  More than 256 colours: the texels' own name. */
static u64 tp_pattern(const u8 *rgba, unsigned w, unsigned h)
{
    u32 key[512];
    u16 idx[512];
    u8 used[512];
    unsigned ncol = 0;
    u64 x = 0x9E3779B97F4A7C15ull;
    size_t i, n = (size_t)w * h;
    const u64 prime = 1099511628211ull;

    memset(used, 0, sizeof used);
    x = (x ^ w) * prime;
    x = (x ^ h) * prime;
    for (i = 0; i < n; i++) {
        const u8 *p = rgba + i * 4u;
        u32 v, slot;
        unsigned id;

        if (p[3] == 0) {
            x = (x ^ 0xFFFFu) * prime;
            continue;
        }
        v = (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
        for (slot = (v * 2654435761u) >> 23;; slot = (slot + 1u) & 511u) {
            if (!used[slot]) {
                if (ncol == 256) {
                    return tp_hash(rgba, w, h) ^ 0x5bd1e995ull;
                }
                used[slot] = 1;
                key[slot] = v;
                idx[slot] = (u16)ncol++;
                break;
            }
            if (key[slot] == v) {
                break;
            }
        }
        id = idx[slot];
        x = (x ^ id) * prime;
    }
    return x != 0 ? x : 1;
}

/* The name a texture goes by in the pack and the export.  A cut-out (a
 * sprite: see-through texels and opaque ones) goes by its outline, which
 * stays through every palette the game shows it in: a fade, a silhouette,
 * a flash, a shiny.  Any other texture by its drawing (tp_pattern). */
static u64 tp_key(const u8 *rgba, unsigned w, unsigned h)
{
    size_t i, n = (size_t)w * h;
    int clear = 0, solid = 0;
    u64 x = 0xC2B2AE3D27D4EB4Full, bits = 0;
    const u64 prime = 1099511628211ull;

    for (i = 0; i < n && !(clear && solid); i++) {
        clear |= rgba[i * 4u + 3] == 0;
        solid |= rgba[i * 4u + 3] != 0;
    }
    if (!(clear && solid)) {
        return tp_pattern(rgba, w, h);
    }
    x = (x ^ w) * prime;
    x = (x ^ h) * prime;
    for (i = 0; i < n; i++) {
        bits = bits << 1 | (rgba[i * 4u + 3] != 0);
        if ((i & 63u) == 63u || i + 1 == n) {
            x = (x ^ bits) * prime;
            x = (x ^ (bits >> 32)) * prime;
            bits = 0;
        }
    }
    return x != 0 ? x : 1;
}

u64 texpack_key(const u8 *rgba, unsigned w, unsigned h)
{
    return tp_key(rgba, w, h);
}

static void tp_name(char *out, size_t n, const char *dir, unsigned w, unsigned h, u64 hash)
{
    snprintf(out, n, "%s/%ux%u_%08x%08x.png", dir, w, h, (unsigned)(hash >> 32), (unsigned)hash);
}

void texpack_set_use(int on)
{
    size_t i;

    if (on == g_tp.use && g_tp.use_set) {
        return;
    }
    g_tp.use = on;
    g_tp.use_set = 1;
    g_tp.gen++;
    /* looked up again: images added while the pack was off are found */
    for (i = 0; i < TP_SLOTS; i++) {
        free(g_tp.found[i].img);
        free(g_tp.found[i].ref);
    }
    for (i = 0; i < TP_VARIANTS; i++) {
        free(g_tp.var[i].img);
        g_tp.var[i].img = NULL;
        g_tp.var[i].texels = 0;
    }
    memset(g_tp.found, 0, sizeof g_tp.found);
    g_tp.n_found = 0;
    g_tp.n_loaded = 0;
}

void texpack_set_dump(int on)
{
    g_tp.dump_set = 1;
    if (on && !g_tp.dump) {
        g_tp.gen++;             /* every texture seen again */
    }
    g_tp.dump = on;
}

int texpack_use(void)
{
    if (!g_tp.use_set) {
        const char *e = getenv("EIDOS_TEXPACK");

        g_tp.use = e == NULL || atoi(e) != 0;
        g_tp.use_set = 1;
    }
    return g_tp.use;
}

int texpack_dump(void)
{
    if (!g_tp.dump_set) {
        const char *e = getenv("EIDOS_TEXDUMP");       /* (runs with no one at the menu) */

        g_tp.dump = e != NULL && atoi(e) != 0;
        g_tp.dump_set = 1;
    }
    return g_tp.dump;
}

unsigned texpack_dumped(void)
{
    return g_tp.n_written;
}

unsigned texpack_loaded(void)
{
    return g_tp.n_loaded;
}

/* How much a texture's colours spread (the luma's standard deviation over
 * the opaque texels): a fade to black or white lowers it, so the export
 * keeps the version with the most, the sprite in its own colours. */
float texpack_contrast(const u8 *rgba, unsigned w, unsigned h)
{
    double s1 = 0.0, s2 = 0.0, n = 0.0;
    size_t i, nt = (size_t)w * h;

    for (i = 0; i < nt; i++) {
        const u8 *p = rgba + i * 4u;
        double l;

        if (p[3] == 0) {
            continue;
        }
        l = 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2];
        s1 += l;
        s2 += l * l;
        n += 1.0;
    }
    if (n < 1.0) {
        return 0.0f;
    }
    s1 /= n;
    return (float)(s2 / n - s1 * s1);
}

/* The pack's image in the palette the texture shows now: each channel of
 * the texture taken as a*ref + b over its opaque texels (ref: the pack's
 * image at the texture's size), by least squares, and the image given the
 * same.  The pack's own palette gives a = 1, b = 0: the image as it is. */
static const u8 *tp_recolour(TpSlot *s, const u8 *rgba, unsigned w, unsigned h)
{
    double sr[3] = { 0 }, sc[3] = { 0 }, srr[3] = { 0 }, src[3] = { 0 }, ga[3], gb[3];
    double n = 0.0;
    size_t i, nt = (size_t)w * h, nh;
    u64 texels;
    int c, same = 1;
    u8 *out;
    TpVariant *v;

    {
        /* the sprite in its own colours (the most contrast seen, within a
         * little): the image as the pack has it */
        const float con = texpack_contrast(rgba, w, h);

        if (con >= s->best * 0.9f) {
            if (con > s->best) {
                s->best = con;
            }
            return s->img;
        }
    }
    for (i = 0; i < nt; i++) {
        const u8 *p = rgba + i * 4u, *r = s->ref + i * 3u;

        if (p[3] == 0) {
            continue;
        }
        n += 1.0;
        for (c = 0; c < 3; c++) {
            sr[c] += r[c];
            sc[c] += p[c];
            srr[c] += (double)r[c] * r[c];
            src[c] += (double)r[c] * p[c];
        }
    }
    if (n < 1.0) {
        return s->img;
    }
    for (c = 0; c < 3; c++) {
        const double den = n * srr[c] - sr[c] * sr[c];

        ga[c] = den > 1e-6 ? (n * src[c] - sr[c] * sc[c]) / den : 0.0;
        gb[c] = (sc[c] - ga[c] * sr[c]) / n;
        if (den <= 1e-6) {
            ga[c] = 1.0;
            gb[c] = (sc[c] - sr[c]) / n;
        }
        if (ga[c] < 0.97 || ga[c] > 1.03 || gb[c] < -3.0 || gb[c] > 3.0) {
            same = 0;
        }
    }
    if (same) {
        return s->img;
    }
    texels = tp_hash(rgba, w, h);
    for (i = 0; i < TP_VARIANTS; i++) {
        if (g_tp.var[i].texels == texels && g_tp.var[i].img != NULL) {
            return g_tp.var[i].img;
        }
    }
    nh = nt * (size_t)(s->k * s->k);
    out = (u8 *)malloc(nh * 4u);
    if (out == NULL) {
        return s->img;
    }
    for (i = 0; i < nh; i++) {
        const u8 *p = s->img + i * 4u;
        u8 *o = out + i * 4u;

        for (c = 0; c < 3; c++) {
            const double x = ga[c] * p[c] + gb[c];

            o[c] = (u8)(x < 0.0 ? 0 : x > 255.0 ? 255 : (int)(x + 0.5));
        }
        o[3] = p[3];
    }
    v = &g_tp.var[g_tp.var_next++ % TP_VARIANTS];
    free(v->img);
    v->img = out;
    v->texels = texels;
    return out;
}

const u8 *texpack_find(const u8 *rgba, unsigned w, unsigned h, int *k)
{
    const char *dir = getenv("EIDOS_TEXPACK_DIR");
    char path[1400];
    u64 hash;
    size_t at;
    TpSlot *s;
    unsigned pw = 0, ph = 0, x, y;
    u8 *img;
    int kk;

    *k = 1;
    if (!texpack_use() || dir == NULL || dir[0] == '\0' || rgba == NULL || w == 0 || h == 0) {
        return NULL;
    }
    hash = tp_key(rgba, w, h);
    for (at = (size_t)hash & (TP_SLOTS - 1u);; at = (at + 1u) & (TP_SLOTS - 1u)) {
        s = &g_tp.found[at];
        if (s->hash == hash) {
            if (s->img == NULL) {
                return NULL;
            }
            *k = s->k;
            return tp_recolour(s, rgba, w, h);
        }
        if (s->hash == 0) {
            break;
        }
    }
    if (g_tp.n_found >= TP_SLOTS * 3u / 4u) {
        return NULL;                /* (full: no more look-ups)             */
    }
    s->hash = hash;
    s->img = NULL;
    s->ref = NULL;
    s->k = 1;
    s->best = 0.0f;
    g_tp.n_found++;
    tp_name(path, sizeof path, dir, w, h, hash);
    img = texpack_png_read(path, &pw, &ph);
    if (img == NULL) {
        return NULL;
    }
    kk = (int)(pw / w);
    if (kk < 2 || kk > 8 || pw != w * (unsigned)kk || ph != h * (unsigned)kk) {
        fprintf(stderr, "texpack: %s: %ux%u, nao e 2 a 8 vezes %ux%u; fica a original\n", path, pw, ph, w, h);
        free(img);
        return NULL;
    }
    s->ref = (u8 *)malloc((size_t)w * h * 3u);
    if (s->ref == NULL) {
        free(img);
        return NULL;
    }
    /* the image at the texture's size: each block's mean over its opaque texels */
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            unsigned sum[3] = { 0, 0, 0 }, cnt = 0, i, j, c;

            for (j = 0; j < (unsigned)kk; j++) {
                for (i = 0; i < (unsigned)kk; i++) {
                    const u8 *p = img + (((size_t)y * kk + j) * pw + (size_t)x * kk + i) * 4u;

                    if (p[3] != 0) {
                        sum[0] += p[0];
                        sum[1] += p[1];
                        sum[2] += p[2];
                        cnt++;
                    }
                }
            }
            for (c = 0; c < 3; c++) {
                s->ref[((size_t)y * w + x) * 3u + c] = (u8)(cnt != 0 ? sum[c] / cnt : 0);
            }
        }
    }
    s->img = img;
    s->k = kk;
    g_tp.n_loaded++;
    fprintf(stderr, "texpack: %ux%u_%08x%08x em HD (%dx)\n", w, h, (unsigned)(hash >> 32), (unsigned)hash, kk);
    *k = kk;
    return tp_recolour(s, rgba, w, h);
}

void texpack_seen(const u8 *rgba, unsigned w, unsigned h)
{
    const char *dir = getenv("EIDOS_TEXDUMP_DIR");
    char path[1400];
    u64 hash;
    size_t at;
    float score;
    int known = 0;

    if (!texpack_dump() || dir == NULL || dir[0] == '\0' || rgba == NULL || w == 0 || h == 0) {
        return;
    }
    hash = tp_key(rgba, w, h);
    for (at = (size_t)hash & (TP_SLOTS - 1u);; at = (at + 1u) & (TP_SLOTS - 1u)) {
        if (g_tp.dumped[at] == hash) {
            known = 1;
            break;
        }
        if (g_tp.dumped[at] == 0) {
            break;
        }
    }
    score = texpack_contrast(rgba, w, h);
    if (known && score <= g_tp.dumped_score[at] * 1.02f) {
        return;
    }
    if (!known) {
        if (g_tp.n_dumped >= TP_SLOTS * 3u / 4u) {
            return;
        }
        g_tp.dumped[at] = hash;
        g_tp.n_dumped++;
    }
    g_tp.dumped_score[at] = score;
    tp_name(path, sizeof path, dir, w, h, hash);
    if (texpack_png_write(path, rgba, w, h) == 0 && !known) {
        g_tp.n_written++;
    }
}

/* ------------------------------------------------------------------ */
/* PNG                                                                  */
/* ------------------------------------------------------------------ */

static void be32(u8 *p, u32 v)
{
    p[0] = (u8)(v >> 24);
    p[1] = (u8)(v >> 16);
    p[2] = (u8)(v >> 8);
    p[3] = (u8)v;
}

static u32 rd_be32(const u8 *p)
{
    return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | (u32)p[3];
}

static int chunk(FILE *f, const char *type, const u8 *data, u32 n)
{
    u8 head[8], tail[4];
    u32 crc;

    be32(head, n);
    memcpy(head + 4, type, 4);
    crc = bw_crc32(0, head + 4, 4);
    if (n > 0) {
        crc = bw_crc32(crc, data, n);
    }
    be32(tail, crc);
    return fwrite(head, 1, 8, f) == 8 && (n == 0 || fwrite(data, 1, n, f) == n) && fwrite(tail, 1, 4, f) == 4 ? 0 : -1;
}

int texpack_png_write(const char *path, const u8 *rgba, unsigned w, unsigned h)
{
    static const u8 sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    const size_t row = (size_t)w * 4u + 1u, raw_n = row * h;
    const size_t blocks = (raw_n + 65534u) / 65535u;
    u8 ihdr[13], *raw, *z;
    size_t at = 0, i, done;
    u32 a = 1, b = 0;
    FILE *f;
    int ok;

    raw = (u8 *)malloc(raw_n);
    z = (u8 *)malloc(raw_n + blocks * 5u + 6u);
    if (raw == NULL || z == NULL) {
        free(raw);
        free(z);
        return -1;
    }
    for (i = 0; i < h; i++) {
        raw[i * row] = 0;           /* no filter */
        memcpy(raw + i * row + 1, rgba + i * (size_t)w * 4u, (size_t)w * 4u);
    }
    z[at++] = 0x78;
    z[at++] = 0x01;
    for (done = 0; done < raw_n || done == 0;) {
        size_t n = raw_n - done > 65535u ? 65535u : raw_n - done;

        z[at++] = done + n == raw_n ? 1 : 0;
        z[at++] = (u8)n;
        z[at++] = (u8)(n >> 8);
        z[at++] = (u8)~n;
        z[at++] = (u8)(~n >> 8);
        memcpy(z + at, raw + done, n);
        at += n;
        done += n;
        if (n == 0) {
            break;
        }
    }
    for (i = 0; i < raw_n; i++) {
        a = (a + raw[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    be32(z + at, b << 16 | a);
    at += 4;
    be32(ihdr, w);
    be32(ihdr + 4, h);
    ihdr[8] = 8;                    /* 8 bits, RGBA, deflate, no filter, no interlace */
    ihdr[9] = 6;
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    f = fopen(path, "wb");
    ok = f != NULL && fwrite(sig, 1, 8, f) == 8 && chunk(f, "IHDR", ihdr, 13) == 0
         && chunk(f, "IDAT", z, (u32)at) == 0 && chunk(f, "IEND", NULL, 0) == 0;
    if (f != NULL && fclose(f) != 0) {
        ok = 0;
    }
    free(raw);
    free(z);
    if (!ok) {
        remove(path);
    }
    return ok ? 0 : -1;
}

static int paeth(int a, int b, int c)
{
    const int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);

    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

u8 *texpack_png_read(const char *path, unsigned *w_out, unsigned *h_out)
{
    FILE *f = fopen(path, "rb");
    long len;
    u8 *file = NULL, *idat = NULL, *raw = NULL, *out = NULL;
    size_t at, n_idat = 0, used = 0;
    unsigned w = 0, h = 0, x, y;
    int type = -1, bpp = 0, have_trns = 0;
    u8 pal[256][4];
    size_t row;

    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) < 33 || len > 64L * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0
        || (file = (u8 *)malloc((size_t)len)) == NULL || fread(file, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        free(file);
        return NULL;
    }
    fclose(f);
    if (memcmp(file, "\x89PNG\r\n\x1a\n", 8) != 0) {
        goto fail;
    }
    memset(pal, 255, sizeof pal);
    idat = (u8 *)malloc((size_t)len);
    if (idat == NULL) {
        goto fail;
    }
    for (at = 8; at + 12 <= (size_t)len;) {
        const u32 n = rd_be32(file + at);
        const u8 *t = file + at + 4, *d = file + at + 8;

        if ((size_t)n > (size_t)len - at - 12) {
            goto fail;
        }
        if (memcmp(t, "IHDR", 4) == 0 && n >= 13) {
            w = rd_be32(d);
            h = rd_be32(d + 4);
            if (d[8] != 8 || d[12] != 0 || w == 0 || h == 0 || w > TP_MAX_SIDE || h > TP_MAX_SIDE) {
                goto fail;
            }
            type = d[9];
            bpp = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
            if (bpp == 0) {
                goto fail;
            }
        } else if (memcmp(t, "PLTE", 4) == 0) {
            unsigned i;

            for (i = 0; i < n / 3u && i < 256u; i++) {
                pal[i][0] = d[i * 3];
                pal[i][1] = d[i * 3 + 1];
                pal[i][2] = d[i * 3 + 2];
            }
        } else if (memcmp(t, "tRNS", 4) == 0 && type == 3) {
            unsigned i;

            for (i = 0; i < n && i < 256u; i++) {
                pal[i][3] = d[i];
            }
            have_trns = 1;
        } else if (memcmp(t, "IDAT", 4) == 0) {
            memcpy(idat + n_idat, d, n);
            n_idat += n;
        } else if (memcmp(t, "IEND", 4) == 0) {
            break;
        }
        at += 12u + n;
    }
    (void)have_trns;
    if (bpp == 0 || n_idat < 2 || (idat[0] & 0x0F) != 8) {
        goto fail;
    }
    row = (size_t)w * (size_t)bpp;
    raw = (u8 *)malloc((row + 1u) * h);
    out = (u8 *)malloc((size_t)w * h * 4u);
    if (raw == NULL || out == NULL
        || bw_inflate(idat + 2, n_idat - 2, raw, (row + 1u) * h, &used) != BW_INFLATE_OK) {
        goto fail;
    }
    for (y = 0; y < h; y++) {
        u8 *r = raw + y * (row + 1u) + 1, *up = y > 0 ? raw + (y - 1) * (row + 1u) + 1 : NULL;
        const int filter = r[-1];
        size_t i;

        for (i = 0; i < row; i++) {
            const int a = i >= (size_t)bpp ? r[i - bpp] : 0, b = up != NULL ? up[i] : 0;
            const int c = up != NULL && i >= (size_t)bpp ? up[i - bpp] : 0;

            switch (filter) {
            case 0: break;
            case 1: r[i] = (u8)(r[i] + a); break;
            case 2: r[i] = (u8)(r[i] + b); break;
            case 3: r[i] = (u8)(r[i] + ((a + b) >> 1)); break;
            case 4: r[i] = (u8)(r[i] + paeth(a, b, c)); break;
            default: goto fail;
            }
        }
        for (x = 0; x < w; x++) {
            const u8 *p = r + (size_t)x * (size_t)bpp;
            u8 *o = out + ((size_t)y * w + x) * 4u;

            switch (type) {
            case 0: o[0] = o[1] = o[2] = p[0]; o[3] = 255; break;
            case 2: o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = 255; break;
            case 3: memcpy(o, pal[p[0]], 4); break;
            case 4: o[0] = o[1] = o[2] = p[0]; o[3] = p[1]; break;
            default: memcpy(o, p, 4); break;
            }
        }
    }
    free(file);
    free(idat);
    free(raw);
    *w_out = w;
    *h_out = h;
    return out;
fail:
    free(file);
    free(idat);
    free(raw);
    free(out);
    return NULL;
}
