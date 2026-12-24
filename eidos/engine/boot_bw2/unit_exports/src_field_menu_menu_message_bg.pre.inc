/* eidos: ListMenuUI_Update's BmpMenuList_Update call also tells the port
 * which list and window run this frame (ui_bridge.c, bw_ui_field_menu_seen);
 * the menu's free forgets it. */
#include "system/ui/ui_bmp_menu_list.h"
s32 eidos_msgbg_list_update(void *menu, BmpMenuList *list);
void eidos_msgbg_list_free(BmpMenuList *list, u16 *listTop, u16 *cursorRow);
#define BmpMenuList_Update(l) eidos_msgbg_list_update(menu, (l))
#define BmpMenuList_Free(l, a, b) eidos_msgbg_list_free((l), (a), (b))
