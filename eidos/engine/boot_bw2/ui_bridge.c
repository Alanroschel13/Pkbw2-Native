/*
 * engine/boot_bw2/ui_bridge.c -- the game's side of the eidos interface
 * (engine/ui) for Black 2 / White 2.
 *
 * The interface was written against Black's game (src/game): it reads the
 * game's records by Black's names and offsets.  Black 2 is the same engine
 * a year on; most of its records have the same layout (GameSystem, the
 * field's message BG, the talk windows, BmpWin and its bitmap were checked
 * one by one with the offsets of pokebw2's structs), and its functions have
 * other names.  Each function here has Black's name, the one the interface
 * calls, and does what Black's did with Black 2's game.  Where a layout
 * differs, the interface's file says so under EIDOS_FAMILY_BW2.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "types.h"
int bw_ds_game_ptr(const void *p);

static inline u32 br_rd32(const void *p, u32 off)
{
    u32 v;

    memcpy(&v, (const u8 *)p + off, sizeof v);
    return v;
}

static inline void *br_rdp(const void *p, u32 off)
{
    return (void *)(uintptr_t)br_rd32(p, off);
}

/* ---- the game system ---------------------------------------------------
 * GameSystem (system/game/game_system.h): event 0x18, gameData 0x1C,
 * field 0x20, as Black's.  The interface reads the pointer through
 * bw_dsref__GameSystemGlobal (engine/ui/game_state.c). */

extern void *g_GameSystem;
void *bw_dsref__GameSystemGlobal = &g_GameSystem;

void *GAMESYSTEM_GetEvent(void *gameSystem)
{
    return gameSystem != NULL ? br_rdp(gameSystem, 0x18) : NULL;
}

int GAMESYSTEM_IsEventActive(void *gameSystem)
{
    return GAMESYSTEM_GetEvent(gameSystem) != NULL;
}

/* ---- the field ---------------------------------------------------------
 * Field (field/field_internal.h): subscreen 0x24, messageBGSystem 0x28,
 * placeName 0x30 (Black's FieldMap has its message BG and place name at
 * the same places). */

void *ov021_FIELDMAP_GetMsgBg(void *fieldMap)
{
    return fieldMap != NULL ? br_rdp(fieldMap, 0x28) : NULL;
}

void *FIELDMAP_GetPlaceName(void *fieldMap)
{
    return fieldMap != NULL ? br_rdp(fieldMap, 0x30) : NULL;
}

/* The zone's place name and the cached clock (zone_data.h, the RTC's
 * cache), under Black's names. */
extern u16 ZoneData_GetPlaceNameID(u16 zoneId);
extern void RTC_GetCachedTime(void *time);

u32 ZONEDATA_GetPlaceNameId(u32 id)
{
    return ZoneData_GetPlaceNameID((u16)id);
}

/* The experience a level starts at (pml_pokemon_tool.c), under Black's
 * names: the summary's "To Next Lv." and the battle's experience bar. */
extern u32 PML_UtilGetPkmLvExp(u16 species, u16 form, u16 level);
extern u32 getExpForPkm_Wrapper(void *pkm);

u32 POKE_TOOL_GetExpForLevel(u32 species, u32 form, u32 level)
{
    return PML_UtilGetPkmLvExp((u16)species, (u16)form, (u16)level);
}

u32 POKE_TOOL_GetLevelMinExp(void *pp)
{
    return getExpForPkm_Wrapper(pp);
}

void GF_STANDARD_GetCachedTime(u32 *time)
{
    RTC_GetCachedTime(time);
}

/* ---- the battle ---------------------------------------------------------
 * The battle runs in overlay 167 (BattleMain) with its view's effects in
 * 168 (BattleViewEffect).  Their records are Black's: the effect work's
 * gauges at 0x1A4, the setup (style 0x1BC, main module 0x1E4), the main
 * module's view core at 0x04, the upper screen's message window and texts.
 * engine/ui/battle/ says where Black 2's differ. */
