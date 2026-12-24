/*
 * engine/platform/texpack_full.c -- a sprite drawn whole from one HD image
 * (texpack_full.h).
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "texpack.h"
#include "texpack_full.h"

#define TF_MAX_PIECES 96        /* a sheet's pieces at most in a frame      */
#define TF_MAX_SIDE 512         /* the largest figure put together          */
#define TF_ARTS 4096            /* sheets remembered                        */
#define TF_VARIANTS 8           /* recoloured images kept                   */
#define TF_MAX_ART 1536         /* the image's largest side, once cropped   */
#define TF_DENSITY 8.0f         /* its pixels a texel of the sprite, at most */

/* A piece as the export saw it: its rectangle on the sheet (texels) and the
 * map from the sheet to the figure (x = a0 u + a1 v + a2, y = a3 u + a4 v + a5). */
typedef struct {
    float u0, v0, u1, v1;
    float a[6];
} TfPiece;

typedef struct {
    u8 *img;
    u64 texels;
} TfVariant;

typedef struct {
    u64 key;                    /* 0: an empty slot                         */
    int state;                  /* 1: no image, 2: loaded                   */
    u8 *img;                    /* the image, cropped to the figure         */
    unsigned iw, ih;
    float rx0, ry0, rx1, ry1;   /* where it lies in the figure's units      */
    TfPiece *pc;
    unsigned npc;
    u8 *best;                   /* the sheet in its own colours, or NULL    */
    unsigned bw, bh;
    float best_con;
    TfVariant var[TF_VARIANTS];
    unsigned var_next;
} TfArt;

/* the export: the contrast of the figure written for each sheet */
typedef struct {
    u64 key;
    float con;
} TfDumped;

static struct {
    TfArt art[TF_ARTS];
    TfDumped dumped[TF_ARTS];
    unsigned n_loaded;
    struct {
        u64 content, key;
    } names[2048];              /* a texture's content -> its name          */
} g_tf;

unsigned texpack_full_loaded(void)
{
    return g_tf.n_loaded;
}

/* ------------------------------------------------------------------ */
/* Geometry                                                             */
/* ------------------------------------------------------------------ */

typedef struct {
    u32 poly;
    float s[4], t[4];           /* texels                                   */
    float c[4][4];              /* clip x, y, z, w                          */
    float u0, v0, u1, v1;       /* the rectangle on the sheet               */
    float depth;
} TfPoly;

static int tf_poly(const G3dSnapshot *s, u32 pi, TfPoly *o)
{
    const G3dPoly *p = &s->polys[pi];
    int k;

    if (p->count != 4u) {
        return -1;
    }
    o->poly = pi;
    o->depth = 0.0f;
    for (k = 0; k < 4; k++) {
        const G3dVertex *v = &s->verts[s->idx[p->first + (u32)k]];

        if (v->w <= 0) {
            return -1;
        }
        o->s[k] = (float)v->s / 16.0f;
        o->t[k] = (float)v->t / 16.0f;
        o->c[k][0] = (float)v->x;
        o->c[k][1] = (float)v->y;
        o->c[k][2] = (float)v->z;
        o->c[k][3] = (float)v->w;
        o->depth += (float)v->z / (float)v->w * 0.25f;
    }
    o->u0 = fminf(fminf(o->s[0], o->s[1]), fminf(o->s[2], o->s[3]));
    o->u1 = fmaxf(fmaxf(o->s[0], o->s[1]), fmaxf(o->s[2], o->s[3]));
    o->v0 = fminf(fminf(o->t[0], o->t[1]), fminf(o->t[2], o->t[3]));
    o->v1 = fmaxf(fmaxf(o->t[0], o->t[1]), fmaxf(o->t[2], o->t[3]));
    return o->u1 - o->u0 >= 1.0f && o->v1 - o->v0 >= 1.0f ? 0 : -1;
}

/* The map from a piece's texels to n values given at its corners (an
 * affine map: the piece is flat): val = base + du * (u - u_ref) + dv * (v - v_ref).
 * The three corners that span the most are used. */
