/*
 * sdk/bw2/link_off.c -- Black 2's boot without the link layer.
 *
 * stubs/game_dsi_bw2.c answers isWirelessEnabled from bw_link_wireless_on
 * (sdk/link.h).  Black's sdk/link.c brings the multiplayer layer with it
 * (sdk/mp.c), and that layer the save slots, the avatars and the mods, all
 * on Black's field and save structures.  Black 2 has none of them yet: its
 * boot runs with the wireless off, as a DS with the switch off does.
 */

#ifndef EIDOS_FAMILY_BW2
#error "sdk/bw2/ is Black 2's: compile it with EIDOS_FAMILY_BW2"
#endif

#include "../link.h"

int bw_link_wireless_on(void)
{
    return 0;
}
