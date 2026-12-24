/*
 * engine/boot_bw2/unit_exports/src_app_bag_bag_item_menu.inc -- what the
 * eidos Bag (engine/ui/recipe_bag.c) needs from Black 2's Bag unit.
 *
 * cmake/bw2.cmake includes this at the end of the unit's wrapper, in the
 * unit itself: the Bag's states (ItemMenu_State*) are static, so only code
 * of the unit can name them.  The recipe asks which kind of screen the
 * state in ItemMenuWork.state is, and draws the list, the action menu and
 * the dialogs from the work area; nothing here changes the game.
 */
int bw2_bag_state_kind(const void *state)
{
    static const struct {
        ItemMenuState state;
        signed char kind;
    } k[] = {
        /* 1: the list, and the moments it passes through */
        { ItemMenu_StateList, 1 },
        { ItemMenu_StateFlashCursor, 1 },
        { ItemMenu_StateSelectItem, 1 },
        { ItemMenu_StateFadeIn, 1 },
        { ItemMenu_StateWaitFadeIn, 1 },
        { ItemMenu_StateWaitPocketArrow, 1 },
        { ItemMenu_StatePocketArrowDone, 1 },
        { ItemMenu_StateWaitButton, 1 },
        { ItemMenu_StateReturnToList, 1 },
        /* 2: the item's action menu */
        { ItemMenu_StateItemMenu, 2 },
        /* 3: how many */
        { ItemMenu_StateToss, 3 },
        { ItemMenu_StateTossQuantity, 3 },
        { ItemMenu_StateSell, 3 },
        { ItemMenu_StateSellQuantity, 3 },
        /* 4: a yes/no question */
        { ItemMenu_StateTossConfirm, 4 },
        { ItemMenu_StateSellConfirm, 4 },
        { ItemMenu_StateTMBootUp, 4 },
        /* 5: a message that waits for a key */
        { ItemMenu_StateWaitMessage, 5 },
        { ItemMenu_StateShowMessage, 5 },
        { ItemMenu_StateWaitTossMessage, 5 },
        { ItemMenu_StateSellWaitMessage, 5 },
        { ItemMenu_StateFreeSpaceWaitMessage, 5 },
        { ItemMenu_StateSortWaitMessage, 5 },
        { ItemMenu_StateTMShowMove, 5 },
        /* 6: the other moments of a dialog */
        { ItemMenu_StateTossAsk, 6 },
        { ItemMenu_StateSellAsk, 6 },
        { ItemMenu_StateTMAskBootUp, 6 },
        { ItemMenu_StateTMBootUpSound, 6 },
        { ItemMenu_StateUseTM, 6 },
        { ItemMenu_StateUseRepel, 6 },
        { ItemMenu_StateUseLightStone, 6 },
        { ItemMenu_StateSellEnd, 6 },
        { ItemMenu_StateTossCancel, 6 },
        { ItemMenu_StateSellCancel, 6 },
        /* 7: screens the recipe does not draw (moving items, sorting,
         * the Free Space filter): the game's own */
        { ItemMenu_StateMoveItem, 7 },
        { ItemMenu_StateMoveFreeSpace, 7 },
        { ItemMenu_StateOpenSortMenu, 7 },
        { ItemMenu_StateSortMenu, 7 },
        { ItemMenu_StateSortDone, 7 },
        { ItemMenu_StateOpenFilterMenu, 7 },
        { ItemMenu_StateFilterMenu, 7 },
        { ItemMenu_StateFilterDone, 7 },
    };
    unsigned i;

    for (i = 0; i < sizeof k / sizeof k[0]; i++) {
        if ((const void *)k[i].state == state) {
            return k[i].kind;
        }
    }
    return 0;
}
