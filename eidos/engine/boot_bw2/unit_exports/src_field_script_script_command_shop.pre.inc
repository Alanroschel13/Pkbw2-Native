/*
 * Before Black 2's Poke Mart (overlay 36, src/field/script/
 * script_command_shop.c): the port keeps where the shop's work is when the
 * script command makes it, for the eidos interface
 * (src_field_script_script_command_shop.inc, engine/ui/recipe_shop.c).
 */
#include "gfl/heap/heap.h"

#define GFL_HeapAllocate eidos_shop_heap_allocate
#define GFL_HeapFree eidos_shop_heap_free

void *eidos_shop_heap_allocate(HeapID heapId, u32 size, BOOL clear, const char *file, u16 line);
void eidos_shop_heap_free(void *ptr);
