/*
 * engine/boot_bw2/bmap_off.c -- the GPU presenter's battle scenery, off.
 *
 * The GPU 3D renderer (engine/platform/plat_g3d.c) can draw Black's battle
 * scenery remade in full 3D (engine/world/bmap*.c).  Black 2 has no such
 * scenery, so its runner links these answers instead: no scene has leaves to
 * move and no mount to hide, and every frame is the game's own 3D.
 */

#include <stddef.h>

#include "bmap.h"
#include "bmap_leaf.h"

int bmap_mount_hidden(void)
{
    return 0;
}

int bmap_leaf_rule(void)
{
    return 0;
}

const BmapLeafItem *bmap_leaf_plan(const BmapScene *sc, unsigned gen, const BmapLeafView *v,
                                   const float r[4][4], unsigned *n)
{
    (void)sc;
    (void)gen;
    (void)v;
    (void)r;
    if (n != NULL) {
        *n = 0u;
    }
    return NULL;
}

unsigned bmap_leaf_seek(const BmapLeafItem *it, unsigned n, unsigned leaf)
{
    (void)it;
    (void)n;
    (void)leaf;
    return 0u;
}
