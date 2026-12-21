/*
 * sdk/bw2/lang_off.c -- Black 2's boot without the language relayout.
 *
 * Black's sdk/langmap.c lays a French, Italian, German or Spanish cartridge
 * out as English Black's, from a map generated against aletheia's English
 * image (langmap_table.h).  Black 2 has no such map yet: the port reads the
 * cartridge as it is (pokebw2's b2_us, English), and every query answers as
 * langmap.c does with no map.
 */

#ifndef EIDOS_FAMILY_BW2
#error "sdk/bw2/ is Black 2's: compile it with EIDOS_FAMILY_BW2"
#endif

#include "../langmap.h"

#include <stddef.h>

void bw_lang_init(void)
{
}

int bw_lang_language(void)
{
    return 2;               /* English (src/game/version.h) */
}

int bw_lang_active(void)
{
    return 0;
}

u8 *bw_lang_relayout_arm9(const u8 *image, u32 image_size, u32 *size)
{
    (void)image;
    (void)image_size;
    (void)size;
    return NULL;
}

u8 *bw_lang_relayout_overlay(u32 id, u32 eng_base, u32 eng_size, const u8 *file,
                             u32 file_size, u32 *size)
{
    (void)id;
    (void)eng_base;
    (void)eng_size;
    (void)file;
    (void)file_size;
    (void)size;
    return NULL;
}

int bw_lang_same_address(u32 english, u32 word)
{
    return english == word;
}

void bw_lang_overlay_loaded(u32 id)
{
    (void)id;
}

int bw_lang_to_english(u32 word, int region, u32 *out)
{
    (void)word;
    (void)region;
    (void)out;
    return 0;
}

void *bw_lang_target_ptr(u32 word, int region)
{
    (void)word;
    (void)region;
    return NULL;
}