static int tf_affine(const TfPoly *p, const float *vals, int stride, int n, float *base, float *du, float *dv,
                     float *uref, float *vref)
{
    static const int tri[4][3] = { { 0, 1, 2 }, { 0, 1, 3 }, { 0, 2, 3 }, { 1, 2, 3 } };
    float best = 0.0f, det;
    int bi = -1, k, i;
    int a, b, c;

    for (k = 0; k < 4; k++) {
        a = tri[k][0];
        b = tri[k][1];
        c = tri[k][2];
        det = (p->s[b] - p->s[a]) * (p->t[c] - p->t[a]) - (p->s[c] - p->s[a]) * (p->t[b] - p->t[a]);
        if (fabsf(det) > best) {
            best = fabsf(det);
            bi = k;
        }
    }
    if (bi < 0 || best < 1e-3f) {
        return -1;
    }
    a = tri[bi][0];
    b = tri[bi][1];
    c = tri[bi][2];
    {
        const float s1 = p->s[b] - p->s[a], t1 = p->t[b] - p->t[a];
        const float s2 = p->s[c] - p->s[a], t2 = p->t[c] - p->t[a];

        det = s1 * t2 - s2 * t1;
        for (i = 0; i < n; i++) {
            const float va = vals[a * stride + i], d1 = vals[b * stride + i] - va, d2 = vals[c * stride + i] - va;

            base[i] = va;
            du[i] = (d1 * t2 - d2 * t1) / det;
            dv[i] = (s1 * d2 - s2 * d1) / det;
        }
    }
    *uref = p->s[a];
    *vref = p->t[a];
    return 0;
}

/* ------------------------------------------------------------------ */
/* The export: the figure put together                                  */
/* ------------------------------------------------------------------ */

static int tf_depth_cmp(const void *a, const void *b)
{
    const float da = ((const TfPoly *)a)->depth, db = ((const TfPoly *)b)->depth;

    return da < db ? 1 : da > db ? -1 : 0;        /* the farthest first */
}

static void tf_name(char *out, size_t n, const char *dir, unsigned w, unsigned h, u64 key, const char *tail)
{
    snprintf(out, n, "%s/%ux%u_%08x%08x%s", dir, w, h, (unsigned)(key >> 32), (unsigned)key, tail);
}

