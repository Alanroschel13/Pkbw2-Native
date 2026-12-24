/* The battle's two platforms: with the map behind the battle
 * (engine/boot_bw2/battle_backdrop.c) the Pokemon stand on its ground. */
#include "gfl/g3d/g3d_system.h"
void eidos_bstage_draw(G3DActor *obj, const SRTMatrix *mdlMtx);
#define GFL_G3DSystemDrawObj(o, m) eidos_bstage_draw((o), (m))
