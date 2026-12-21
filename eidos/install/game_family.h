/*
 * game_family.h - which pair of games this build plays.
 *
 * eidos was written for Pokemon Black and White (aletheia). This port also
 * builds for Black 2 and White 2 (pokebw2) when EIDOS_FAMILY_BW2 is
 * defined. A build plays one pair: the BwGame slots keep their names, and
 * BW_GAME_BLACK is the pair's first version, BW_GAME_WHITE its second.
 *
 * The installer reads this file so far (install/ndsrom.c, install/setup.c).
 * The game side (sdk/langmap.c, sdk/mod_v6.c, sdk/save_move.c), the profile
 * folders and the title menu still assume Black and White.
 */
#ifndef EIDOS_GAME_FAMILY_H
#define EIDOS_GAME_FAMILY_H

#if defined(EIDOS_FAMILY_BW2)

/* Game codes IRE? (Black 2) and IRD? (White 2), the last letter the region. */
#define BW_FAMILY_CODE_FIRST   "IRE"
#define BW_FAMILY_CODE_SECOND  "IRD"
/* The full codes of the cartridges whose layout the port is built from. */
#define BW_FAMILY_HOME_FIRST   "IREO"
#define BW_FAMILY_HOME_SECOND  "IRDO"
#define BW_FAMILY_NAME_FIRST   "Pokemon Black 2"
#define BW_FAMILY_NAME_SECOND  "Pokemon White 2"
#define BW_FAMILY_NAME_EITHER  "Pokemon Black 2 or White 2"
#define BW_FAMILY_CODES_TEXT   "IRE and IRD"
/* Regions whose code the port is built from: pokebw2 builds the
 * USA/Europe cartridges only (its README). */
#define BW_FAMILY_REGIONS      "O"
#define BW_FAMILY_REGIONS_TEXT "the USA/Europe release"
/* The dump the decompilation is built against (pokebw2 README). */
#define BW_FAMILY_FIRST_SHA1   "e51e6dfb8678a3d19dcd2a10691b96a569ca0abb"

#else

#define BW_FAMILY_CODE_FIRST   "IRB"
#define BW_FAMILY_CODE_SECOND  "IRA"
#define BW_FAMILY_HOME_FIRST   "IRBO"
#define BW_FAMILY_HOME_SECOND  "IRAO"
#define BW_FAMILY_NAME_FIRST   "Pokemon Black"
#define BW_FAMILY_NAME_SECOND  "Pokemon White"
#define BW_FAMILY_NAME_EITHER  "Pokemon Black or White"
#define BW_FAMILY_CODES_TEXT   "IRB and IRA"
#define BW_FAMILY_REGIONS      "OFDIS"
#define BW_FAMILY_REGIONS_TEXT "the English, French, German, Italian and Spanish releases"
#define BW_FAMILY_FIRST_SHA1   "26ad0b9967aa279c4a266ee69f52b9b2332399a5"

#endif

#endif /* EIDOS_GAME_FAMILY_H */
