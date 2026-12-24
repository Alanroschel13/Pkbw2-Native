/*
 * engine/platform/texpack_full.h -- a sprite drawn whole from one HD image.
 *
 * The game draws a Pokemon (and a trainer) in battle as pieces cut from a
 * sheet (head, body, arms: texpack.h names the sheet <w>x<h>_<hash>), each
 * piece a quad that the game's animation moves.  With the pack on, a sheet
 * that has an image <name>_inteiro.png in the pack folder is drawn as that
 * one image in place of its pieces: a quad in the plane of the pieces,
 * placed by the largest piece, so the image follows what the game does with
 * the sprite (the ball's flash, the hops, the hits, the faint), lit and
 * faded as the pieces are.
 *
 * <name>_inteiro.png: the whole figure, any size (up to 4096), PNG.  With
 * a transparent background it is used as it is; with none, the colour of its
 * border is taken away (and a shadow on it).  It is fitted to the figure the
 * game shows: the same height, side by side, the feet on the feet.
 *
 * With the export on, each sheet the game draws as pieces is also written as
 * <name>_montado.png (the figure put together as the game shows it, one
 * texel a pixel: what the image redraws) and <name>_montado.txt (where each
 * piece goes: the pack reads it from the pack folder or the export folder).
 */
#ifndef EIDOS_TEXPACK_FULL_H
#define EIDOS_TEXPACK_FULL_H

#include "hw3d.h"

/* the snapshot edit (g3d_hw_set_snapshot_edit) */
void texpack_full_edit(G3dSnapshot *s);
unsigned texpack_full_loaded(void);

#endif
