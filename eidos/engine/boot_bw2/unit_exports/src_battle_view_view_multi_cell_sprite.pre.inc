/* The battle's sprites, each frame before they are drawn: their places go
 * to the map behind the battle (engine/boot_bw2/battle_backdrop.c).  The
 * header first, so its prototype stays as it is. */
#include "types.h"
#include "pml/pml_multi_cell_sprite.h"
#include "battle/view/view_multi_cell_sprite.h"
void eidos_bmcss_draw(BattleViewMultiCellSprite *work, MultiCellSpriteSystem *sys);
#define MultiCellSpriteSystem_Draw(s) eidos_bmcss_draw(work, (s))
