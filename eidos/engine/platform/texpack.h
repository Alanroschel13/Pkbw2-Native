/*
 * engine/platform/texpack.h -- HD texture packs, as the 3DS emulators have
 * them: each texture the GPU renderer uploads is known by a hash of its
 * texels, and a PNG of that name in the pack's folder takes its place.
 *
 * The folders (set by the front end, engine/boot_bw2/main.c):
 *   EIDOS_TEXPACK_DIR   the pack: <size>_<hash>.png, an image 2 to 8 times
 *                       the texture's size each way (the same times both)
 *   EIDOS_TEXDUMP_DIR   where the textures are written while the export is
 *                       on, under the names the pack takes
 * The pack and the export are switched on and off at run time
 * (texpack_set_use, texpack_set_dump).
 */

#ifndef EIDOS_TEXPACK_H
#define EIDOS_TEXPACK_H

#include "types.h"

/* The pack's image for a texture of w x h texels (rgba, RGBA8), or NULL.
 * *k is how many times finer it is.  The image stays the pack's. */
const u8 *texpack_find(const u8 *rgba, unsigned w, unsigned h, int *k);

/* A texture seen by the renderer: written to the export folder while the
 * export is on (once each). */
void texpack_seen(const u8 *rgba, unsigned w, unsigned h);

void texpack_set_use(int on);
void texpack_set_dump(int on);
int  texpack_use(void);
int  texpack_dump(void);
/* textures written by the export, images found in the pack */
unsigned texpack_dumped(void);
unsigned texpack_loaded(void);
/* changes when the pack or the export is switched: the renderer uploads its
 * textures again */
unsigned texpack_generation(void);
/* the name a texture goes by (the file <w>x<h>_<16 hex digits>.png) and how
 * much its colours spread (the luma's variance over its opaque texels) */
u64 texpack_key(const u8 *rgba, unsigned w, unsigned h);
float texpack_contrast(const u8 *rgba, unsigned w, unsigned h);

/* RGBA PNG files (stored deflate blocks to write; any 8-bit PNG to read:
 * grey, RGB, palette, grey+alpha, RGBA, not interlaced) */
int texpack_png_write(const char *path, const u8 *rgba, unsigned w, unsigned h);
u8 *texpack_png_read(const char *path, unsigned *w, unsigned *h);

#endif
