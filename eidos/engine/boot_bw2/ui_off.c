/*
 * engine/boot_bw2/ui_off.c -- what Black 2's runner has not got of Black's
 * eidos, for the interface (engine/ui): multiplayer, mods, the settings
 * screen's platform setters, and the game calls of screens not yet made for
 * Black 2 (the PC boxes, the bag's program).  Each answers "none" (zero,
 * NULL, no session, no mod) and says once in the log that it was asked,
 * so a screen that reaches one shows where Black 2 still needs its own.
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include "types.h"
typedef uintptr_t PcbArg;    /* engine/ui/pc_box.c */
#include "avatar_int.h"
#include "g2d.h"
#include "mod_panel_draw.h"
#include "platform.h"
#include "settings.h"
#include "battle_handlers.h"
#include "egg_menu.h"
#include "egg_repair.h"
#include "mod_menu.h"
#include "mod_net.h"
#include "mod_popup.h"
#include "mod_title.h"
#include "mod_tracker.h"
#include "mod_v6.h"
#include "mp.h"
#include "save_games.h"
#include "save_slots.h"
#include "settings_ui.h"

static void ui_off_once(const char *name, int *said)
{
    if (!*said) {
        *said = 1;
        printf("ui: %s ainda nao existe no Black 2\n", name);
    }
}

void g2d_pose_free(G2dPose *pose)
{
    static int said;

    ui_off_once("g2d_pose_free", &said);
    (void)pose;
}

