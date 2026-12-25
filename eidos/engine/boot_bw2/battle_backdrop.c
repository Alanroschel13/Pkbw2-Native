/*
 * engine/boot_bw2/battle_backdrop.c -- Black 2's battles in the real map.
 *
 * As Black's eidos does (sdk/battle_view.c, docs/battle-backdrop.md), a
 * battle takes place in the 3D map where it started: the map around the
 * player (engine/world/map, read from Black 2's own files) is placed in
 * battle space (engine/world/place) and the GPU renderer draws it behind
 * the game's polygons with the battle's own camera.  The game's scenery is
 * not drawn then: the field model (the ground disc and the sky,
 * unit_exports/src_battle_view_view_field.*) and the two platforms
 * (src_battle_view_view_stage.*).
 *
 * Black 2's battle camera is Black's (view_camera.c: the same projection,
 * fovy 0x399/0xF97, aspect 1.35, near 1, far 512, the same rest position),
 * so the placing code works as it is.  What Black's has and this does not
 * (yet): the spot table (bmap_spots.c is Black's places: here the spot is
 * the player's, searched nearby as for a wild area nobody placed), the
 * sprites' depth against the map, the trees turned away from the camera.
 *
 * EIDOS_BW2_BACKDROP=0 keeps the game's own scenery.
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "types.h"
#include "port.h"
#include "hw3d.h"
#include "bmap.h"
#include "bmap_place.h"
#include "bmap_mips.h"

extern void *g_GameSystem;
extern u32 bw_input_frame_number(void);
extern void *Field_GetPlayer(void *field);
extern u16 Field_GetPlayerStateZoneID(void *field);
extern void FieldPlayer_GetWPosition(void *player, s32 *pos);
extern u16 FieldPlayer_GetFaceDirection(void *player);
extern u8 GameData_GetSeason(void *gameData);

static inline void *bd_rdp(const void *p, u32 off)
{
    u32 v;

    memcpy(&v, (const u8 *)p + off, 4);
    return (void *)(uintptr_t)v;
}

/* where the player last stood on the field */
static struct {
    int ok;
    unsigned zone;
    float x, y, z;          /* map units */
    unsigned facing;        /* 0 north, 0x4000 west, 0x8000 south, 0xC000 east */
    int season;
} g_at;

static BmapScene g_scene;   /* the placed scene of this battle (or the last) */
static int g_have;          /* g_scene holds a scene */
static int g_ok;            /* this battle has its map */
static u32 g_gen;
static u32 g_field_frame;   /* the last frame the game drew its field model */
static int g_in_battle;
static float g_eye[3], g_target[3];
static int g_cam;           /* the camera was seen this battle */
static int g_mode = -1;     /* EIDOS_BW2_BACKDROP: 0 off */

static void backdrop_hook(G3dBackdrop *out);

static int mode(void)
{
    if (g_mode < 0) {
        const char *e = getenv("EIDOS_BW2_BACKDROP");

        g_mode = e != NULL && atoi(e) == 0 ? 0 : 1;
        if (g_mode) {
            g3d_hw_set_backdrop_hook(backdrop_hook);
        }
    }
    return g_mode;
}

/* Each frame: where the player stands, while there is a field. */
void bw2_backdrop_frame(void)
{
    void *field, *player;
    s32 w[3];

    if (!mode() || g_GameSystem == NULL) {
        return;
    }
    field = bd_rdp(g_GameSystem, 0x20);
    player = field != NULL ? Field_GetPlayer(field) : NULL;
    if (player == NULL) {
        return;
    }
    FieldPlayer_GetWPosition(player, w);
    g_at.zone = Field_GetPlayerStateZoneID(field);
    g_at.x = (float)w[0] / 4096.0f;
    g_at.y = (float)w[1] / 4096.0f;
    g_at.z = (float)w[2] / 4096.0f;
    switch (FieldPlayer_GetFaceDirection(player)) {
    case 1: g_at.facing = 0x8000u; break;   /* down */
    case 2: g_at.facing = 0x4000u; break;   /* left */
    case 3: g_at.facing = 0xC000u; break;   /* right */
    default: g_at.facing = 0u; break;       /* up */
    }
    {
        void *gd = bd_rdp(g_GameSystem, 0x1C);    /* GameSystem.gameData */

        g_at.season = gd != NULL ? (int)GameData_GetSeason(gd) : 0;
    }
    g_at.ok = 1;
    {
        /* (EIDOS_BW2_HEIGHT_AT=frame: the battle's ground where the player
         * stands, as battle_begin would take it, said once) */
        static long at = -2;

        if (at == -2) {
            const char *e = getenv("EIDOS_BW2_HEIGHT_AT");

            at = e != NULL ? atol(e) : -1;
        }
        if (at >= 0 && (long)bw_input_frame_number() >= at) {
            BmapScene sc;
            float ty = 0.0f;
            int has;

            at = -1;
            memset(&sc, 0, sizeof sc);
            if (bmap_build(&sc, g_at.zone, g_at.x, g_at.z, g_at.season, 12, 0) == 0) {
                has = bmap_tile_height(&sc, g_at.x, g_at.z, &ty);
                bmap_set_ref(&sc, g_at.y);
                fprintf(stderr, "bmap altura: zona %u em %.1f %.1f: jogador %.1f, tabela %s%.1f, chao pelo jogador %.1f\n",
                        g_at.zone, (double)g_at.x, (double)g_at.z, (double)g_at.y, has ? "" : "(nenhuma) ",
                        (double)ty, (double)bmap_ground_y(&sc, g_at.x, g_at.z));
                if (has) {
                    bmap_set_ref(&sc, ty);
                    fprintf(stderr, "bmap altura: chao pela tabela %.1f\n", (double)bmap_ground_y(&sc, g_at.x, g_at.z));
                }
            }
            bmap_free(&sc);
        }
    }
}

