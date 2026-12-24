#undef BmpMenuList_Update
#undef BmpMenuList_Free
extern void bw_ui_field_menu_seen(const void *menuList, const void *bmpWin);
extern void bw_ui_field_menu_gone(const void *menuList);

s32 eidos_msgbg_list_update(void *menu, BmpMenuList *list)
{
    bw_ui_field_menu_seen(list, ((ListMenuUI *)menu)->window);
    return BmpMenuList_Update(list);
}

void eidos_msgbg_list_free(BmpMenuList *list, u16 *listTop, u16 *cursorRow)
{
    bw_ui_field_menu_gone(list);
    BmpMenuList_Free(list, listTop, cursorRow);
}