u32 FILE_UTIL_IsMailItem(u16 itemId)
{
    static int said;

    ui_off_once("FILE_UTIL_IsMailItem", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKEPARTY_GetCount(const void *party)
{
    static int said;

    ui_off_once("POKEPARTY_GetCount", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * POKEPARTY_GetMember(void *party, u32 pos)
{
    static int said;

    ui_off_once("POKEPARTY_GetMember", &said);
    (void)party;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_zero_egg_read(const u8 *record, BwZeroEgg *out)
{
    static int said;

    ui_off_once("bw_zero_egg_read", &said);
    (void)record;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * POKE_TOOL_CastToBoxParam(void *partyMon)
{
    static int said;

    ui_off_once("POKE_TOOL_CastToBoxParam", &said);
    (void)partyMon;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * BOX_SAVEDATA_GetPokemon(void *boxSave, u32 box, u32 slot)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_GetPokemon", &said);
    (void)boxSave;
    (void)box;
    (void)slot;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKE_TOOL_GetBoxValue(void *boxMon, u32 paramId, PcbArg arg)
{
    static int said;

    ui_off_once("POKE_TOOL_GetBoxValue", &said);
    (void)boxMon;
    (void)paramId;
    (void)arg;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int BOX_SAVEDATA_CountPokemonInBox(void *boxSave, u32 box)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_CountPokemonInBox", &said);
    (void)boxSave;
    (void)box;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u8 BOX_SAVEDATA_GetWallpaper(void *boxSave, u32 box)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_GetWallpaper", &said);
    (void)boxSave;
    (void)box;
    {
        u8 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int BOX_SAVEDATA_CheckFlags(void *boxSave, u32 bits)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_CheckFlags", &said);
    (void)boxSave;
    (void)bits;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * BOX_SAVEDATA_GetHeader(void *boxSave)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_GetHeader", &said);
    (void)boxSave;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 BLOCK20_SAVEDATA_TestBit(const u8 *bits, int n)
{
    static int said;

    ui_off_once("BLOCK20_SAVEDATA_TestBit", &said);
    (void)bits;
    (void)n;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKE_TOOL_GetPartyValue(struct PokemonParam *pp, u32 paramId, u32 arg)
{
    static int said;

    ui_off_once("POKE_TOOL_GetPartyValue", &said);
    (void)pp;
    (void)paramId;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void GFL_HEAP_CreateChildHeap(u32 parent, u32 heapId, u32 size)
{
    static int said;

    ui_off_once("GFL_HEAP_CreateChildHeap", &said);
    (void)parent;
    (void)heapId;
}

void * PROCSYS_AllocProcWork(void *proc, u32 size, u32 heapId)
{
    static int said;

    ui_off_once("PROCSYS_AllocProcWork", &said);
    (void)proc;
    (void)size;
    (void)heapId;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 BOX_SAVEDATA_GetCurrentBox(void *boxSave)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_GetCurrentBox", &said);
    (void)boxSave;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u8 BOX_SAVEDATA_GetUsableBoxCount(void *boxSave)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_GetUsableBoxCount", &said);
    (void)boxSave;
    {
        u8 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u8 BOX_SAVEDATA_UnlockBoxes(void *boxSave)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_UnlockBoxes", &said);
    (void)boxSave;
    {
        u8 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * PROCSYS_Create(int heapId)
{
    static int said;

    ui_off_once("PROCSYS_Create", &said);
    (void)heapId;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void WIPE_SYS_Start(void *divisionMode, u32 mainPattern, u32 subPattern, u16 color, u32 frames, u32 wait, u32 heapId)
{
    static int said;

    ui_off_once("WIPE_SYS_Start", &said);
    (void)divisionMode;
    (void)mainPattern;
    (void)subPattern;
    (void)color;
    (void)frames;
    (void)wait;
    (void)heapId;
}

int WIPE_SYS_EndCheck(void)
{
    static int said;

    ui_off_once("WIPE_SYS_EndCheck", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * BAG_PARAM_Create(const void *gameData, u8 *itemCheck, int mode, int heapId)
{
    static int said;

    ui_off_once("BAG_PARAM_Create", &said);
    (void)gameData;
    (void)itemCheck;
    (void)mode;
    (void)heapId;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void PROCSYS_Push(void *sys, u32 overlayId, const void *data, void *procWork)
{
    static int said;

    ui_off_once("PROCSYS_Push", &said);
    (void)sys;
    (void)overlayId;
    (void)data;
    (void)procWork;
}

void * GFL_HEAP_Alloc(u32 heapId, u32 size, int clear, const char *site, u16 tag)
{
    static int said;

    ui_off_once("GFL_HEAP_Alloc", &said);
    (void)heapId;
    (void)size;
    (void)clear;
    (void)site;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * GAME_DATA_GetSaveControl(void *gd)
{
    static int said;

    ui_off_once("GAME_DATA_GetSaveControl", &said);
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * MISC_GetBlock(void *save)
{
    static int said;

    ui_off_once("MISC_GetBlock", &said);
    (void)save;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * STRBUF_Create(u32 capacity, u16 heapId)
{
    static int said;

    ui_off_once("STRBUF_Create", &said);
    (void)capacity;
    (void)heapId;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void BOX_SAVEDATA_GetBoxName(void *boxSave, u32 box, void *strbuf)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_GetBoxName", &said);
    (void)boxSave;
    (void)box;
    (void)strbuf;
}

void * NAMEIN_SETUP_CreateArgs(unsigned short heapId, int kind, short species, short traits, int maxLen, void *initialName, void *pokedex)
{
    static int said;

    ui_off_once("NAMEIN_SETUP_CreateArgs", &said);
    (void)heapId;
    (void)kind;
    (void)species;
    (void)traits;
    (void)maxLen;
    (void)initialName;
    (void)pokedex;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 PROCSYS_Main(void *procSys)
{
    static int said;

    ui_off_once("PROCSYS_Main", &said);
    (void)procSys;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 GFL_HEAP_Free(void *mem)
{
    static int said;

    ui_off_once("GFL_HEAP_Free", &said);
    (void)mem;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 MYITEM_SAVEDATA_RemoveItem(void *bag, u16 itemId, u16 quantity, u16 heapId)
{
    static int said;

    ui_off_once("MYITEM_SAVEDATA_RemoveItem", &said);
    (void)bag;
    (void)itemId;
    (void)quantity;
    (void)heapId;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void BOX_SAVEDATA_SetBoxName(void *boxSave, u32 box, const void *strbuf)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_SetBoxName", &said);
    (void)boxSave;
    (void)box;
    (void)strbuf;
}

void NAMEIN_SETUP_FreeArgs(void *args)
{
    static int said;

    ui_off_once("NAMEIN_SETUP_FreeArgs", &said);
    (void)args;
}

void STRBUF_Delete(void *str)
{
    static int said;

    ui_off_once("STRBUF_Delete", &said);
    (void)str;
}

int bw_mod_event_box_deposit(void *party, u32 party_pos, u32 box, u32 slot)
{
    static int said;

    ui_off_once("bw_mod_event_box_deposit", &said);
    (void)party;
    (void)party_pos;
    (void)box;
    (void)slot;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_event_box_withdraw(void *box_save, u32 box, u32 slot)
{
    static int said;

    ui_off_once("bw_mod_event_box_withdraw", &said);
    (void)box_save;
    (void)box;
    (void)slot;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int BOX_SAVEDATA_AddPokemonToBox(void *boxSave, u32 box, const void *mon)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_AddPokemonToBox", &said);
    (void)boxSave;
    (void)box;
    (void)mon;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void BOX_SAVEDATA_ClearPokemon(void *boxSave, u32 box, u32 slot)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_ClearPokemon", &said);
    (void)boxSave;
    (void)box;
    (void)slot;
}

u32 POKE_TOOL_ChangeForm(void *pp, u32 form)
{
    static int said;

    ui_off_once("POKE_TOOL_ChangeForm", &said);
    (void)pp;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void * ZUKAN_SAVE_GetFromGameData(void *gd)
{
    static int said;

    ui_off_once("ZUKAN_SAVE_GetFromGameData", &said);
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void ZUKAN_SAVE_RegisterSeen(void *zukan, void *mon)
{
    static int said;

    ui_off_once("ZUKAN_SAVE_RegisterSeen", &said);
    (void)zukan;
    (void)mon;
}

void * POKE_TOOL_GetBoxParam(void *partyMon)
{
    static int said;

    ui_off_once("POKE_TOOL_GetBoxParam", &said);
    (void)partyMon;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKEPARTY_RemoveMember(void *party, s32 pos)
{
    static int said;

    ui_off_once("POKEPARTY_RemoveMember", &said);
    (void)party;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void BOX_SAVEDATA_SwapPokemon(void *boxSave, u32 box1, u32 slot1, u32 box2, u32 slot2)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_SwapPokemon", &said);
    (void)boxSave;
    (void)box1;
    (void)slot1;
    (void)box2;
    (void)slot2;
}

void * POKE_TOOL_CreateFromBoxParam(void *boxMon, u16 heapId)
{
    static int said;

    ui_off_once("POKE_TOOL_CreateFromBoxParam", &said);
    (void)boxMon;
    (void)heapId;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKEPARTY_Add(void *party, const void *member)
{
    static int said;

    ui_off_once("POKEPARTY_Add", &said);
    (void)party;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int BOX_SAVEDATA_SetPokemon(void *boxSave, u32 box, u32 slot, const void *mon)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_SetPokemon", &said);
    (void)boxSave;
    (void)box;
    (void)slot;
    (void)mon;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKEPARTY_SwapMembers(void *party, u32 pos1, u32 pos2, u32 heap)
{
    static int said;

    ui_off_once("POKEPARTY_SwapMembers", &said);
    (void)party;
    (void)pos1;
    (void)pos2;
    (void)heap;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void POKE_TOOL_SetBoxValue(void *boxMon, u32 paramId, PcbArg value)
{
    static int said;

    ui_off_once("POKE_TOOL_SetBoxValue", &said);
    (void)boxMon;
    (void)paramId;
    (void)value;
}

int bw_mod_event_box_release(void *box_save, void *party, u32 box, u32 slot)
{
    static int said;

    ui_off_once("bw_mod_event_box_release", &said);
    (void)box_save;
    (void)party;
    (void)box;
    (void)slot;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_egg_repair_fits(const void *record, u16 *species, int cap)
{
    static int said;

    ui_off_once("bw_egg_repair_fits", &said);
    (void)record;
    (void)species;
    (void)cap;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_egg_repair_as(void *record, int party, u16 species)
{
    static int said;

    ui_off_once("bw_egg_repair_as", &said);
    (void)record;
    (void)party;
    (void)species;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 MYITEM_SAVEDATA_AddItem(void *bag, u16 itemId, u16 quantity, u16 heapId)
{
    static int said;

    ui_off_once("MYITEM_SAVEDATA_AddItem", &said);
    (void)bag;
    (void)itemId;
    (void)quantity;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void BOX_SAVEDATA_SetWallpaper(void *boxSave, u32 box, u8 wallpaper)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_SetWallpaper", &said);
    (void)boxSave;
    (void)box;
    (void)wallpaper;
}

void * GAME_DATA_GetPerapVoiceSave(void *gameData)
{
    static int said;

    ui_off_once("GAME_DATA_GetPerapVoiceSave", &said);
    (void)gameData;
    {
        void * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void PERAPVOICE_ClearIfNoChatot(void *voice, void *party)
{
    static int said;

    ui_off_once("PERAPVOICE_ClearIfNoChatot", &said);
    (void)voice;
    (void)party;
}

void BOX_SAVEDATA_SetCurrentBox(void *boxSave, u32 box)
{
    static int said;

    ui_off_once("BOX_SAVEDATA_SetCurrentBox", &said);
    (void)boxSave;
    (void)box;
}

void PROCSYS_Delete(void *sys)
{
    static int said;

    ui_off_once("PROCSYS_Delete", &said);
    (void)sys;
}

void PROCSYS_FreeProcWork(void *proc)
{
    static int said;

    ui_off_once("PROCSYS_FreeProcWork", &said);
    (void)proc;
}

void GFL_HEAP_DeleteChecked(u32 heapId)
{
    static int said;

    ui_off_once("GFL_HEAP_DeleteChecked", &said);
    (void)heapId;
}

u32 POKE_TOOL_GetPlateTypeForwarder(u32 item)
{
    static int said;

    ui_off_once("POKE_TOOL_GetPlateTypeForwarder", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int POKE_TOOL_ChangeBoxForm(void *boxMon, int form)
{
    static int said;

    ui_off_once("POKE_TOOL_ChangeBoxForm", &said);
    (void)boxMon;
    (void)form;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKE_TOOL_GetBoxParamIndex(u32 item)
{
    static int said;

    ui_off_once("POKE_TOOL_GetBoxParamIndex", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 POKE_TOOL_DecodePartyParam(void *partyMon)
{
    static int said;

    ui_off_once("POKE_TOOL_DecodePartyParam", &said);
    (void)partyMon;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void POKE_TOOL_RecalcParam(void *partyMon)
{
    static int said;

    ui_off_once("POKE_TOOL_RecalcParam", &said);
    (void)partyMon;
}

u32 POKE_TOOL_EncodePartyParam(void *partyMon, u32 didDecode)
{
    static int said;

    ui_off_once("POKE_TOOL_EncodePartyParam", &said);
    (void)partyMon;
    (void)didDecode;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void POKEPARTY_SetMember(void *party, u32 pos, const void *member)
{
    static int said;

    ui_off_once("POKEPARTY_SetMember", &said);
    (void)party;
    (void)pos;
    (void)member;
}

int bw_mod_popup(const char *title, const char *text, u32 icon)
{
    static int said;

    ui_off_once("bw_mod_popup", &said);
    (void)title;
    (void)text;
    (void)icon;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_popup_peek(const char **title, const char **text, u32 *icon, u32 *serial)
{
    static int said;

    ui_off_once("bw_mod_popup_peek", &said);
    (void)title;
    (void)text;
    (void)icon;
    (void)serial;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_popup_done(void)
{
    static int said;

    ui_off_once("bw_mod_popup_done", &said);
}

int bw_mod_title_in_settings(void)
{
    static int said;

    ui_off_once("bw_mod_title_in_settings", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

BwMpState bw_mp_state(void)
{
    static int said;

    ui_off_once("bw_mp_state", &said);
    {
        BwMpState r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mp_game(void)
{
    static int said;

    ui_off_once("bw_mp_game", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_is_host(void)
{
    static int said;

    ui_off_once("bw_mp_is_host", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mp_player_count(void)
{
    static int said;

    ui_off_once("bw_mp_player_count", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mp_version(void)
{
    static int said;

    ui_off_once("bw_mp_version", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mp_start_blocker(void)
{
    static int said;

    ui_off_once("bw_mp_start_blocker", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_player_at(u32 index, BwMpPlayer *out)
{
    static int said;

    ui_off_once("bw_mp_player_at", &said);
    (void)index;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_game_list(char names[][BW_MP_GAME_NAME_MAX], int max)
{
    static int said;

    ui_off_once("bw_mp_game_list", &said);
    (void)max;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_start_blocker_kind(void)
{
    static int said;

    ui_off_once("bw_mp_start_blocker_kind", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mp_code(void)
{
    static int said;

    ui_off_once("bw_mp_code", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_game_count(void)
{
    static int said;

    ui_off_once("bw_mp_game_count", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_tracker_text(void)
{
    static int said;

    ui_off_once("bw_mod_tracker_text", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_tracker_set(const char *text, u32 size)
{
    static int said;

    ui_off_once("bw_mod_tracker_set", &said);
    (void)text;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_tracker_stamp(void)
{
    static int said;

    ui_off_once("bw_mod_tracker_stamp", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const BwTownmapMarker * bw_mod_townmap_marker_at(u32 n)
{
    static int said;

    ui_off_once("bw_mod_townmap_marker_at", &said);
    (void)n;
    {
        const BwTownmapMarker * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_menu_count(void)
{
    static int said;

    ui_off_once("bw_mod_menu_count", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_present_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_present_at", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_needs_game_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_needs_game_at", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_enabled_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_enabled_at", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_menu_open(void)
{
    static int said;

    ui_off_once("bw_mod_menu_open", &said);
}

const char * bw_mod_menu_root_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_root_at", &said);
    (void)index;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_name_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_name_at", &said);
    (void)index;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_set_enabled(u32 index, int on)
{
    static int said;

    ui_off_once("bw_mod_menu_set_enabled", &said);
    (void)index;
    (void)on;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_apply(void)
{
    static int said;

    ui_off_once("bw_mod_menu_apply", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_egg_menu_now(u16 *species)
{
    static int said;

    ui_off_once("bw_egg_menu_now", &said);
    (void)species;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_platform_set_display(EidosPlatform *p, int mode, int win_w, int win_h)
{
    static int said;

    ui_off_once("eidos_platform_set_display", &said);
    (void)p;
    (void)mode;
    (void)win_w;
    (void)win_h;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_platform_set_pixel_scale(EidosPlatform *p, int scale)
{
    static int said;

    ui_off_once("eidos_platform_set_pixel_scale", &said);
    (void)p;
    (void)scale;
}

int eidos_platform_set_layout(EidosPlatform *p, int layout, int swap, int gap)
{
    static int said;

    ui_off_once("eidos_platform_set_layout", &said);
    (void)p;
    (void)layout;
    (void)swap;
    (void)gap;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_platform_set_volume(EidosPlatform *p, int percent)
{
    static int said;

    ui_off_once("eidos_platform_set_volume", &said);
    (void)p;
    (void)percent;
}

void eidos_platform_set_outlines(EidosPlatform *p, int mode)
{
    static int said;

    ui_off_once("eidos_platform_set_outlines", &said);
    (void)p;
    (void)mode;
}

void eidos_mod_panel_set_visible(int visible)
{
    static int said;

    ui_off_once("eidos_mod_panel_set_visible", &said);
    (void)visible;
}

const char * bw_mod_savedata_namespace(void)
{
    static int said;

    ui_off_once("bw_mod_savedata_namespace", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_savedata_set_namespace(const char *ns)
{
    static int said;

    ui_off_once("bw_mod_savedata_set_namespace", &said);
    (void)ns;
}

void bw_mod_net_on_session(BwSessionHandler fn)
{
    static int said;

    ui_off_once("bw_mod_net_on_session", &said);
    (void)fn;
}

int bw_mod_net_peer_name(u32 peer, char *out, u32 out_size)
{
    static int said;

    ui_off_once("bw_mod_net_peer_name", &said);
    (void)peer;
    (void)out;
    (void)out_size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_net_self_peer(void)
{
    static int said;

    ui_off_once("bw_mod_net_self_peer", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_net_set_relay(const char *host, u16 port)
{
    static int said;

    ui_off_once("bw_mod_net_set_relay", &said);
    (void)host;
    (void)port;
}

void bw_mod_net_set_name(const char *name)
{
    static int said;

    ui_off_once("bw_mod_net_set_name", &said);
    (void)name;
}

int bw_mod_net_session_host(char *code_out, u32 size)
{
    static int said;

    ui_off_once("bw_mod_net_session_host", &said);
    (void)code_out;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_net_session_join(const char *code)
{
    static int said;

    ui_off_once("bw_mod_net_session_join", &said);
    (void)code;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mp_attach(int host, const char *code)
{
    static int said;

    ui_off_once("bw_mp_attach", &said);
    (void)host;
    (void)code;
}

int bw_mod_net_session_active(void)
{
    static int said;

    ui_off_once("bw_mod_net_session_active", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mp_leave_saving(void)
{
    static int said;

    ui_off_once("bw_mp_leave_saving", &said);
}

void eidos_platform_set_pad_custom(EidosPlatform *p, int on)
{
    static int said;

    ui_off_once("eidos_platform_set_pad_custom", &said);
    (void)p;
    (void)on;
}

int eidos_platform_set_bindings(EidosPlatform *p, const EidosKeyBinding *keys, u32 nkeys, const EidosPadBinding *pads, u32 npads)
{
    static int said;

    ui_off_once("eidos_platform_set_bindings", &said);
    (void)p;
    (void)keys;
    (void)nkeys;
    (void)pads;
    (void)npads;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_platform_face_swap(const EidosPlatform *p)
{
    static int said;

    ui_off_once("eidos_platform_face_swap", &said);
    (void)p;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_platform_capture_begin(EidosPlatform *p)
{
    static int said;

    ui_off_once("eidos_platform_capture_begin", &said);
    (void)p;
}

void eidos_platform_capture_cancel(EidosPlatform *p)
{
    static int said;

    ui_off_once("eidos_platform_capture_cancel", &said);
    (void)p;
}

int eidos_platform_capture_poll(EidosPlatform *p, EidosCaptured *out)
{
    static int said;

    ui_off_once("eidos_platform_capture_poll", &said);
    (void)p;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_platform_test_key(EidosPlatform *p, const char *name)
{
    static int said;

    ui_off_once("eidos_platform_test_key", &said);
    (void)p;
    (void)name;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 eidos_platform_buttons(const EidosPlatform *p)
{
    static int said;

    ui_off_once("eidos_platform_buttons", &said);
    (void)p;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const EidosKeyBinding * eidos_default_keymap(u32 *count)
{
    static int said;

    ui_off_once("eidos_default_keymap", &said);
    (void)count;
    {
        const EidosKeyBinding * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const EidosPadBinding * eidos_default_padmap(u32 *count)
{
    static int said;

    ui_off_once("eidos_default_padmap", &said);
    (void)count;
    {
        const EidosPadBinding * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_platform_display_mode(const EidosPlatform *p)
{
    static int said;

    ui_off_once("eidos_platform_display_mode", &said);
    (void)p;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_replace_file(const char *from, const char *to)
{
    static int said;

    ui_off_once("eidos_replace_file", &said);
    (void)from;
    (void)to;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_platform_touch(const EidosPlatform *p, int *x, int *y)
{
    static int said;

    ui_off_once("eidos_platform_touch", &said);
    (void)p;
    (void)x;
    (void)y;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_platform_viewport(const EidosPlatform *p, EidosViewport *vp)
{
    static int said;

    ui_off_once("eidos_platform_viewport", &said);
    (void)p;
    (void)vp;
}

int eidos_platform_gpu3d(const EidosPlatform *p)
{
    static int said;

    ui_off_once("eidos_platform_gpu3d", &said);
    (void)p;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_resolution_fit_cap(const EidosViewport *vp, int max, int cap)
{
    static int said;

    ui_off_once("eidos_resolution_fit_cap", &said);
    (void)vp;
    (void)max;
    (void)cap;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_kind(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_kind", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_choice_count(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_choice_count", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_value(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_value", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_in_lobby(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_in_lobby", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_rules_locked(void)
{
    static int said;

    ui_off_once("bw_mod_menu_rules_locked", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_min(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_min", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_max(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_max", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_set(u32 index, u32 option, int value)
{
    static int said;

    ui_off_once("bw_mod_menu_option_set", &said);
    (void)index;
    (void)option;
    (void)value;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_unavailable_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_unavailable_at", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_move_up(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_move_up", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_move_down(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_move_down", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_slots_continue(int n)
{
    static int said;

    ui_off_once("bw_slots_continue", &said);
    (void)n;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_title_request_autostart(void)
{
    static int said;

    ui_off_once("bw_mod_title_request_autostart", &said);
}

void bw_mod_menu_rules_push(void)
{
    static int said;

    ui_off_once("bw_mod_menu_rules_push", &said);
}

int bw_mp_started_pending(void)
{
    static int said;

    ui_off_once("bw_mp_started_pending", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_press(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_press", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_clear(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_clear", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_menu_revert(void)
{
    static int said;

    ui_off_once("bw_mod_menu_revert", &said);
}

void bw_mp_rename(const char *name)
{
    static int said;

    ui_off_once("bw_mp_rename", &said);
    (void)name;
}

void bw_mod_net_lookup_stop(void)
{
    static int said;

    ui_off_once("bw_mod_net_lookup_stop", &said);
}

const char * bw_mod_menu_option_text(u32 index, u32 option, char *buf, size_t size)
{
    static int said;

    ui_off_once("bw_mod_menu_option_text", &said);
    (void)index;
    (void)option;
    (void)buf;
    (void)size;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_option_heading(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_heading", &said);
    (void)index;
    (void)option;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_option_help(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_help", &said);
    (void)index;
    (void)option;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_option_label(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_label", &said);
    (void)index;
    (void)option;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_word(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_word", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_game_create(const char *name, char *out, u32 size)
{
    static int said;

    ui_off_once("bw_mp_game_create", &said);
    (void)name;
    (void)out;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_set_text(u32 index, u32 option, const char *text)
{
    static int said;

    ui_off_once("bw_mod_menu_option_set_text", &said);
    (void)index;
    (void)option;
    (void)text;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_title_take_multiplayer(void)
{
    static int said;

    ui_off_once("bw_mod_title_take_multiplayer", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_title_take_join(void)
{
    static int said;

    ui_off_once("bw_mod_title_take_join", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mod_menu_clear_secrets(void)
{
    static int said;

    ui_off_once("bw_mod_menu_clear_secrets", &said);
}

int bw_mod_menu_reload(void)
{
    static int said;

    ui_off_once("bw_mod_menu_reload", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_menu_mode_count(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_count", &said);
    (void)index;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_mode_in(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_in", &said);
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_mode_id(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_id", &said);
    (void)index;
    (void)mode;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_mode_title(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_title", &said);
    (void)index;
    (void)mode;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_mode_line(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_line", &said);
    (void)index;
    (void)mode;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_mode_off(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_off", &said);
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_mode_export(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_export", &said);
    (void)index;
    (void)mode;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_mode_joins(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_joins", &said);
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_games_count(void)
{
    static int said;

    ui_off_once("bw_games_count", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_games_at(int i, BwGame *out)
{
    static int said;

    ui_off_once("bw_games_at", &said);
    (void)i;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_find_mode(const char *id, u32 *index, u32 *mode)
{
    static int said;

    ui_off_once("bw_mod_menu_find_mode", &said);
    (void)id;
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_menu_option_count(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_option_count", &said);
    (void)index;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_tab(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_tab", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_shown(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_shown", &said);
    (void)index;
    (void)option;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_namespace_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_namespace_at", &said);
    (void)index;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_menu_orphan_count(void)
{
    static int said;

    ui_off_once("bw_mod_menu_orphan_count", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_net_last_error(void)
{
    static int said;

    ui_off_once("bw_mod_net_last_error", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mp_stamp(void)
{
    static int said;

    ui_off_once("bw_mp_stamp", &said);
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_net_lookup_poll(void)
{
    static int said;

    ui_off_once("bw_mod_net_lookup_poll", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_net_lookup_kind(void)
{
    static int said;

    ui_off_once("bw_mod_net_lookup_kind", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_net_lookup_json(void)
{
    static int said;

    ui_off_once("bw_mod_net_lookup_json", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_find_joining(u32 *index, u32 *mode)
{
    static int said;

    ui_off_once("bw_mod_menu_find_joining", &said);
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_option_yaml(u32 index, u32 option)
{
    static int said;

    ui_off_once("bw_mod_menu_option_yaml", &said);
    (void)index;
    (void)option;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_option_in_mode(u32 index, u32 option, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_option_in_mode", &said);
    (void)index;
    (void)option;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_option_choice(u32 index, u32 option, int choice)
{
    static int said;

    ui_off_once("bw_mod_menu_option_choice", &said);
    (void)index;
    (void)option;
    (void)choice;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

char bw_mp_local_game(void)
{
    static int said;

    ui_off_once("bw_mp_local_game", &said);
    {
        char r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_game_restore(const char *name, char *why, u32 size)
{
    static int said;

    ui_off_once("bw_mp_game_restore", &said);
    (void)name;
    (void)why;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_game_select(const char *name)
{
    static int said;

    ui_off_once("bw_mp_game_select", &said);
    (void)name;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_net_lookup_start(const char *code)
{
    static int said;

    ui_off_once("bw_mod_net_lookup_start", &said);
    (void)code;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mp_start(void)
{
    static int said;

    ui_off_once("bw_mp_start", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_find_room(u32 *index, u32 *mode)
{
    static int said;

    ui_off_once("bw_mod_menu_find_room", &said);
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_mode_begin_join(u32 index, u32 mode, const char *code)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_begin_join", &said);
    (void)index;
    (void)mode;
    (void)code;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_slots_new_game(void)
{
    static int said;

    ui_off_once("bw_slots_new_game", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_v6_player_name(char *out, u32 size)
{
    static int said;

    ui_off_once("bw_mod_v6_player_name", &said);
    (void)out;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_mode_write_yaml(u32 index, u32 mode, const char *name, char version, char *path, u32 size)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_write_yaml", &said);
    (void)index;
    (void)mode;
    (void)name;
    (void)version;
    (void)path;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_mode_begin(u32 index, u32 mode)
{
    static int said;

    ui_off_once("bw_mod_menu_mode_begin", &said);
    (void)index;
    (void)mode;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_running_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_running_at", &said);
    (void)index;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

u32 bw_mod_menu_tab_count(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_tab_count", &said);
    (void)index;
    {
        u32 r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_tab_title(u32 index, u32 tab)
{
    static int said;

    ui_off_once("bw_mod_menu_tab_title", &said);
    (void)index;
    (void)tab;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_needs_eidos_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_needs_eidos_at", &said);
    (void)index;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_menu_installed_folder(char *out, size_t size)
{
    static int said;

    ui_off_once("bw_mod_menu_installed_folder", &said);
    (void)out;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_menu_orphan_at(u32 index)
{
    static int said;

    ui_off_once("bw_mod_menu_orphan_at", &said);
    (void)index;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mp_end_reason(void)
{
    static int said;

    ui_off_once("bw_mp_end_reason", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * bw_mod_net_last_error_text(void)
{
    static int said;

    ui_off_once("bw_mod_net_last_error_text", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void bw_mp_look_changed(void)
{
    static int said;

    ui_off_once("bw_mp_look_changed", &said);
}

int avatar_field_tag_look(u16 entry0, AvatarLook *out)
{
    static int said;

    ui_off_once("avatar_field_tag_look", &said);
    (void)entry0;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int g2d_compose_pose_frames(const G2dNcgr *ncgr, const G2dNcer *ncer, const G2dNanr *nanr, const G2dMcGroup *group, const G2dNodeFrame *frames, u32 n_pal_colors, G2dPose *out)
{
    static int said;

    ui_off_once("g2d_compose_pose_frames", &said);
    (void)ncgr;
    (void)ncer;
    (void)nanr;
    (void)group;
    (void)frames;
    (void)n_pal_colors;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_vfs_member_get(const char *archive, u32 index, void *out, u32 size)
{
    static int said;

    ui_off_once("bw_mod_vfs_member_get", &said);
    (void)archive;
    (void)index;
    (void)out;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_vfs_member_set_for(const char *root, const char *archive, u32 index, const void *data, u32 size)
{
    static int said;

    ui_off_once("bw_mod_vfs_member_set_for", &said);
    (void)root;
    (void)archive;
    (void)index;
    (void)data;
    (void)size;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_text_get(u32 archive, u32 file, u32 entry, u32 block, u16 *out, u32 max_units)
{
    static int said;

    ui_off_once("bw_mod_text_get", &said);
    (void)archive;
    (void)file;
    (void)entry;
    (void)block;
    (void)out;
    (void)max_units;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_mod_text_set_for(const char *root, u32 archive, u32 file, u32 entry, u32 block, const u16 *units, u32 count)
{
    static int said;

    ui_off_once("bw_mod_text_set_for", &said);
    (void)root;
    (void)archive;
    (void)file;
    (void)entry;
    (void)block;
    (void)units;
    (void)count;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int bw_bh_base(int type, int id)
{
    static int said;

    ui_off_once("bw_bh_base", &said);
    (void)type;
    (void)id;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

/* the install's home folder (install/setup.c): the phone's folder comes
 * from EIDOS_USER_DIR, so the runner has none of its own */
int bw_setup_home(char *out, size_t n)
{
    (void)out;
    (void)n;
    return -1;
}

/* the settings screen (engine/platform/settings_ui): not in the runner */
int eidos_sui_mp_up(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_up", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_view(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_view", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_act(int action, int arg)
{
    static int said;

    ui_off_once("eidos_sui_mp_act", &said);
    (void)action;
    (void)arg;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * eidos_sui_mp_restore_said(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_restore_said", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_mode_info(int k, const char **id, const char **title, const char **line)
{
    static int said;

    ui_off_once("eidos_sui_mp_mode_info", &said);
    (void)k;
    (void)id;
    (void)title;
    (void)line;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * eidos_sui_mp_mode_owner(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_mode_owner", &said);
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_row(int i, char *label, int nl, char *value, int nv)
{
    static int said;

    ui_off_once("eidos_sui_mp_row", &said);
    (void)i;
    (void)label;
    (void)nl;
    (void)value;
    (void)nv;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_row_extra(int i, const char **heading, const char **help, int *ok)
{
    static int said;

    ui_off_once("eidos_sui_mp_row_extra", &said);
    (void)i;
    (void)heading;
    (void)help;
    (void)ok;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_rows(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_rows", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_status(char *out, int n)
{
    static int said;

    ui_off_once("eidos_sui_mp_status", &said);
    (void)out;
    (void)n;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_sui_mp_row_act(int i, int zone)
{
    static int said;

    ui_off_once("eidos_sui_mp_row_act", &said);
    (void)i;
    (void)zone;
}

int eidos_sui_mp_modes(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_modes", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_games(void)
{
    static int said;

    ui_off_once("eidos_sui_mp_games", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_mp_game(int i, EidosSuiGame *out)
{
    static int said;

    ui_off_once("eidos_sui_mp_game", &said);
    (void)i;
    (void)out;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_tab_count(void)
{
    static int said;

    ui_off_once("eidos_sui_tab_count", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_tab(void)
{
    static int said;

    ui_off_once("eidos_sui_tab", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_level(void)
{
    static int said;

    ui_off_once("eidos_sui_level", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_row_count(void)
{
    static int said;

    ui_off_once("eidos_sui_row_count", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_cursor_row(void)
{
    static int said;

    ui_off_once("eidos_sui_cursor_row", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_sui_row_text(int row, char *label, int nl, char *value, int nv)
{
    static int said;

    ui_off_once("eidos_sui_row_text", &said);
    (void)row;
    (void)label;
    (void)nl;
    (void)value;
    (void)nv;
}

const char * eidos_sui_tab_name(int i)
{
    static int said;

    ui_off_once("eidos_sui_tab_name", &said);
    (void)i;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

const char * eidos_sui_tab_owner(int i)
{
    static int said;

    ui_off_once("eidos_sui_tab_owner", &said);
    (void)i;
    {
        const char * r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_sui_request_tab(int tab)
{
    static int said;

    ui_off_once("eidos_sui_request_tab", &said);
    (void)tab;
}

int eidos_sui_scroll(int *first, int *shown, int *total)
{
    static int said;

    ui_off_once("eidos_sui_scroll", &said);
    (void)first;
    (void)shown;
    (void)total;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_has_back(void)
{
    static int said;

    ui_off_once("eidos_sui_has_back", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_row_heading(int row)
{
    static int said;

    ui_off_once("eidos_sui_row_heading", &said);
    (void)row;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_capturing(void)
{
    static int said;

    ui_off_once("eidos_sui_capturing", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_hover(int row)
{
    static int said;

    ui_off_once("eidos_sui_hover", &said);
    (void)row;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_row_choices(int row, int *active, char names[3][20])
{
    static int said;

    ui_off_once("eidos_sui_row_choices", &said);
    (void)row;
    (void)active;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_row_pad(int row, char *key, int nk)
{
    static int said;

    ui_off_once("eidos_sui_row_pad", &said);
    (void)row;
    (void)key;
    (void)nk;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_row_adjustable(int row)
{
    static int said;

    ui_off_once("eidos_sui_row_adjustable", &said);
    (void)row;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

int eidos_sui_help_count(void)
{
    static int said;

    ui_off_once("eidos_sui_help_count", &said);
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

void eidos_sui_help_line(int i, char *out, int n)
{
    static int said;

    ui_off_once("eidos_sui_help_line", &said);
    (void)i;
    (void)out;
    (void)n;
}

void eidos_sui_request_touch(int row, int zone)
{
    static int said;

    ui_off_once("eidos_sui_request_touch", &said);
    (void)row;
    (void)zone;
}

int eidos_sui_wheel(int steps)
{
    static int said;

    ui_off_once("eidos_sui_wheel", &said);
    (void)steps;
    {
        int r_;

        memset(&r_, 0, sizeof r_);
        return r_;
    }
}

/* the processor's time: wasi-libc keeps clock() behind its process-clock
 * emulation, which the module does not link */
clock_t clock(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (clock_t)((long long)ts.tv_sec * CLOCKS_PER_SEC + ts.tv_nsec / (1000000000 / CLOCKS_PER_SEC));
}
