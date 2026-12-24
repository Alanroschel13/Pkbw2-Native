/* The battle's field model (the ground disc and the sky): with the map
 * behind the battle (engine/boot_bw2/battle_backdrop.c) it is not drawn. */
#include "gfl/g3d/g3d_system.h"
void eidos_bfield_draw(G3DActor *obj, const SRTMatrix *mdlMtx);
#define GFL_G3DSystemDrawObj(o, m) eidos_bfield_draw((o), (m))
