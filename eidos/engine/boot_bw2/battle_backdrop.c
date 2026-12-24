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
}
