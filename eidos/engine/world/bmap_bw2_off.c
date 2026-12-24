/*
 * engine/world/bmap_bw2_off.c -- the parts of the battle scenery that are
 * Black and White's own, off for Black 2 and White 2.
 *
 * The remade models (engine/world/remade/), the gym gimmicks
 * (bmap_gimmick.c) and the stadium's shell (map/repair/stadium.c) are keyed
 * by Black's model ids and zone numbers.  Black 2's maps use the same
 * numbers for other things, so its scene builds from the map files alone.
 */

#include <stddef.h>

#include "map/map.h"
#include "bmap_gimmick.h"
#include "bmap_remade.h"

const BmapRemade *bmap_remade_find(const char *name)
{
    (void)name;
    return NULL;
}

const BmapRemade *bmap_remade_at(unsigned i)
{
    (void)i;
    return NULL;
}

const BmapRemade *bmap_remade_picture_at(unsigned i)
{
    (void)i;
    return NULL;
}

unsigned bmap_gimmick_models(unsigned zone, const BmapGimmickModel **out)
{
    (void)zone;
    if (out != NULL) {
        *out = NULL;
    }
    return 0;
}

unsigned bmap_gimmick_floors(unsigned zone, BmapGimmickFloor *out, unsigned max)
{
    (void)zone;
    (void)out;
    (void)max;
    return 0;
}

int bmap_gimmick_lift_anim(unsigned zone, unsigned lift, unsigned model, int state)
{
    (void)zone;
    (void)lift;
    (void)model;
    (void)state;
    return -1;
}

void bmap_stadium_shell(BmapScene *s, unsigned zone)
{
    (void)s;
    (void)zone;
}
