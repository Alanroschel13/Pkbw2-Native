/*
 * sdk/bw2/overlay_ids.h -- Black 2's overlay ids as numbers on the host.
 *
 * pokebw2 spells an overlay id OVERLAY_ID(n), the address of the linker
 * symbol OVERLAY_<n>_ID that its linker script places at n
 * (gfl/task/task_gf_overlay.h), so that ids are relocations in the ROM's
 * code.  A host link cannot put a symbol at a small address; the id is the
 * number itself.  cmake/bw2.cmake includes this after a unit's link header
 * and before the unit, in the boot's wrappers and the overlays'.
 */
#ifndef EIDOS_BW2_OVERLAY_IDS_H
#define EIDOS_BW2_OVERLAY_IDS_H

#include "gfl/task/task_gf_overlay.h"

#undef OVERLAY_ID
#define OVERLAY_ID(n) ((u32)(n))

#endif
