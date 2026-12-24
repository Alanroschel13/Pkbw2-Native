/*
 * After Black 2's Poke Mart (overlay 36): what the eidos interface reads of
 * it (engine/ui/recipe_shop.c), from the game's own ShopScriptWork.
 */
#undef GFL_HeapAllocate
#undef GFL_HeapFree

void *GFL_HeapAllocate(HeapID heapId, u32 size, BOOL clear, const char *file, u16 line);
void GFL_HeapFree(void *ptr);

static ShopScriptWork *sEidosShop;

void *eidos_shop_heap_allocate(HeapID heapId, u32 size, BOOL clear, const char *file, u16 line)
{
    void *p = GFL_HeapAllocate(heapId, size, clear, file, line);

    if (size == sizeof(ShopScriptWork)) {
        sEidosShop = (ShopScriptWork *)p;
    }
    return p;
}

void eidos_shop_heap_free(void *ptr)
{
    if (ptr != NULL && ptr == (void *)sEidosShop) {
        sEidosShop = NULL;
    }
    GFL_HeapFree(ptr);
}

/* The shop now, or 0 when none is open: out[0] the script's sequence
 * (SHOP_SEQUENCE_*, 4 while the menu runs), out[1] the menu's
 * (SHOP_UI_SEQUENCE_*), out[2] the entries, out[3] SHOP_LIST_*, out[4]
 * SHOP_CURRENCY_*, out[5] the list's cursor (top + row), out[6] the yes/no
 * menu's cursor or -1, out[7] the picked item, out[8] its price, out[9] the
 * most that can be bought, out[10] the amount, out[11] the balance. */
int bw2_shop_info(int *out)
{
    ShopScriptWork *s = sEidosShop;
    ShopUIWork *w;
    u16 top = 0, row = 0;

    if (s == NULL) {
        return 0;
    }
    w = &s->work;
    out[0] = s->state;
    out[1] = w->state;
    out[2] = w->entryCount;
    out[3] = w->listMode;
    out[4] = w->currency;
    if (w->list != NULL && s->state == SHOP_SEQUENCE_UPDATE_UI && w->state != SHOP_UI_SEQUENCE_INIT
        && w->state != SHOP_UI_SEQUENCE_EXIT) {
        BmpMenuList_GetPosition(w->list, &top, &row);
    }
    out[5] = (int)top + (int)row;
    out[6] = w->confirmDialog != NULL && w->state == SHOP_UI_SEQUENCE_WAIT_CONFIRM ? w->confirmDialog->cursorPos : -1;
    out[7] = w->item;
    out[8] = (int)w->price;
    out[9] = (int)w->maxAmount;
    out[10] = w->amount;
    out[11] = (w->trainerCard != NULL || w->currency != SHOP_CURRENCY_MONEY) ? (int)ShopUI_GetBalance(w) : 0;
    return 1;
}

/* Entry i of the list: the item (or the move) and its price. */
int bw2_shop_entry(int i, u16 *item, u32 *price)
{
    ShopScriptWork *s = sEidosShop;

    if (s == NULL || i < 0 || i >= s->work.entryCount || i >= 45) {
        return 0;
    }
    *item = s->work.entries[i].item;
    *price = s->work.entries[i].price;
    return 1;
}

/* How many of an item the bag holds. */
u32 bw2_shop_bag_count(u16 item)
{
    ShopScriptWork *s = sEidosShop;

    if (s == NULL || s->work.bag == NULL) {
        return 0;
    }
    return BagSave_GetItemCountByID(s->work.bag, item, s->work.heapId);
}

/* The message the menu prints, and the shop's message bank. */
void *bw2_shop_message(void)
{
    return sEidosShop != NULL ? (void *)sEidosShop->work.message : NULL;
}

void *bw2_shop_message_data(void)
{
    return sEidosShop != NULL ? (void *)sEidosShop->work.messageData : NULL;
}

/* The list's last row ("Cancel") in the shop's message bank. */
u32 bw2_shop_cancel_text_id(void)
{
    return ScrcmdShop_Text_Cancel;
}