static void tf_export(const G3dSnapTex *tx, u64 key, TfPoly *pc, unsigned n)
{
    const char *dir = getenv("EIDOS_TEXDUMP_DIR");
    float con, mx[TF_MAX_PIECES][4], my[TF_MAX_PIECES][4], sx, sy;
    float base[2], du[2], dv[2], ur, vr, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    float ndc[4][2];
    unsigned i, ref = 0, W, H, bx0, by0, bx1, by1;
    int k, x, y;
    size_t at;
    u8 *fig;
    char path[1400];
    FILE *f;

    if (dir == NULL || dir[0] == '\0' || n < 2) {
        return;
    }
    {
        size_t i0, nt = (size_t)tx->w * tx->h;
        int clear = 0, solid = 0;

        for (i0 = 0; i0 < nt && !(clear && solid); i0++) {
            clear |= tx->rgba[i0 * 4u + 3] == 0;
            solid |= tx->rgba[i0 * 4u + 3] != 0;
        }
        if (!(clear && solid)) {
            return;                 /* (a cut-out only: a sprite) */
        }
    }
    con = texpack_contrast(tx->rgba, tx->w, tx->h);
    for (at = (size_t)(key % TF_ARTS);; at = (at + 1u) % TF_ARTS) {
        if (g_tf.dumped[at].key == key) {
            if (con <= g_tf.dumped[at].con * 1.02f) {
                return;
            }
            break;
        }
        if (g_tf.dumped[at].key == 0) {
            break;
        }
        if ((at + 1u) % TF_ARTS == key % TF_ARTS) {
            return;                 /* (full) */
        }
    }
    /* the largest piece sets the units: one of its texels is one pixel */
    for (i = 1; i < n; i++) {
        if ((pc[i].u1 - pc[i].u0) * (pc[i].v1 - pc[i].v0) > (pc[ref].u1 - pc[ref].u0) * (pc[ref].v1 - pc[ref].v0)) {
            ref = i;
        }
    }
    for (k = 0; k < 4; k++) {
        ndc[k][0] = pc[ref].c[k][0] / pc[ref].c[k][3];
        ndc[k][1] = pc[ref].c[k][1] / pc[ref].c[k][3];
    }
    if (tf_affine(&pc[ref], &ndc[0][0], 2, 2, base, du, dv, &ur, &vr) != 0) {
        return;
    }
    sx = sqrtf(du[0] * du[0] + du[1] * du[1]);
    sy = sqrtf(dv[0] * dv[0] + dv[1] * dv[1]);
    if (sx < 1e-7f || sy < 1e-7f) {
        return;
    }
    qsort(pc, n, sizeof *pc, tf_depth_cmp);
    for (i = 0; i < n; i++) {
        for (k = 0; k < 4; k++) {
            mx[i][k] = pc[i].c[k][0] / pc[i].c[k][3] / sx;
            my[i][k] = -pc[i].c[k][1] / pc[i].c[k][3] / sy;
            x0 = fminf(x0, mx[i][k]);
            y0 = fminf(y0, my[i][k]);
            x1 = fmaxf(x1, mx[i][k]);
            y1 = fmaxf(y1, my[i][k]);
        }
    }
    x0 = floorf(x0);
    y0 = floorf(y0);
    W = (unsigned)ceilf(x1 - x0);
    H = (unsigned)ceilf(y1 - y0);
    if (W < 4 || H < 4 || W > TF_MAX_SIDE || H > TF_MAX_SIDE) {
        return;
    }
    fig = (u8 *)calloc((size_t)W * H, 4u);
    if (fig == NULL) {
        return;
    }
    tf_name(path, sizeof path, dir, tx->w, tx->h, key, "_montado.txt");
    f = fopen(path, "w");
    if (f == NULL) {
        free(fig);
        return;
    }
    fprintf(f, "eidos montado 1\ntamanho %u %u\n", W, H);
    for (i = 0; i < n; i++) {
        float vals[4][2], a[6], inv[6], det;
        float px0 = 1e9f, py0 = 1e9f, px1 = -1e9f, py1 = -1e9f;

        for (k = 0; k < 4; k++) {
            vals[k][0] = mx[i][k] - x0;
            vals[k][1] = my[i][k] - y0;
            px0 = fminf(px0, vals[k][0]);
            py0 = fminf(py0, vals[k][1]);
            px1 = fmaxf(px1, vals[k][0]);
            py1 = fmaxf(py1, vals[k][1]);
        }
        if (tf_affine(&pc[i], &vals[0][0], 2, 2, base, du, dv, &ur, &vr) != 0) {
            continue;
        }
        a[0] = du[0];
        a[1] = dv[0];
        a[2] = base[0] - du[0] * ur - dv[0] * vr;
        a[3] = du[1];
        a[4] = dv[1];
        a[5] = base[1] - du[1] * ur - dv[1] * vr;
        fprintf(f, "peca %g %g %g %g %g %g %g %g %g %g\n", pc[i].u0, pc[i].v0, pc[i].u1, pc[i].v1, a[0], a[1], a[2], a[3],
                a[4], a[5]);
        det = a[0] * a[4] - a[1] * a[3];
        if (fabsf(det) < 1e-6f) {
            continue;
        }
        inv[0] = a[4] / det;
        inv[1] = -a[1] / det;
        inv[3] = -a[3] / det;
        inv[4] = a[0] / det;
        inv[2] = -(inv[0] * a[2] + inv[1] * a[5]);
        inv[5] = -(inv[3] * a[2] + inv[4] * a[5]);
        for (y = (int)floorf(py0); y < (int)ceilf(py1); y++) {
            for (x = (int)floorf(px0); x < (int)ceilf(px1); x++) {
                const float fx = (float)x + 0.5f, fy = (float)y + 0.5f;
                const float u = inv[0] * fx + inv[1] * fy + inv[2], v = inv[3] * fx + inv[4] * fy + inv[5];
                int iu, iv;
                const u8 *src;

                if (x < 0 || y < 0 || x >= (int)W || y >= (int)H || u < pc[i].u0 || u >= pc[i].u1 || v < pc[i].v0
                    || v >= pc[i].v1) {
                    continue;
                }
                iu = (int)u;
                iv = (int)v;
                if (iu < 0 || iv < 0 || iu >= (int)tx->w || iv >= (int)tx->h) {
                    continue;
                }
                src = tx->rgba + ((size_t)iv * tx->w + (size_t)iu) * 4u;
                if (src[3] != 0) {
                    memcpy(fig + ((size_t)y * W + (size_t)x) * 4u, src, 4);
                }
            }
        }
    }
    bx0 = W;
    by0 = H;
    bx1 = by1 = 0;
    for (y = 0; y < (int)H; y++) {
        for (x = 0; x < (int)W; x++) {
            if (fig[((size_t)y * W + (size_t)x) * 4u + 3] != 0) {
                bx0 = (unsigned)x < bx0 ? (unsigned)x : bx0;
                by0 = (unsigned)y < by0 ? (unsigned)y : by0;
                bx1 = (unsigned)x + 1 > bx1 ? (unsigned)x + 1 : bx1;
                by1 = (unsigned)y + 1 > by1 ? (unsigned)y + 1 : by1;
            }
        }
    }
    fprintf(f, "caixa %u %u %u %u\n", bx0, by0, bx1, by1);
    fclose(f);
    if (bx1 > bx0) {
        tf_name(path, sizeof path, dir, tx->w, tx->h, key, "_montado.png");
        if (texpack_png_write(path, fig, W, H) == 0) {
            g_tf.dumped[at].key = key;
            g_tf.dumped[at].con = con;
        }
    }
    free(fig);
}