extern int bw_overlay_is_loaded(u32 id);
extern void *BattleViewEffect_GetWork(void);
extern u8 GetPlayerClientID(void *mainModule);
extern u32 ov167_GetOpponentClientID(void *mainModule, u8 clientId, u8 other);
extern u32 PokemonParty_GetParam(void *pokemon, u32 param, void *buf);

/* Black's input mode (0 keys, 1 touch) is Black 2's "using touch" flag:
 * the interface sets the keys before it presses one, and the Bag's cursor
 * shows in key mode only (engine/ui/game_state.c, recipe_bag.c). */
extern int GCTX_HIDIsUsingTouch(void);
extern void GCTX_HIDSetUsingTouch(int touch);

u32 UI_GetInputMode(void)
{
    return GCTX_HIDIsUsingTouch() ? 1u : 0u;
}

void UI_SetInputMode(u32 mode)
{
    GCTX_HIDSetUsingTouch(mode != 0);
}

/* Black's move data (type 0, category 2, power 3, accuracy 4, PP 5) is
 * Black 2's PML_MoveGetParam, with the same parameter numbers
 * (pokebw2 include/pml/pml_move_tool.h): the battle's move menu, the Bag's
 * TM details and the move relearner read it. */
extern s32 PML_MoveGetParam(u16 move, u32 param);

u32 WAZA_TOOL_GetParam(u32 move, u32 param)
{
    return (u32)PML_MoveGetParam((u16)move, param);
}

void *bw2_battle_effect(void)
{
    if (!bw_overlay_is_loaded(167) || !bw_overlay_is_loaded(168)) {
        return NULL;
    }
    return BattleViewEffect_GetWork();
}

u32 ov093_BTL_MAIN_GetOwnClientId(void *mainModule)
{
    return GetPlayerClientID(mainModule);
}

u32 ov093_BTL_MAIN_GetOpponentClient(void *mainModule, u32 clientId, u32 other)
{
    return ov167_GetOpponentClientID(mainModule, (u8)clientId, (u8)other);
}

/* the party's values by Black's field numbers, which Black 2 keeps
 * (constants/pokemon.h: species 0x05, form 0x6F, nickname 0x73) */
u32 POKE_TOOL_GetPartyValue(void *pokemon, u32 param, u32 arg)
{
    return PokemonParty_GetParam(pokemon, param, (void *)(uintptr_t)arg);
}

/* ---- the party and the player ------------------------------------------ */
extern void *GameData_GetParty(void *gameData);
extern void *PokemonParty_GetPkm(void *party, u32 index);
extern int PokemonParty_GetPkmCount(void *party);

void *GAME_DATA_GetMyParty(const void *gameData)
{
    return gameData != NULL ? GameData_GetParty((void *)gameData) : NULL;
}

u32 POKEPARTY_GetCount(const void *party)
{
    return party != NULL ? (u32)PokemonParty_GetPkmCount((void *)party) : 0u;
}

void *POKEPARTY_GetMember(void *party, u32 pos)
{
    return party != NULL ? PokemonParty_GetPkm(party, pos) : NULL;
}

/* PlayerInfo (system/player/player_my_status.h) opens with the name, as
 * Black's MyStatus does */
const u16 *MYSTATUS_GetName(const void *myStatus)
{
    return (const u16 *)myStatus;
}

/* ---- the game's strings and menus -------------------------------------- */
extern void *GFL_MessageDataLoadStringBufferNew(void *messageData, u32 messageId);
extern void GFL_StringBufFree(void *stringBuffer);
extern void GFL_StringBufStoreString(const void *stringBuffer, u16 *dest, u32 size);
extern u8 AppTaskMenu_GetCursorPosition(void *menu);

void *MSGDATA_AllocString(void *bank, u32 index)
{
    return bank != NULL ? GFL_MessageDataLoadStringBufferNew(bank, index) : NULL;
}

void STRBUF_Delete(void *strbuf)
{
    if (strbuf != NULL) {
        GFL_StringBufFree(strbuf);
    }
}

void STRBUF_ToChars(void *strbuf, u16 *out, u32 max)
{
    GFL_StringBufStoreString(strbuf, out, max);
}

u8 APP_TASKMENU_GetCursorPos(const void *menu)
{
    return AppTaskMenu_GetCursorPosition((void *)menu);
}