/* A new battle: its map, built where the player stood. */
static void battle_begin(void)
{
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    int hour = lt != NULL ? lt->tm_hour : 12, minute = lt != NULL ? lt->tm_min : 0;
    clock_t t0 = clock();
    float ty;

    g_ok = 0;
    g_cam = 0;
    {
        /* (EIDOS_BW2_BMAP_AT="zone x z y facing": a test staged in another
         * place's map, the player's spot as the field gave it) */
        const char *e = getenv("EIDOS_BW2_BMAP_AT");
        unsigned zone, facing;
        float x, z, y;

        if (e != NULL && sscanf(e, "%u %f %f %f %x", &zone, &x, &z, &y, &facing) == 5) {
            g_at.zone = zone;
            g_at.x = x;
            g_at.z = z;
            g_at.y = y;
            g_at.facing = facing;
            g_at.ok = 1;
        }
    }
    if (!g_at.ok) {
        return;
    }
    if (g_have) {
        g3d_hw_backdrop_forget(&g_scene);
        bmap_free(&g_scene);
        g_have = 0;
    }
    memset(&g_scene, 0, sizeof g_scene);
    if (bmap_build(&g_scene, g_at.zone, g_at.x, g_at.z, g_at.season, hour, minute) != 0) {
        fprintf(stderr, "bmap: zone %u at %.0f %.0f: the map was not built\n", g_at.zone, (double)g_at.x,
                (double)g_at.z);
        bmap_free(&g_scene);
        return;
    }
    g_have = 1;
    /* the ground the battle stands on: the game's tile height there when
     * its table has one, else the player's own height (as Black's eidos) */
    if (bmap_tile_height(&g_scene, g_at.x, g_at.z, &ty)) {
        bmap_set_ref(&g_scene, ty);
    } else {
        bmap_set_ref(&g_scene, g_at.y);
    }
    bmap_scene_mips(&g_scene);
    bmap_place_search(&g_scene, g_at.x, g_at.z, g_at.facing, BMAP_PLACE_REACH);
    g_gen++;
    g_ok = 1;
    fprintf(stderr, "bmap: zone %u at %.0f %.0f facing %04x: the battle's map in %.0f ms\n", g_at.zone,
            (double)g_at.x, (double)g_at.z, g_at.facing, 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC);
}

/* The field model's draw: 1 when the map stands in for it. */
int bw2_backdrop_field(void)
{
    u32 f = bw_input_frame_number();

    if (!mode()) {
        return 0;
    }
    if (!g_in_battle || f - g_field_frame > 30u) {
        g_in_battle = 1;
        battle_begin();
    }
    g_field_frame = f;
    return g_ok;
}

/* The platforms' draw: 1 when the map is on show. */
int bw2_backdrop_on(void)
{
    return mode() && g_ok && bw_input_frame_number() - g_field_frame <= 2u;
}

void bw2_backdrop_camera(const s32 eye[3], const s32 target[3])
{
    int i;

    for (i = 0; i < 3; i++) {
        g_eye[i] = (float)eye[i] / 4096.0f;
        g_target[i] = (float)target[i] / 4096.0f;
    }
    g_cam = 1;
}