/* ------------------------------------------------------------------ */
/* The pack: the image                                                  */
/* ------------------------------------------------------------------ */

static int tf_read_txt(const char *path, TfArt *a, float box[4])
{
    FILE *f = fopen(path, "r");
    char line[512];
    unsigned cap = 0;

    if (f == NULL) {
        return -1;
    }
    box[2] = -1.0f;
    while (fgets(line, sizeof line, f) != NULL) {
        TfPiece p;

        if (sscanf(line, "peca %f %f %f %f %f %f %f %f %f %f", &p.u0, &p.v0, &p.u1, &p.v1, &p.a[0], &p.a[1], &p.a[2],
                   &p.a[3], &p.a[4], &p.a[5])
            == 10) {
            if (a->npc == cap) {
                TfPiece *np;

                cap = cap ? cap * 2u : 16u;
                np = (TfPiece *)realloc(a->pc, cap * sizeof *np);
                if (np == NULL) {
                    break;
                }
                a->pc = np;
            }
            a->pc[a->npc++] = p;
        } else {
            (void)sscanf(line, "caixa %f %f %f %f", &box[0], &box[1], &box[2], &box[3]);
        }
    }
    fclose(f);
    return a->npc > 0 && box[2] > box[0] && box[3] > box[1] ? 0 : -1;
}