/* ---- a test's view of where the player is -----------------------------
 * EIDOS_BW2_POSLOG=N: every N frames the zone (Field 0xE0) and the
 * player's grid cell on stderr, for scripted runs that walk somewhere. */

extern void *Field_GetPlayer(void *field);
extern void FieldPlayer_GetGPosition(void *player, s16 *x, s16 *y, s16 *z);
extern u16 Field_GetPlayerStateZoneID(void *field);

void bw2_ui_poslog(u32 frame)
{
    static int every = -1;
    void *field, *player;
    s16 x = 0, y = 0, z = 0;

    if (every < 0) {
        const char *e = getenv("EIDOS_BW2_POSLOG");

        every = e != NULL ? atoi(e) : 0;
    }
    if (every <= 0 || frame % (u32)every != 0u || g_GameSystem == NULL) {
        return;
    }
    field = br_rdp(g_GameSystem, 0x20);
    player = field != NULL ? Field_GetPlayer(field) : NULL;
    if (player == NULL) {
        fprintf(stderr, "eidos: pos %u: no field\n", frame);
        return;
    }
    FieldPlayer_GetGPosition(player, &x, &y, &z);
    {
        void *sub = br_rdp(field, 0x24);

        fprintf(stderr, "eidos: pos %u: zone %u x %d y %d z %d sub %d/%d field %p in-ram %d\n", frame,
                (unsigned)Field_GetPlayerStateZoneID(field), x, y, z,
                sub != NULL ? (int)br_rd32(sub, 0) : -1, sub != NULL ? (int)br_rd32(sub, 8) : -1,
                field, bw_ds_game_ptr(field));
    }
}

/*
 * The field's lists (yes / no, the scripts' menus): Black 2's
 * menu_message_bg.c (ListMenuUI_Update) tells the port which list and
 * window it runs this frame (unit_exports/src_field_menu_menu_message_bg.*),
 * so field.c draws the interface's own list over the game's window.
 */
extern u32 bw_input_frame_number(void) __attribute__((weak));
extern void BmpMenuList_GetPosition(void *list, u16 *listTop, u16 *cursorRow);

static const void *volatile g_bw2_menu_list, *volatile g_bw2_menu_win;
static volatile u32 g_bw2_menu_frame;

void bw_ui_field_menu_seen(const void *menuList, const void *bmpWin)
{
    g_bw2_menu_list = menuList;
    g_bw2_menu_win = bmpWin;
    g_bw2_menu_frame = bw_input_frame_number != NULL ? bw_input_frame_number() : 0u;
    if (getenv("EIDOS_BW2_MENULOG") != NULL) {
        const u8 *w = (const u8 *)bmpWin, *l = (const u8 *)menuList;
        fprintf(stderr, "menu: f%u list %p win %p magic %04x bg %u x %u y %u w %u h %u cnt %u rows %u\n",
                g_bw2_menu_frame, menuList, bmpWin, w ? (unsigned)(w[0] | w[1] << 8) : 0u, w ? w[2] : 0u,
                w ? w[3] : 0u, w ? w[4] : 0u, w ? w[5] : 0u, w ? w[6] : 0u,
                l ? (unsigned)(l[12] | l[13] << 8) : 0u, l ? (unsigned)(l[14] | l[15] << 8) : 0u);
    }
}

int bw_ui_field_menu_now(const void **menuList, const void **bmpWin)
{
    u32 now = bw_input_frame_number != NULL ? bw_input_frame_number() : 0u;

    if (g_bw2_menu_list == NULL || now - g_bw2_menu_frame > 2u) {
        return 0;
    }
    *menuList = g_bw2_menu_list;
    *bmpWin = g_bw2_menu_win;
    return 1;
}

void bw_ui_field_menu_gone(const void *menuList)
{
    if (g_bw2_menu_list == menuList) {
        g_bw2_menu_list = NULL;
        g_bw2_menu_win = NULL;
    }
}

void BMP_MENULIST_GetPos(void *menu, u16 *outScroll, u16 *outRow)
{
    BmpMenuList_GetPosition(menu, outScroll, outRow);
}
