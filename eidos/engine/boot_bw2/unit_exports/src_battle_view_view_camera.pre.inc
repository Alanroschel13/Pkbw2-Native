/* The battle camera as the game sets it (eye and target, shake included):
 * the map behind the battle is drawn with it
 * (engine/boot_bw2/battle_backdrop.c). */
#include "gfl/g3d/g3d_system.h"
void eidos_bcam_flush(G3DCamera *cam);
#define GFL_G3DCameraFlush(c) eidos_bcam_flush(c)
