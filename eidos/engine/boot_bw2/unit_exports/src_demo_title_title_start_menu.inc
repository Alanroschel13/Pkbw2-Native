/*
 * After Black 2's start menu (overlay 162): what the eidos interface reads
 * of it (engine/ui/title/menu_bw2.c), from the game's own StartMenuWork and
 * the save it shows.
 */
#include "pml/pml_pokemon_party.h"

#undef GFL_ProcInitSubsystem
#undef GFL_ProcReleaseSubsystem

void *GFL_ProcInitSubsystem(GameProc *proc, u32 size, HeapID heapId);
void GFL_ProcReleaseSubsystem(GameProc *proc);

static StartMenuWork *sEidosStartMenu;

void *eidos_startmenu_init_subsystem(GameProc *proc, u32 size, HeapID heapId)
{
    void *w = GFL_ProcInitSubsystem(proc, size, heapId);

    if (size == sizeof(StartMenuWork)) {
        sEidosStartMenu = (StartMenuWork *)w;
    }
    return w;
}

void eidos_startmenu_release_subsystem(GameProc *proc)
{
    sEidosStartMenu = NULL;
    GFL_ProcReleaseSubsystem(proc);
}

void *bw2_startmenu_work(void)
{
    return sEidosStartMenu;
}

/* The menu now: out[0] state (0 STATE_SETUP .. STATE_SELECT 5, STATE_SCROLL
 * 6, the flows after), out[1] the cursor, out[2] the rows, out[3..11] the
 * rows' items (ITEM_*), out[12] 1 while a notice or a question is up. */
int bw2_startmenu_info(const void *work, int *out)
{
    const StartMenuWork *w = (const StartMenuWork *)work;
    int i, n = 0;

    if (w == NULL) {
        return 0;
    }
    out[0] = (int)w->state;
    out[1] = w->cursor;
    for (i = 0; i < ITEM_COUNT && w->items[i] != ITEM_NONE; i++) {
        out[3 + n++] = w->items[i];
    }
    out[2] = n;
    out[12] = w->dialog != NULL;
    return 1;
}

/* The save the menu continues (CONTINUE is its first row): the player's
 * name (u16, 0xFFFF-ended, up to 8), gender, hours, minutes, badges, the
 * Pokemon seen (-1 before the Pokedex), and the party's species, forms and
 * eggs. */
int bw2_startmenu_save(const void *work, u16 *name, int *num, u16 *species, u8 *forms, u8 *eggs)
{
    const StartMenuWork *w = (const StartMenuWork *)work;
    PlayTime *time;
    PokemonParty *party;
    const u16 *nm;
    int i, n;

    if (w == NULL || w->save == NULL || w->playerInfo == NULL) {
        return 0;
    }
    nm = GetPlayerName(w->playerInfo);
    for (i = 0; i < 8; i++) {
        name[i] = nm != NULL ? nm[i] : 0xFFFF;
    }
    name[8] = 0xFFFF;
    num[0] = (int)getTrainerGender(w->playerInfo);
    time = SaveControl_GetPlayTime(w->save);
    num[1] = time != NULL ? PlayTime_GetHours(time) : 0;
    num[2] = time != NULL ? PlayTime_GetMinutes(time) : 0;
    num[3] = (int)getBadgeCount(getTrainerGameInfoAddress(w->save));
    num[4] = w->eventWork != NULL && EventWork_FlagGet(w->eventWork, 0x962) == TRUE
                 ? (int)countSeenDexPokes(getPokedexSaveAddress(w->save), HEAPID_START_MENU)
                 : -1;
    party = SaveControl_GetPokemonPartySave(w->save);
    n = party != NULL ? PokemonParty_GetPkmCount(party) : 0;
    for (i = 0; i < n && i < 6; i++) {
        PartyPkm *pkm = PokemonParty_GetPkm(party, (u32)i);
        /* (Black's numbers: species 0x05, form 0x6F, egg 0x4C, constants/pokemon.h) */

        species[i] = (u16)PokemonParty_GetParam(pkm, (PkmField)0x05, NULL);
        forms[i] = (u8)PokemonParty_GetParam(pkm, (PkmField)0x6F, NULL);
        eggs[i] = PokemonParty_GetParam(pkm, (PkmField)0x4C, NULL) != 0;
    }
    num[5] = i;
    return 1;
}

/* The bitmap window of the menu's message (the notices, the questions). */
void *bw2_startmenu_message_window(const void *work)
{
    const StartMenuWork *w = (const StartMenuWork *)work;

    return w != NULL ? (void *)w->windows[WINDOW_MESSAGE].window : NULL;
}
