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
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "types.h"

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

void GF_STANDARD_GetCachedTime(u32 *time)
{
    RTC_GetCachedTime(time);
}