static int tf_is_bg(const u8 *p, const int bg[3])
{
    const int lp = (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8, lb = (bg[0] * 77 + bg[1] * 150 + bg[2] * 29) >> 8;
    int c, chroma = 0, diff = 0;

    for (c = 0; c < 3; c++) {
        diff += abs(p[c] - bg[c]);
        chroma += abs((p[c] - lp) - (bg[c] - lb));
    }
    return diff < 60 || (chroma < 24 && lp > 140 && lp < lb + 20);
}

/* An image with no transparency: what touches its border in the border's
 * colour (within a little) is its background. */
static void tf_cut_background(u8 *img, unsigned w, unsigned h)
{
    size_t i, n = (size_t)w * h, top = 0;
    unsigned x, y;
    long sum[3] = { 0, 0, 0 }, cnt = 0;
    int bg[3], c;
    size_t *stack;

    for (i = 0; i < n; i++) {
        if (img[i * 4u + 3] < 250) {
            return;                 /* (it has its own) */
        }
    }
    for (x = 0; x < w; x++) {
        for (c = 0; c < 3; c++) {
            sum[c] += img[(size_t)x * 4u + c] + img[((size_t)(h - 1) * w + x) * 4u + c];
        }
        cnt += 2;
    }
    for (c = 0; c < 3; c++) {
        bg[c] = (int)(sum[c] / cnt);
    }
    stack = (size_t *)malloc(n * sizeof *stack);
    if (stack == NULL) {
        return;
    }
    /* the background's colour, or a shadow on it: as grey as the background
     * (its colour less its brightness), not much brighter, not dark */
#define TF_LUM(r, g, b) (((r) * 77 + (g) * 150 + (b) * 29) >> 8)
#define TF_BG(j) tf_is_bg(img + (j) * 4u, bg)
    for (x = 0; x < w; x++) {
        stack[top++] = x;
        stack[top++] = (size_t)(h - 1) * w + x;
    }
    for (y = 0; y < h; y++) {
        stack[top++] = (size_t)y * w;
        stack[top++] = (size_t)y * w + w - 1;
    }
    while (top > 0) {
        const size_t j = stack[--top];

        if (img[j * 4u + 3] == 0 || !TF_BG(j)) {
            continue;
        }
        img[j * 4u + 3] = 0;
        x = (unsigned)(j % w);
        y = (unsigned)(j / w);
        if (top + 4 > n) {
            continue;
        }
        if (x > 0) stack[top++] = j - 1;
        if (x + 1 < w) stack[top++] = j + 1;
        if (y > 0) stack[top++] = j - w;
        if (y + 1 < h) stack[top++] = j + w;
    }
#undef TF_BG
#undef TF_LUM
    free(stack);
}

static void tf_load(TfArt *a, const G3dSnapTex *tx)
{
    const char *pack = getenv("EIDOS_TEXPACK_DIR"), *dump = getenv("EIDOS_TEXDUMP_DIR");
    char path[1400];
    unsigned w = 0, h = 0, x, y, x0, y0, x1, y1, step = 1, cw, ch;
    float box[4], u, icx, mcx;
    u8 *img;

    a->state = 1;
    if (pack == NULL || pack[0] == '\0') {
        return;
    }
    tf_name(path, sizeof path, pack, tx->w, tx->h, a->key, "_inteiro.png");
    img = texpack_png_read(path, &w, &h);
    if (img == NULL) {
        return;
    }
    tf_name(path, sizeof path, pack, tx->w, tx->h, a->key, "_montado.txt");
    if (tf_read_txt(path, a, box) != 0 && dump != NULL) {
        tf_name(path, sizeof path, dump, tx->w, tx->h, a->key, "_montado.txt");
        a->npc = 0;
        if (tf_read_txt(path, a, box) != 0) {
            fprintf(stderr, "texpack: %ux%u_%08x%08x_inteiro.png sem o _montado.txt; fica o sprite\n", tx->w, tx->h,
                    (unsigned)(a->key >> 32), (unsigned)a->key);
            free(img);
            return;
        }
    }
    tf_cut_background(img, w, h);
    x0 = w;
    y0 = h;
    x1 = y1 = 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            u8 *p = img + ((size_t)y * w + x) * 4u;

            p[3] = p[3] >= 128 ? 255 : 0;
            if (p[3] != 0) {
                x0 = x < x0 ? x : x0;
                y0 = y < y0 ? y : y0;
                x1 = x + 1 > x1 ? x + 1 : x1;
                y1 = y + 1 > y1 ? y + 1 : y1;
            }
        }
    }
    if (x1 <= x0 || y1 <= y0) {
        free(img);
        return;
    }
    /* made smaller by whole steps to about TF_DENSITY pixels a texel of the
     * sprite (the screen shows a texel at about 6 pixels: more would only
     * flicker), and to TF_MAX_ART */
    {
        const float per = (float)(y1 - y0) / (box[3] - box[1]);

        step = per > TF_DENSITY ? (unsigned)(per / TF_DENSITY) : 1u;
    }
    /* cropped to the figure (2 pixels around) */
    x0 = x0 >= 2 ? x0 - 2 : 0;
    y0 = y0 >= 2 ? y0 - 2 : 0;
    x1 = x1 + 2 <= w ? x1 + 2 : w;
    y1 = y1 + 2 <= h ? y1 + 2 : h;
    while ((x1 - x0) / step > TF_MAX_ART || (y1 - y0) / step > TF_MAX_ART) {
        step++;
    }
    cw = (x1 - x0) / step;
    ch = (y1 - y0) / step;
    a->img = (u8 *)malloc((size_t)cw * ch * 4u);
    if (a->img == NULL) {
        free(img);
        return;
    }
    for (y = 0; y < ch; y++) {
        for (x = 0; x < cw; x++) {
            unsigned sum[4] = { 0, 0, 0, 0 }, n = 0, i, j, c;

            for (j = 0; j < step; j++) {
                for (i = 0; i < step; i++) {
                    const u8 *p = img + ((size_t)(y0 + y * step + j) * w + x0 + x * step + i) * 4u;

                    if (p[3] != 0) {
                        for (c = 0; c < 3; c++) {
                            sum[c] += p[c];
                        }
                        n++;
                    }
                }
            }
            for (c = 0; c < 3; c++) {
                a->img[((size_t)y * cw + x) * 4u + c] = (u8)(n ? sum[c] / n : 0);
            }
            a->img[((size_t)y * cw + x) * 4u + 3] = n * 2 >= step * step ? 255 : 0;
        }
    }
    free(img);
    a->iw = cw;
    a->ih = ch;
    /* the figure's box on the sprite's: the same height, side by side, the
     * feet on the feet */
    {
        const float fw = (float)(cw), fh = (float)(ch);
        float bx0 = 1e9f, by0 = 1e9f, bx1 = -1.0f, by1 = -1.0f;

        for (y = 0; y < ch; y++) {
            for (x = 0; x < cw; x++) {
                if (a->img[((size_t)y * cw + x) * 4u + 3] != 0) {
                    bx0 = fminf(bx0, (float)x);
                    by0 = fminf(by0, (float)y);
                    bx1 = fmaxf(bx1, (float)x + 1.0f);
                    by1 = fmaxf(by1, (float)y + 1.0f);
                }
            }
        }
        /* (the height: a drawing's arms and tail reach out as they please) */
        u = (box[3] - box[1]) / (by1 - by0);
        icx = (bx0 + bx1) * 0.5f;
        mcx = (box[0] + box[2]) * 0.5f;
        a->rx0 = mcx - icx * u;
        a->ry0 = box[3] - by1 * u;
        a->rx1 = a->rx0 + fw * u;
        a->ry1 = a->ry0 + fh * u;
    }
    /* the sheet in its own colours: the export's, else the most contrast seen */
    if (dump != NULL) {
        unsigned bw = 0, bh = 0;

        tf_name(path, sizeof path, dump, tx->w, tx->h, a->key, ".png");
        a->best = texpack_png_read(path, &bw, &bh);
        if (a->best != NULL && (bw != tx->w || bh != tx->h)) {
            free(a->best);
            a->best = NULL;
        }
        if (a->best != NULL) {
            a->bw = bw;
            a->bh = bh;
            a->best_con = texpack_contrast(a->best, bw, bh);
        }
    }
    a->state = 2;
    g_tf.n_loaded++;
    fprintf(stderr, "texpack: %ux%u_%08x%08x inteiro (%ux%u)\n", tx->w, tx->h, (unsigned)(a->key >> 32),
            (unsigned)a->key, cw, ch);
}