/* The battle's sprites this frame (unit_exports/src_battle_view_view_multi_cell_sprite.*): slot 0..7 a Pokemon,
 * 8.. a trainer.  The renderer keeps their polygons at the depth of their place, so the map stands in front of a
 * sprite only where it is nearer the camera than the sprite's place (sdk/battle_view.c's g_frame.poke). */
static float g_poke[G3D_BACKDROP_SPRITES][4];
static u32 g_key[G3D_BACKDROP_SPRITES][2];
static u32 g_npoke;

void bw2_backdrop_sprites(int n, const s32 (*pos)[3], const u32 (*key)[2], const int *slot)
{
    int i;

    g_npoke = 0;
    for (i = 0; i < n && g_npoke < G3D_BACKDROP_SPRITES; i++) {
        g_poke[g_npoke][0] = (float)pos[i][0] / 4096.0f;
        g_poke[g_npoke][1] = (float)pos[i][1] / 4096.0f;
        g_poke[g_npoke][2] = (float)pos[i][2] / 4096.0f;
        /* the player's side (even positions) stands nearest the camera:
         * nothing of the map before it (the grass at its feet would cover
         * its back), the far side at the depth of its place */
        g_poke[g_npoke][3] = slot[i] <= 7 ? ((slot[i] & 1) == 0 ? -12.0f : 12.0f) : 18.0f;
        g_key[g_npoke][0] = key[i][0];
        g_key[g_npoke][1] = key[i][1];
        g_npoke++;
    }
}

static void backdrop_hook(G3dBackdrop *out)
{
    if (!g_ok || !g_cam || bw_input_frame_number() - g_field_frame > 1u) {
        return;
    }
    out->valid = 1;
    memcpy(out->eye, g_eye, sizeof out->eye);
    memcpy(out->target, g_target, sizeof out->target);
    out->up[0] = 0.0f;
    out->up[1] = 1.0f;
    out->up[2] = 0.0f;
    out->fovy_sin = (float)0x399 / 4096.0f;
    out->fovy_cos = (float)0xF97 / 4096.0f;
    out->aspect = 1.35f;
    out->znear = 1.0f;
    out->zfar = 512.0f;
    out->scene = &g_scene;
    out->scene_gen = g_gen;
    memcpy(out->sky, g_scene.clear, sizeof out->sky);
    memcpy(out->poke, g_poke, sizeof out->poke);
    memcpy(out->key, g_key, sizeof out->key);
    out->n_poke = g_npoke;
}

/* 1 when `zone` is inside a building (its area record's isExterior is 0: a
 * house, a Pokemon Center, a gate), 0 outdoors or when the files cannot be
 * read.  The field shows an inside in the DS's frame, as Black's eidos does
 * (engine/ui/field/field.c); the zone header's fly flag is no guide, as the
 * story's outdoor scenes (the arrival in Aspertia) forbid flying too. */
int bw2_zone_indoor(unsigned zone)
{
    static unsigned char *table;    /* per zone: 1 indoor, 0 outdoor */
    static unsigned n;
    static int tried;

    if (!tried) {
        BwArcFile arc;
        unsigned char *hdr = NULL, *area = NULL;
        long hn = 0, an = 0;
        char path[512];
        FILE *f;

        tried = 1;
        if (bw_arc_open(&arc, "a/0/1/2") == 0) {
            hn = bw_arc_member_size(&arc, 0);
            hdr = hn > 0 ? (unsigned char *)malloc((size_t)hn) : NULL;
            if (hdr != NULL && bw_arc_read_member(&arc, 0, hdr, (u32)hn) != hn) {
                free(hdr);
                hdr = NULL;
            }
            bw_arc_close(&arc);
        }
        if (hdr != NULL && bw_data_path(path, sizeof path, "a/0/1/3") == 0 && (f = fopen(path, "rb")) != NULL) {
            area = (unsigned char *)malloc(8192);
            an = area != NULL ? (long)fread(area, 1, 8192, f) : 0;
            fclose(f);
        }
        if (hdr != NULL && area != NULL) {
            unsigned z;

            n = (unsigned)(hn / 48);
            table = (unsigned char *)calloc(n ? n : 1u, 1);
            for (z = 0; table != NULL && z < n; z++) {
                unsigned a = (unsigned)hdr[z * 48u + 2u] | ((unsigned)hdr[z * 48u + 3u] << 8);

                table[z] = (long)a * 10 + 7 <= an && area[a * 10u + 6u] == 0u;
            }
        }
        free(hdr);
        free(area);
    }
    return table != NULL && zone < n ? table[zone] : 0;
}
