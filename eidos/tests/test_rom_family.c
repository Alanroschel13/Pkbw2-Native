/*
 * test_rom_family.c - the ROM check of each game family (game_family.h).
 *
 * Writes synthetic cartridge headers (no game data) and checks which game
 * bw_rom_identify sees and what bw_rom_verdict says. Built twice, as the
 * Black/White build and with -DEIDOS_FAMILY_BW2:
 *
 *   cc -std=c99 -Iinstall -Isdk tests/test_rom_family.c install/ndsrom.c \
 *      install/sha1.c install/fsutil.c install/blz.c -o test_rom_family
 *
 * Usage: test_rom_family <scratch folder>
 */

#include <stdio.h>
#include <string.h>

#include "install.h"

static int failures;
static char last_msg[512];   /* what bw_rom_verdict said last */

#define CHECK(cond, what)                                                   \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, what);  \
            failures++;                                                     \
        }                                                                   \
    } while (0)

/* The header checksum at 0x15E, as the console's boot code computes it. */
static unsigned short header_crc(const unsigned char *h)
{
    unsigned crc = 0xFFFFu;
    unsigned i, b;

    for (i = 0; i < 0x15Eu; i++) {
        crc ^= h[i];
        for (b = 0; b < 8; b++) {
            crc = (crc & 1u) ? (crc >> 1) ^ 0xA001u : crc >> 1;
        }
    }
    return (unsigned short)crc;
}

/* A 0x2000-byte image whose header declares a 128 KiB chip (capacity code
 * 0), so it is trimmed, and whose padded hash matches no known dump. */
static int write_rom(const char *path, const char *title, const char *code, int good_crc)
{
    static unsigned char img[0x2000];
    unsigned short crc;
    FILE *fp;

    memset(img, 0, sizeof(img));
    memcpy(img, title, strlen(title));
    memcpy(img + 0x0C, code, 4);
    memcpy(img + 0x10, "01", 2);
    img[0x14] = 0;
    crc = header_crc(img);
    if (!good_crc) {
        crc ^= 0x5555u;
    }
    img[0x15E] = (unsigned char)(crc & 0xFF);
    img[0x15F] = (unsigned char)(crc >> 8);
    fp = fopen(path, "wb");
    if (fp == NULL) {
        return -1;
    }
    if (fwrite(img, 1, sizeof(img), fp) != sizeof(img)) {
        fclose(fp);
        return -1;
    }
    return fclose(fp);
}

static BwRomVerdict verdict_of(const char *dir, const char *title, const char *code,
                               int good_crc, BwGame *game)
{
    char path[1024], err[512];
    BwRomInfo info;

    snprintf(path, sizeof(path), "%s/rom_%s.nds", dir, code);
    if (write_rom(path, title, code, good_crc) != 0) {
        fprintf(stderr, "cannot write %s\n", path);
        failures++;
        return BW_VERDICT_NOT_DS;
    }
    if (bw_rom_identify(path, &info, NULL, NULL, err, sizeof(err)) != 0) {
        fprintf(stderr, "identify %s: %s\n", code, err);
        failures++;
        return BW_VERDICT_NOT_DS;
    }
    *game = info.game;
    remove(path);
    return bw_rom_verdict(&info, last_msg, sizeof(last_msg));
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    BwGame game;

#if defined(EIDOS_FAMILY_BW2)
    CHECK(bw_rom_known_sha1("e51e6dfb8678a3d19dcd2a10691b96a569ca0abb"), "Black 2 dump known");
    CHECK(bw_rom_known_sha1("b5d7490be7b415b8f1e672a53e978a9cc667e56a"), "White 2 dump known");
    CHECK(!bw_rom_known_sha1("26ad0b9967aa279c4a266ee69f52b9b2332399a5"), "Black dump not known");
    CHECK(strcmp(bw_rom_known_code(0), "IREO") == 0, "first code is Black 2's");
    CHECK(strcmp(bw_rom_known_code(1), "IRDO") == 0, "second code is White 2's");
    CHECK(bw_rom_known_code(2) == NULL, "two known dumps");

    CHECK(verdict_of(dir, "POKEMON B2", "IREO", 1, &game) == BW_VERDICT_DAMAGED, "trimmed Black 2");
    CHECK(game == BW_GAME_BLACK, "IREO is the first version");
    CHECK(strstr(last_msg, "Pokemon Black 2") != NULL, "message names Black 2");
    CHECK(verdict_of(dir, "POKEMON W2", "IRDO", 1, &game) == BW_VERDICT_DAMAGED, "trimmed White 2");
    CHECK(game == BW_GAME_WHITE, "IRDO is the second version");
    CHECK(verdict_of(dir, "POKEMON B2", "IREJ", 1, &game) == BW_VERDICT_UNSUPPORTED, "Japanese Black 2");
    CHECK(verdict_of(dir, "POKEMON B2", "IREF", 1, &game) == BW_VERDICT_UNSUPPORTED, "French Black 2");
    CHECK(verdict_of(dir, "POKEMON B", "IRBO", 1, &game) == BW_VERDICT_OTHER_GAME, "Black is another game");
    CHECK(game == BW_GAME_UNKNOWN, "IRBO is not of this pair");
    CHECK(strstr(last_msg, "IRE and IRD") != NULL, "message gives this pair's codes");
    /* a NUL region letter is no region (strchr would find the terminator) */
    CHECK(verdict_of(dir, "POKEMON B2", "IRE", 1, &game) == BW_VERDICT_UNSUPPORTED, "NUL region");
    CHECK(verdict_of(dir, "POKEMON B2", "IREO", 0, &game) == BW_VERDICT_DAMAGED, "bad header CRC");
#else
    CHECK(bw_rom_known_sha1("26ad0b9967aa279c4a266ee69f52b9b2332399a5"), "Black dump known");
    CHECK(!bw_rom_known_sha1("e51e6dfb8678a3d19dcd2a10691b96a569ca0abb"), "Black 2 dump not known");
    CHECK(strcmp(bw_rom_known_code(0), "IRBO") == 0, "first code is Black's");

    CHECK(verdict_of(dir, "POKEMON B", "IRBO", 1, &game) == BW_VERDICT_DAMAGED, "trimmed Black");
    CHECK(game == BW_GAME_BLACK, "IRBO is the first version");
    CHECK(strstr(last_msg, "Pokemon Black") != NULL, "message names Black");
    CHECK(verdict_of(dir, "POKEMON W", "IRAF", 1, &game) == BW_VERDICT_DAMAGED, "trimmed French White");
    CHECK(game == BW_GAME_WHITE, "IRAF is the second version");
    CHECK(verdict_of(dir, "POKEMON B", "IRBJ", 1, &game) == BW_VERDICT_UNSUPPORTED, "Japanese Black");
    CHECK(verdict_of(dir, "POKEMON B2", "IREO", 1, &game) == BW_VERDICT_OTHER_GAME, "Black 2 is another game");
    CHECK(strstr(last_msg, "IRB and IRA") != NULL, "message gives this pair's codes");
    /* upstream's behaviour, kept: a NUL region letter passes the region check */
    CHECK(verdict_of(dir, "POKEMON B", "IRB", 1, &game) == BW_VERDICT_DAMAGED, "NUL region, as upstream");
#endif

    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("test_rom_family: ok\n");
    return 0;
}
