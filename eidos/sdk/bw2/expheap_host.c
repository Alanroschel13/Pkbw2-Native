/*
 * sdk/bw2/expheap_host.c -- the size and resize of Black 2's expanded heap
 * on host blocks.
 *
 * tools/bw2_boot.py's HEAP_FLOOR takes the expanded heap's allocations from
 * bw_block_alloc and returns them through bw_block_free, so a block carries
 * no NNS MBlock header: pokebw2's NNS_FndGetSizeForMBlockExpHeap and
 * NNS_FndResizeForMBlockExpHeap would read blockSize out of the malloc guard
 * and put a free MBlock inside the payload, on the arena's free list.
 * GFL_HeapResizeCore calls both (GFL_HeapResize, g3d_system.c).  These two
 * read the size bw_block_alloc keeps instead: a shrink stays in place, a
 * grow fails with 0, as the DS heap answers when the next block is in use.
 */

#ifndef EIDOS_FAMILY_BW2
#error "sdk/bw2/ is Black 2's: compile it with EIDOS_FAMILY_BW2"
#endif

#include "../port.h"

u32 NNS_FndGetSizeForMBlockExpHeap(const void *memBlock)
{
    return bw_block_size(memBlock);
}

u32 NNS_FndResizeForMBlockExpHeap(void *heap, void *memBlock, u32 size)
{
    u32 old = bw_block_size(memBlock);

    (void)heap;
    size = (size + 3u) & ~3u;
    if (size > old) {
        return 0;
    }
    bw_block_set_size(memBlock, size);
    return size;
}

/*
 * The group a block was allocated under (the heap's group id at the time,
 * NNS_FndSetGroupIDForExpHeap).  A host block keeps none, so every block is
 * group 0.  The one reader, the DWC wrapper's free
 * (device_dwc_wrapper_common.c), picks which heap to hand the block back
 * to by it: a sub-heap block (group 0xEA) goes back to the main heap,
 * which on host blocks frees it the same way (bw_block_free), but the
 * wrapper's subCount is not decremented.  Only the wireless side
 * allocates from that sub-heap, and Black 2 builds it off
 * (sdk/bw2/link_off.c); storing the group in the block guard is the fix
 * once wireless comes back.
 */
u16 NNS_FndGetGroupIDForMBlockExpHeap(const void *memBlock)
{
    (void)memBlock;
    return 0;
}
