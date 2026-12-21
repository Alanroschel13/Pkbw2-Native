/*
 * sdk/bw2/mod_off.c -- Black 2's boot with the mod layer off.
 *
 * The boot's generated slots (bootlink.py, boot_link.c) dispatch every
 * declared ARM9 address through the mod layer: a lookup for a mod's
 * replacement and an event around the game's own function.  Black's layer
 * (sdk/mod_*.c) runs on Black's save, field and overlay structures, so
 * Black 2's boot links this instead: no slot has a replacement and no event
 * has a handler, and every slot calls the game's function as it is.  The
 * loader's package entry points refuse, so a mod folder is reported and not
 * loaded.
 */

#ifndef EIDOS_FAMILY_BW2
#error "sdk/bw2/ is Black 2's: compile it with EIDOS_FAMILY_BW2"
#endif

#include "../mod_slot.h"
#include "../mod_event.h"
#include "../mod_bw.h"
#include "../mod_v6.h"

#include <stdio.h>

void bw_mod_declare_table(const BwModDeclared *rows, unsigned int count)
{
    (void)rows;
    (void)count;
}

void bw_mod_publish_protos(const BwModSlotProto *rows, unsigned int count)
{
    (void)rows;
    (void)count;
}

void *bw_mod_slot_lookup(unsigned int region, unsigned int addr)
{
    (void)region;
    (void)addr;
    return NULL;            /* no replacement: the slot calls the game's own */
}

void bw_mod_slot_publish(unsigned int region, unsigned int addr, void *original)
{
    (void)region;
    (void)addr;
    (void)original;
}

void bw_ovl_mod_publish(unsigned int id)
{
    (void)id;
}

void bw_mod_v6_overlay_loaded(u32 id)
{
    (void)id;
}

int bw_mod_event_enter(unsigned int region, unsigned int addr,
                       BwEventCall *call, BwEventPayload *payload)
{
    (void)region;
    (void)addr;
    (void)call;
    (void)payload;
    return 0;               /* no handler skips the game's function */
}

void bw_mod_event_leave(unsigned int region, unsigned int addr,
                        BwEventCall *call, BwEventPayload *payload)
{
    (void)region;
    (void)addr;
    (void)call;
    (void)payload;
}

void bw_mod_event_push(unsigned int region, unsigned int addr)
{
    (void)region;
    (void)addr;
}

void bw_mod_event_pop(void)
{
}

int bw_mod_bw_cache_path(const char *bw_path, char *out, size_t size)
{
    (void)bw_path;
    if (out != NULL && size > 0) {
        out[0] = '\0';
    }
    return -1;
}

int bw_mod_bw_unpack(const char *bw_path, const char *cache_dir, char *err, size_t err_size)
{
    (void)bw_path;
    (void)cache_dir;
    if (err != NULL && err_size > 0) {
        snprintf(err, err_size, "mods are not supported on Black 2 yet");
    }
    return -1;
}

/* The overlays' type table publisher (sdk/mod_manifest.h): no manifest to
 * normalise without the mod layer. */
#include "../mod_manifest.h"
void bw_mod_manifest_publish_types(const BwModType *rows, unsigned int count)
{
    (void)rows;
    (void)count;
}