static TfArt *tf_art(u64 key, const G3dSnapTex *tx)
{
    size_t at;

    for (at = (size_t)(key % TF_ARTS);; at = (at + 1u) % TF_ARTS) {
        TfArt *a = &g_tf.art[at];

        if (a->key == key) {
            return a;
        }
        if (a->key == 0) {
            a->key = key;
            tf_load(a, tx);
            return a;
        }
        if ((at + 1u) % TF_ARTS == key % TF_ARTS) {
            return NULL;            /* (full) */
        }
    }
}

/* The image in the colours the sheet shows now (texpack.c's recolouring:
 * each channel as a * own + b over the opaque texels). */
static const u8 *tf_colour(TfArt *a, const G3dSnapTex *tx, u64 *variant)
{
    double sr[3] = { 0 }, sc[3] = { 0 }, srr[3] = { 0 }, src[3] = { 0 }, ga[3], gb[3], n = 0.0;
    size_t i, nt = (size_t)tx->w * tx->h, ni = (size_t)a->iw * a->ih;
    int c, same = 1;
    u64 texels;
    u8 *out;
    TfVariant *v;

    *variant = 0;
    {
        /* (the most contrast seen is the sprite in its own colours: a fade,
         * a flash and a silhouette all have less) */
        const float con = texpack_contrast(tx->rgba, tx->w, tx->h);

        if (a->best == NULL || a->bw != tx->w || a->bh != tx->h || con > a->best_con * 1.001f) {
            u8 *copy = (u8 *)malloc(nt * 4u);

            if (copy != NULL) {
                memcpy(copy, tx->rgba, nt * 4u);
                free(a->best);
                a->best = copy;
                a->bw = tx->w;
                a->bh = tx->h;
                a->best_con = con;
            }
        }
        if (a->best == NULL) {
            return a->img;
        }
    }
    for (i = 0; i < nt; i++) {
        const u8 *p = tx->rgba + i * 4u, *r = a->best + i * 4u;

        if (p[3] == 0 || r[3] == 0) {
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
        return a->img;
    }
    for (c = 0; c < 3; c++) {
        const double den = n * srr[c] - sr[c] * sr[c];

        ga[c] = den > 1e-6 ? (n * src[c] - sr[c] * sc[c]) / den : 0.0;
        gb[c] = (sc[c] - ga[c] * sr[c]) / n;
        if (ga[c] < 0.97 || ga[c] > 1.03 || gb[c] < -3.0 || gb[c] > 3.0) {
            same = 0;
        }
    }
    if (same) {
        return a->img;
    }
    texels = 1469598103934665603ull;
    for (c = 0; c < 3; c++) {
        texels = (texels ^ (u64)(long long)(ga[c] * 64.0)) * 1099511628211ull;
        texels = (texels ^ (u64)(long long)(gb[c] * 4.0)) * 1099511628211ull;
    }
    *variant = texels;
    for (i = 0; i < TF_VARIANTS; i++) {
        if (a->var[i].texels == texels && a->var[i].img != NULL) {
            return a->var[i].img;
        }
    }
    out = (u8 *)malloc(ni * 4u);
    if (out == NULL) {
        return a->img;
    }
    for (i = 0; i < ni; i++) {
        const u8 *p = a->img + i * 4u;
        u8 *o = out + i * 4u;

        for (c = 0; c < 3; c++) {
            const double x = ga[c] * p[c] + gb[c];

            o[c] = (u8)(x < 0.0 ? 0 : x > 255.0 ? 255 : (int)(x + 0.5));
        }
        o[3] = p[3];
    }
    /* (a picture the snapshot borrows: the one it replaces is 8 colourings
     * old, long drawn) */
    v = &a->var[a->var_next++ % TF_VARIANTS];
    free(v->img);
    v->img = out;
    v->texels = texels;
    return out;
}

/* ------------------------------------------------------------------ */
/* The edit                                                             */
/* ------------------------------------------------------------------ */

static u64 tf_texture_key(const G3dSnapTex *tx)
{
    size_t at;

    if (tx->content == 0) {
        return texpack_key(tx->rgba, tx->w, tx->h);
    }
    at = (size_t)(tx->content % 2048u);
    if (g_tf.names[at].content != tx->content) {
        g_tf.names[at].content = tx->content;
        g_tf.names[at].key = texpack_key(tx->rgba, tx->w, tx->h);
    }
    return g_tf.names[at].key;
}

typedef struct {
    s32 clip[4][4];
    const u8 *img;
    unsigned w, h;
    u64 content;
    u8 rgb[3];
    u32 attr, teximage, pltt;
} TfQuad;

void texpack_full_edit(G3dSnapshot *s)
{
    static s32 *first, *next;
    static u32 cap;
    static TfPoly pcs[TF_MAX_PIECES];
    TfQuad quads[16];
    unsigned nq = 0, ti, n_tex = s->n_tex;
    const int use = texpack_use(), dump = texpack_dump();
    u32 i;

    if ((!use && !dump) || s->poly_tex == NULL || n_tex == 0) {
        return;
    }
    if (cap < n_tex || cap < s->n_polys) {
        const u32 nc = (n_tex > s->n_polys ? n_tex : s->n_polys) + 256u;
        s32 *nf = (s32 *)realloc(first, nc * sizeof *nf), *nn;

        if (nf == NULL) {
            return;
        }
        first = nf;
        nn = (s32 *)realloc(next, nc * sizeof *nn);
        if (nn == NULL) {
            return;
        }
        next = nn;
        cap = nc;
    }
    for (ti = 0; ti < n_tex; ti++) {
        first[ti] = -1;
    }
    for (i = s->n_polys; i-- > 0;) {
        const s32 t = s->poly_tex[i];

        if (t >= 0 && (u32)t < n_tex) {
            next[i] = first[t];
            first[t] = (s32)i;
        }
    }
    for (ti = 0; ti < n_tex; ti++) {
        G3dSnapTex *tx = &s->tex[ti];
        unsigned n = 0, all = 0;
        s32 pi;
        u64 key;

        if (first[ti] < 0 || tx->cap || tx->borrowed || tx->rgba == NULL || tx->w * tx->h > 512u * 512u) {
            continue;
        }
        for (pi = first[ti]; pi >= 0; pi = next[pi]) {
            all++;
            if (n < TF_MAX_PIECES && tf_poly(s, (u32)pi, &pcs[n]) == 0) {
                n++;
            }
        }
        /* a sheet's pieces: a few quads, each a part of the texture */
        if (n < 2 || n != all || all > TF_MAX_PIECES) {
            continue;
        }
        for (i = 0; i < n; i++) {
            if ((pcs[i].u1 - pcs[i].u0) * (pcs[i].v1 - pcs[i].v0) > 0.6f * (float)(tx->w * tx->h)) {
                break;
            }
        }
        if (i < n) {
            continue;
        }
        key = tf_texture_key(tx);
        if (dump) {
            TfPoly copy[TF_MAX_PIECES];

            memcpy(copy, pcs, n * sizeof *pcs);
            tf_export(tx, key, copy, n);
        }
        if (use && nq < 16) {
            TfArt *a = tf_art(key, tx);
            const TfPiece *best = NULL;
            const TfPoly *anchor = NULL;
            float area = 0.0f;
            unsigned j;

            if (a == NULL || a->state != 2) {
                continue;
            }
            /* the anchor: the largest piece the export saw that is drawn now */
            for (i = 0; i < n; i++) {
                const float ar = (pcs[i].u1 - pcs[i].u0) * (pcs[i].v1 - pcs[i].v0);

                if (ar <= area) {
                    continue;
                }
                for (j = 0; j < a->npc; j++) {
                    const TfPiece *p = &a->pc[j];

                    if (fabsf(p->u0 - pcs[i].u0) < 0.6f && fabsf(p->v0 - pcs[i].v0) < 0.6f
                        && fabsf(p->u1 - pcs[i].u1) < 0.6f && fabsf(p->v1 - pcs[i].v1) < 0.6f) {
                        best = p;
                        anchor = &pcs[i];
                        area = ar;
                        break;
                    }
                }
            }
            if (anchor == NULL) {
                continue;
            }
            {
                float base[4], du[4], dv[4], ur, vr, inv[6], det;
                const float *A = best->a;
                const float corner[4][2] = { { a->rx0, a->ry0 }, { a->rx1, a->ry0 }, { a->rx1, a->ry1 }, { a->rx0, a->ry1 } };
                TfQuad *q = &quads[nq];
                const G3dPoly *ap = &s->polys[anchor->poly];
                const G3dVertex *av = &s->verts[s->idx[ap->first]];
                u64 variant;
                int k, c;

                if (tf_affine(anchor, &anchor->c[0][0], 4, 4, base, du, dv, &ur, &vr) != 0) {
                    continue;
                }
                det = A[0] * A[4] - A[1] * A[3];
                if (fabsf(det) < 1e-6f) {
                    continue;
                }
                inv[0] = A[4] / det;
                inv[1] = -A[1] / det;
                inv[3] = -A[3] / det;
                inv[4] = A[0] / det;
                inv[2] = -(inv[0] * A[2] + inv[1] * A[5]);
                inv[5] = -(inv[3] * A[2] + inv[4] * A[5]);
                for (k = 0; k < 4; k++) {
                    const float u = inv[0] * corner[k][0] + inv[1] * corner[k][1] + inv[2];
                    const float v = inv[3] * corner[k][0] + inv[4] * corner[k][1] + inv[5];

                    for (c = 0; c < 4; c++) {
                        const float val = base[c] + du[c] * (u - ur) + dv[c] * (v - vr);

                        q->clip[k][c] = (s32)lrintf(val);
                    }
                }
                q->img = tf_colour(a, tx, &variant);
                q->w = a->iw;
                q->h = a->ih;
                q->content = (a->key ^ 0x1F0A2E57C3B9D461ull) ^ variant;
                if (q->content == 0) {
                    q->content = 1;
                }
                q->rgb[0] = av->r;
                q->rgb[1] = av->g;
                q->rgb[2] = av->b;
                q->attr = ap->attr;
                q->teximage = ap->teximage & 0xFFFFu;
                q->pltt = ap->pltt_base;
                nq++;
                /* the pieces give way to the image */
                for (pi = first[ti]; pi >= 0; pi = next[pi]) {
                    s->polys[pi].count = 0;
                }
            }
        }
    }
    for (i = 0; i < nq; i++) {
        const TfQuad *q = &quads[i];
        const s32 st[4][2] = { { 0, 0 }, { (s32)(q->w << 4), 0 }, { (s32)(q->w << 4), (s32)(q->h << 4) },
                               { 0, (s32)(q->h << 4) } };

        if (g3d_hw_snapshot_add_quad_tiled(q->clip, st, q->img, q->w, q->h, q->content, 0, q->rgb) == 0) {
            G3dPoly *p = &s->polys[s->n_polys - 1u];

            /* drawn as the pieces were (their light, alpha and polygon ID;
             * their texture's address and palette, which the one-screen
             * battle knows the sprite by); not repeated: the renderer
             * repeats only a power-of-two size, as the DS does */
            p->attr = q->attr;
            p->teximage = q->teximage;
            p->pltt_base = q->pltt;
        }
    }
}
